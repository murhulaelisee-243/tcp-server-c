#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <time.h>
#include <errno.h>
#include <stdarg.h>
#include <signal.h>

#define MAX_EVENTS 10
#define BUFFER_SIZE 1024

FILE *log_file;
volatile int running = 1;

void handle_sigint() 
{
    running = 0;
}

void log_message(const char *level, const char *format, ...) 
{
    va_list args;
    va_start(args, format);

    // Get time
    time_t now = time(NULL);
    char *time_str = ctime(&now);
    time_str[strcspn(time_str, "\n")] = 0;

    // Write to file
    fprintf(log_file, "[%s] [%s] ", time_str, level);
    vfprintf(log_file, format, args);
    fprintf(log_file, "\n");

    fflush(log_file);

    va_end(args);
}

void send_response(int fd, const char *response) 
{
    send(fd, response, strlen(response), 0);
    log_message("INFO", "Sent to fd=%d: %s", fd, response);
}

int main(int argc, char *argv[]) 
{
    int PORT = 8080;

    signal(SIGINT, handle_sigint);
    
    if (argc > 1) 
    {
      PORT = atoi(argv[1]);
    }

    log_file = fopen("server.log", "a");
    
    if (!log_file) 
    {
      perror("fopen");
      exit(1);
    }

    int server_fd, epfd;
    struct sockaddr_in address;

    // Create socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0)
    {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    // Allow reuse of address
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // Set non-blocking
    fcntl(server_fd, F_SETFL, O_NONBLOCK);

    // Configure address
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    // Bind
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) 
    {
        perror("bind");
        exit(EXIT_FAILURE);
    }

    // Listen
    if (listen(server_fd, 10) < 0) 
    {
        perror("listen");
        exit(EXIT_FAILURE);
    }

    printf("Server listening on port %d...\n", PORT);

    // Create epoll instance
    epfd = epoll_create1(0);
    if (epfd == -1) 
    {
        perror("epoll_create1");
        exit(EXIT_FAILURE);
    }

    // Register server socket with epoll
    struct epoll_event ev;
    ev.events = EPOLLIN;
    ev.data.fd = server_fd;

    if (epoll_ctl(epfd, EPOLL_CTL_ADD, server_fd, &ev) == -1) 
    {
        perror("epoll_ctl");
        exit(EXIT_FAILURE);
    }

    struct epoll_event events[MAX_EVENTS];

    // Event loop
    while (running) 
    {
        int nfds = epoll_wait(epfd, events, MAX_EVENTS, -1);

        for (int i = 0; i < nfds; i++) 
	{
            int fd = events[i].data.fd;

            // New connection
            if (fd == server_fd) 
	    {
                while (1) 
		{
                    int client_fd = accept(server_fd, NULL, NULL);

                    if (client_fd < 0)
		    {
                        break; // No more clients
                    }

                    // Set client non-blocking
                    fcntl(client_fd, F_SETFL, O_NONBLOCK);

                    struct epoll_event client_ev;
                    client_ev.events = EPOLLIN;
                    client_ev.data.fd = client_fd;

                    epoll_ctl(epfd, EPOLL_CTL_ADD, client_fd, &client_ev);

                    log_message("INFO", "New client connected (fd=%d)", client_fd);
                }
            }
            // Client data
            else 
	    {
                char buffer[BUFFER_SIZE] = {0};
                int n = recv(fd, buffer, BUFFER_SIZE, 0);

                if (n < 0) 
		{
                    if (errno == EAGAIN || errno == EWOULDBLOCK) 
		    {
                      // No data available right now → not an error
                      continue;
		    }
		    else
		    {
		      log_message("ERROR", "recv failed (fd=%d)", fd);
		      close(fd);
		      printf("Client error (fd=%d)\n", fd);
		    }
                    
                }
	        else if (n == 0) 
		{
                   // Client closed connection
                   close(fd);
		   log_message("INFO", "Client disconnected (fd=%d)", fd);
                   
                }	
		else
	       	{
                    buffer[n] = '\0';
                    
		    log_message("INFO", "Client %d says: %s", fd, buffer);

                    // Remove newline
                    buffer[strcspn(buffer, "\r\n")] = 0;

                    // PING
                    if (strcmp(buffer, "PING") == 0)
                    {
                      send_response(fd, "PONG\n");
            
                    }

                    // ECHO
                    else if (strncmp(buffer, "ECHO ", 5) == 0)
                    {
                      char *msg = buffer + 5;
		      char response[1024];
                      snprintf(response, sizeof(response), "%s\n", msg);
                      send_response(fd, response);
		      
		    }

                    // TIME
                    else if (strcmp(buffer, "TIME") == 0)
                    {
                      char timebuf[128];
                      time_t now = time(NULL);
                      snprintf(timebuf, sizeof(timebuf), "%s", ctime(&now));
                      send_response(fd, timebuf);
                    }

                    //  UNKNOWN
                    else
                    {
                      send_response(fd, "UNKNOWN COMMAND\n");
                    }
                }
            }
        }
    }

    log_message("INFO", "Server shutting down");

    fclose(log_file);
    close(server_fd);
    close(epfd);

    return 0;
}
