# Chapter 06: Error Handling

## Reading the Tea Leaves

In C, functions do not throw exceptions. They return integer codes. Usually -1. And they set a global variable called `errno`.

You must check `errno` immediately. Many functions modify it, so if you call `printf` before checking `errno`, you might lose the original error.

Some "errors" are actually normal logic. `EAGAIN` (or `EWOULDBLOCK`) in non blocking I/O just means "wait." `EINTR` means a signal occurred (like a user resizing a terminal); usually you should just retry the operation.

## The Broken Pipe

One error you will see often is `EPIPE`. This happens when you try to write to a connection that the other side has already closed. 

By default, this sends a `SIGPIPE` signal to your process, which terminates it immediately. This is a dramatic overreaction by Unix. Your entire server crashes because one client disconnected abruptly.

You must ignore `SIGPIPE` using `sigaction` or `signal`. Once you do that, the `write()` call will simply return -1 with `errno` set to `EPIPE`. You can then catch this, clean up the connection, and move on.

## Resource Leaks

In a long running server, a small leak is a fatal wound. If you forget to `close()` a file descriptor on an error path, you leak it. Eventually, you hit the process limit (usually 1024 or 4096). The OS will refuse to give you more sockets. Your server stops accepting connections.

We use `valgrind` to verify memory leaks, but file descriptor leaks are harder to spot. Design your cleanup logic carefully. I prefer a central `close_connection(fd)` function that handles everything: removing from epoll, closing the fd, freeing memory, and updating stats. You call it from everywhere.

## Graceful Shutdown

When you want to stop the server (perhaps for an update), you should not just `kill -9` it. You want to stop accepting new connections, finish serving the current ones, and then exit.

We handle signals like `SIGINT` (Ctrl+C) and `SIGTERM`. In our signal handler, we simply set a global flag `server_running = 0`. The main loop checks this flag. When it sees it is false, it breaks the loop, closes all sockets cleanly, and exits. 

Always clean up after yourself. It is good manners, and it keeps the port from getting stuck in strange states.
