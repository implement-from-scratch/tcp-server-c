# tcp-server-c Documentation

Read the chapters in order. They build up from a single socket to a
non-blocking, edge-triggered echo server.

## Part 1: Networking Basics

1. [Sockets Fundamentals](./01_sockets_fundamentals.md): file descriptors, `socket`, `bind`, `listen`, and `accept` (`src/socket_ops.c`).
2. [TCP Protocol](./02_tcp_protocol.md): streams, buffering, and flow control, and why a read can return any number of bytes.

## Part 2: Building the Server

3. [Server Lifecycle](./03_server_lifecycle.md): startup, the event loop, and shutdown on SIGINT and SIGTERM (`src/main.c`, `src/server.c`).
4. [I/O Multiplexing](./04_io_multiplexing.md): `epoll` and edge-triggered notification (`src/epoll_handler.c`).
5. [Concurrent Connections](./05_concurrent_connections.md): per-connection read and write buffers and backpressure (`src/connection.c`).

## Part 3: Robustness and Performance

6. [Error Handling](./06_error_handling.md): `EAGAIN`, `EINTR`, `EPIPE`, and half-closed connections.
7. [Performance Optimization](./07_performance_optimization.md): measuring and tuning the event loop.
