# Chapter 05: Concurrent Connections

## The Event Loop

We have defined our tools. Now we must build the engine. The core of a non blocking server is the Event Loop.

It is a simple infinite loop. In every iteration, we wait for events using `epoll_wait`. When an event fires, we dispatch it to a handler. 

We essentially have two types of file descriptors: the listener and the connections. 

If the listener fires, it means we have a new client. We accept them, set them to non blocking, and add them to our epoll instance. 

If a connection fires, we check if it is for reading (`EPOLLIN`) or writing (`EPOLLOUT`).

## State Management

When you are handling one connection at a time, local variables are enough. But now we are juggling thousands. We cannot keep state on the stack.

We need a data structure to track every active connection. We need to know:
1. The file descriptor.
2. The read buffer (what have we received so far?).
3. The write buffer (what are we trying to send?).
4. Where we are in those buffers.

A simple array indexed by the file descriptor is often the fastest solution. Since file descriptors are just integers, we can look up the context for `fd` 5 by accessing `connections[5]`. It is $O(1)$ and cache friendly.

## Partial Reads and Writes

Here is the reality of networks: they fragment data.

You might send 1000 bytes. The receiver might get 200, then 500, then 300. Or 10 bytes at a time. It depends on the MTU, the router congestion, and the phase of the moon.

Your code must handle this. You cannot assume `read()` fills your buffer. You read what you get, update a pointer, and return to the event loop. You wait for the next chunk.

Similarly for writing. You might try to write 1MB. The kernel buffer might only have space for 4KB. `write()` will return 4096. You must remember that you have 995KB left to send. You must update your state, ask `epoll` to notify you when the socket is writable again (`EPOLLOUT`), and go do something else.

If you busy loop trying to write the rest, you block all other connections. That is a cardinal sin.

## The Half Close

Sometimes a client finishes sending data but still wants to receive a response. They send a FIN (closing the write side), but keep the read side open. 

When you read from a socket and get 0 bytes, that means the client has closed their write stream. If you have data pending for them, you should send it and then close your side. If you assume 0 means "disconnect immediately," you might truncate valid responses. 

Handling these edge cases distinguishes a toy server from a production one.
