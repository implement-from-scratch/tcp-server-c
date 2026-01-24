#ifndef EPOLL_HANDLER_H
#define EPOLL_HANDLER_H

#include <stdint.h>

#if defined(__linux__)
    #include <sys/epoll.h>
#else
    // Mock definitions to satisfy linters on non-Linux platforms (macOS/Windows)
    // Actual server functionality still requires a Linux environment.
    #include <stdint.h>
typedef union epoll_data {
    void *ptr;
    int fd;
    uint32_t u32;
    uint64_t u64;
} epoll_data_t;

struct epoll_event {
    uint32_t events;
    epoll_data_t data;
} __attribute__((__packed__));

enum EPOLL_EVENTS {
    EPOLLIN = 0x01,
    EPOLLOUT = 0x04,
    EPOLLERR = 0x08,
    EPOLLHUP = 0x10,
    EPOLLET = (1U << 31)
};
#endif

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
int epoll_add_fd(int epoll_fd, int sock_fd, uint32_t events);

/**
 * Modifies a file descriptor in the epoll instance.
 * Returns 0 on success, -1 on error.
 */
int epoll_mod_fd(int epoll_fd, int sock_fd, uint32_t events);

/**
 * Removes a file descriptor from the epoll instance.
 * Returns 0 on success, -1 on error.
 */
int epoll_del_fd(int epoll_fd, int sock_fd);

#endif // EPOLL_HANDLER_H
