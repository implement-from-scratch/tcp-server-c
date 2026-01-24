#include "epoll_handler.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#if defined(__linux__)
    #include <sys/epoll.h>

int epoll_init(void)
{
    int efd = epoll_create1(0);
    if (efd == -1) {
        perror("epoll_create1");
        return -1;
    }
    return efd;
}

int epoll_add_fd(int epoll_fd, int sock_fd, uint32_t events)
{
    struct epoll_event event;
    event.data.fd = sock_fd;
    event.events = events;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, sock_fd, &event) == -1) {
        perror("epoll_ctl: add");
        return -1;
    }
    return 0;
}

int epoll_mod_fd(int epoll_fd, int sock_fd, uint32_t events)
{
    struct epoll_event event;
    event.data.fd = sock_fd;
    event.events = events;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_MOD, sock_fd, &event) == -1) {
        perror("epoll_ctl: mod");
        return -1;
    }
    return 0;
}

int epoll_del_fd(int epoll_fd, int sock_fd)
{
    if (epoll_ctl(epoll_fd, EPOLL_CTL_DEL, sock_fd, NULL) == -1) {
        perror("epoll_ctl: del");
        return -1;
    }
    return 0;
}
#else
// Mock implementation for non-Linux platforms to satisfy linters
int epoll_init(void)
{
    return -1;
}
int epoll_add_fd(int epoll_fd, int sock_fd, uint32_t events)
{
    (void)epoll_fd;
    (void)sock_fd;
    (void)events;
    return -1;
}
int epoll_mod_fd(int epoll_fd, int sock_fd, uint32_t events)
{
    (void)epoll_fd;
    (void)sock_fd;
    (void)events;
    return -1;
}
int epoll_del_fd(int epoll_fd, int sock_fd)
{
    (void)epoll_fd;
    (void)sock_fd;
    return -1;
}
#endif
