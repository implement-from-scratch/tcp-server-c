# TCP Echo Server in Pure C

**"Concurrency is not a luxury, it is a system requirement."**

A precision-engineered, from-scratch implementation of a scable TCP echo server in pure C. Built with a focus on systems programming excellence, manual memory management, and high-performance I/O multiplexing via `epoll`.

## The Philosophy

Modern networking libraries often abstract away the visceral mechanics of the socket API and the kernel's event notification systems. `tcp-server-c` strips away the abstraction. It is designed to serve as a reference implementation for how high-concurrency systems manage state, memory, and I/O during the "C10k" challenge.

### Key Engineering Pillars
- **Linux Native Scability**: Leverages `epoll` in Edge-Triggered mode for O(1) event notification.
- **Strict Lint Compliance**: Zero-warning policy with `cppcheck`, `clang-tidy`, and `clang-format`.
- **Memory Integrity**: Verified leak-free performance via `valgrind` and AddressSanitizer.
- **Robust Error Handling**: Defensive programming at the socket level to handle network instability and signal interruptions.

## Architectural Blueprint

The codebase is strictly modular, separating the concerns of the socket layer, the event loop, and the connection state machine.

```text
+-------------------------+
| main.c                  |
| port, backlog, and      |
| SIGINT/SIGTERM handlers |
+-------------------------+
             |
             v
+-------------------------+       +-------------------------+
| server.c                |------>| socket_ops.c            |
| the event loop:         |       | bind, listen, nonblock  |
| epoll_wait, accept,     |       +-------------------------+
| dispatch each event     |
|                         |       +-------------------------+
|                         |------>| epoll_handler.c         |
|                         |       | epoll_ctl add/mod/del   |
|                         |       +-------------------------+
|                         |
|                         |       +-------------------------+
|                         |------>| connection.c            |
|                         |       | per-client buffers:     |
|                         |       | read, echo, write       |
+-------------------------+       +-------------------------+
```

## Capabilities

| Feature | Implementation | Engineering Note |
| :--- | :--- | :--- |
| **Multiplexing** | `epoll` | Scalable I/O handling for thousands of concurrent clients. |
| **Edge Triggering** | `EPOLLET` | Minimizes kernel-to-user-space context switches. |
| **State Tracking** | `connection_t` | Per-socket read/write buffering and metadata. |
| **Non-blocking I/O** | `O_NONBLOCK` | Prevents loop starvation during partial I/O operations. |
| **Clean Shutdown** | `SIGINT/SIGTERM` | Automated resource reclamation and socket closure. |

## Technical Deep-Dives

The project includes an extensive educational curriculum documentation in `docs/`:

1.  **[Socket Fundamentals](docs/01_sockets_fundamentals.md)**: Understanding descriptors, binding, and the listen/accept handshake.
2.  **[TCP Protocol Layer](docs/02_tcp_protocol.md)**: The mechanics of sliding windows, buffering, and flow control.
3.  **[Server Lifecycle](docs/03_server_lifecycle.md)**: Managing the transition from initialization to steady state.
4.  **[I/O Multiplexing](docs/04_io_multiplexing.md)**: Why `epoll` succeeds where `select` and `poll` fail.
5.  **[Concurrent Connections](docs/05_concurrent_connections.md)**: Per-connection buffers, compaction, and serving many clients from one thread.
6.  **[Error Handling](docs/06_error_handling.md)**: Recovering from broken pipes and transient failures.
7.  **[Performance Optimization](docs/07_performance_optimization.md)**: Measuring and tuning the event loop.

## Memory Layout

Connections are found by file descriptor. A fixed table of pointers, indexed
by fd, points to one heap-allocated `connection_t` per client. Each
connection carries its own fixed-size read and write buffers, so the server
never allocates during reads or writes.

```
g_connections[MAX_FDS]  (static, in .bss)
+------+
| [0]  | NULL
| ...  |
| [3]  | NULL          (listen socket, not a client)
| [4]  | NULL          (epoll instance)
| [5]  |--------+
| [6]  |---+    |      connection_t (heap, malloc on accept, free on close)
| ...  |   |    +----> +---------------------------------------------+
+------+   |           | fd = 5, state                               |
           |           | read_buf[4096]  [ data | free space ]       |
           |           |                  ^read_pos     ^read_len    |
           |           | write_buf[4096] [ sent | pending | free ]   |
           |           |                  ^write_pos  ^write_len     |
           |           | bytes_received, bytes_sent                  |
           |           +---------------------------------------------+
           +---------> connection_t for fd 6 ...
```

Data flows `socket -> read_buf -> write_buf -> socket`. When the write buffer
is full the server stops reading from that client (backpressure) and waits for
`EPOLLOUT`. When a client closes its side, the connection is marked
`CONN_STATE_CLOSING` and closed only after everything it sent has been echoed.

## Building and Testing

Linux only (`epoll`). Requires a C11 compiler and `make`. CI runs on Ubuntu.

```bash
make build                  # ./tcp_server
make run PORT=8080          # start the server
make client                 # build/client, a small example client
make test                   # unit tests in tests/test_*.c
make test-one T=connection  # one unit test
make integration-test       # start the server and check concurrent echoes
make check                  # format-check, cppcheck, unit and integration tests
make sanitize               # tests under ASan and UBSan
make valgrind               # tests and the server under valgrind
make docker-check           # check and sanitize inside the Dockerfile's image (Linux, CI tools)
```

Tooling: `clang-format` (see `.clang-format`), `cppcheck`, ASan/UBSan,
`valgrind`, and `gcov` (`make coverage`).

*Part of the [implement-from-scratch](https://github.com/implement-from-scratch) series.*
