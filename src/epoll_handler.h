#ifndef EPOLL_HANDLER_H
#define EPOLL_HANDLER_H

#include <stdint.h>
#include <sys/epoll.h>

/**
 * Creates a new epoll instance.
 * Returns the file descriptor on success, or -1 on error.
 */
int epoll_init(void);

/**
 * Adds a file descriptor to the epoll instance.
 * events: bitmask of events to watch (e.g., EPOLLIN | EPOLLET).
 * Returns 0 on success, -1 on error.
 */
int epoll_add_fd(int epoll_fd, int fd, uint32_t events);

/**
 * Modifies a file descriptor in the epoll instance.
 * Returns 0 on success, -1 on error.
 */
int epoll_mod_fd(int epoll_fd, int fd, uint32_t events);

/**
 * Removes a file descriptor from the epoll instance.
 * Returns 0 on success, -1 on error.
 */
int epoll_del_fd(int epoll_fd, int fd);

#endif // EPOLL_HANDLER_H
