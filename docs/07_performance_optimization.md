# Chapter 07: Performance Optimization

## Use Specific Tools

We have built a working server. Now we make it fast. But optimization without measurement is just superstition.

We rely on tools like `perf` on Linux. It samples the CPU to show you exactly which functions are consuming time. Flame graphs are your best friend here.

## Zero Copy

When you send a file over a socket, the traditional way is:
1. `read()` file into user buffer. (Kernel -> User)
2. `write()` buffer to socket. (User -> Kernel)

This involves two context switches and two memory copies. For large files, this burns CPU.

The `sendfile()` system call allows you to say "send bytes from this file descriptor to that socket descriptor." The data moves directly within the kernel. Zero copies to user space. For a static file server, this is the single biggest optimization you can make.

## Nagle's Algorithm and Latency

TCP tries to be efficient by bundling small packets together. This is Nagle's algorithm. It waits a bit to see if you are going to send more data. 

For an interactive app or a real time game, this delay (latency) is unacceptable. You want the packet sent *now*.

We disable this using the `TCP_NODELAY` socket option. It tells the kernel to send data immediately, even if the packet is small. Use this wisely; it increases network overhead (more headers per byte of data).

## Memory Management

`malloc` and `free` are slow. In a hot path, they involve locking and searching free lists. 

If you are accepting 10,000 connections a second, you cannot afford to `malloc` a connection struct for each one. 

The solution is a pre allocated pool. Start with an array of 10,000 connections. When a client connects, pick an unused one. When they disconnect, mark it unused. No allocation. No fragmentation.

## The Limits of a Single Thread

Our event loop is fast, but it is bound to a single CPU core. If your bottleneck is CPU (e.g., SSL encryption or complex logic), a single thread will cap out.

To scale further, we use thread pools or multi process architectures (like Nginx). We might verify SSL in a worker thread and hand the plain text back to the main loop. 

But for raw I/O, specifically echoing bytes, a single thread with `epoll` can saturate a Gigabit link. The hardware is often the limit before the software. 

## Final Thoughts

We have traveled from the basic `socket()` call to the intricacies of kernel bypass and memory pooling. You now understand the machinery that powers the modern web. Every HTTP server, typically hidden behind layers of abstraction, is doing exactly what we did here. It is accepting, reading, and writing.

Keep it simple. Keep it non blocking. And always check your return values.
