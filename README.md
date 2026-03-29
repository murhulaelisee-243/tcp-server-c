# High-Performance TCP Server in C

## Overview

This project is a high-performance, event-driven TCP server implemented in C using Linux system programming techniques. It supports multiple concurrent clients using non-blocking I/O and epoll.

## Features

* Non-blocking sockets
* Event-driven architecture using epoll
* Multi-client support
* Command-based protocol (PING, ECHO, TIME)
* Structured logging with timestamps
* Graceful shutdown (SIGINT)
* Configurable port

## Technologies

* C (GCC)
* Linux system calls
* epoll
* sockets (TCP/IP)

## Example Usage

$ nc localhost 8080
PING
PONG

ECHO hello world
hello world

TIME
Sun Mar 29 16:10:00 2026
