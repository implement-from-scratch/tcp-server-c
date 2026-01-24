# Chapter 04: I/O Multiplexing

## The C10K Problem

In 1999, Dan Kegel famously described the C10K problem. It was the challenge of configuring a single server to handle ten thousand concurrent connections. Back then, it was a massive hurdle. Today, your mobile phone could probably do it. But the architectural lessons remain.

The naive approach of "one thread per connection" does not scale. Threads have overhead. They consume stack memory. The OS scheduler struggles to manage thousands of them. Context switching becomes the bottleneck.

We need a way for a single thread to monitor thousands of sockets efficiently. We need I/O Multiplexing.

## The Evolution: Select and Poll

The original solution was `select()`. You gave it a list of file descriptors, and it would block until one of them was ready. 

It worked, but it had a fatal flaw. It used a linear bitmap. If you were monitoring socket 10,000, `select` had to scan through 9,999 zeros to find it. The performance degraded linearly ($O(n)$) as the number of connections increased. Every time you called `select`, you had to pass the entire list of descriptors to the kernel, and the kernel had to iterate over them. 

`poll()` improved the API slightly but suffered from the same underlying scalability issue. It was still a linear scan.

## Enter Epoll

Linux gave us `epoll`, and it changed everything.

The key difference is that `epoll` maintains state in the kernel. You create an epoll instance with `epoll_create()`. You add file descriptors to it once using `epoll_ctl()`. The kernel remembers them. 

When you call `epoll_wait()`, the kernel does not need to scan all sockets. It simply checks a "ready list." The network card interrupt handler wakes up the kernel, which marks the specific socket as ready and adds it to the list. `epoll_wait()` just returns the items on that list. 

This is $O(1)$. The time it takes to wake up depends only on the number of *active* events, not the total number of idle connections. You can have a million idle connections, and `epoll` will remain fast.

## Edge vs Level Triggering

There are two ways `epoll` can notify you.

**Level Triggered (LT)** is the default. It works like `poll`. If there is data to read, `epoll` will wake you up. If you do not read all of it and call `epoll_wait()` again, it will wake you up again immediately. It keeps nagging you until the buffer is empty. This is safe and easy to code.

**Edge Triggered (ET)** is the high performance mode. It notifies you only when the state *changes*. It tells you "data arrived" once. It will not tell you again until *new* data arrives. 

If you receive an ET notification and you only read half the data, `epoll` will go silent. You will wait forever for the rest, and the connection will hang. 

Therefore, with Edge Triggered epoll, you must be rigorous. When you get a notification, you must loop and `read()` until you get `EAGAIN`. You must drain the buffer completely. This reduces the number of system calls (you call `epoll_wait` fewer times), but it increases the code complexity.

For this project, we prioritize performance. We will use Edge Triggered mode. We will accept the complexity for the sake of speed.
