#include "epoll_handler.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/epoll.h>
#include <unistd.h>

int epoll_init(void)
{
    int efd = epoll_create1(0);
    if (efd == -1) {
        perror("epoll_create1");
        return -1;
    }
    return efd;
}

int epoll_add_fd(int epoll_fd, int fd, uint32_t events)
{
    struct epoll_event event;
    event.data.fd = fd;
    event.events = events;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, fd, &event) == -1) {
        perror("epoll_ctl: add");
        return -1;
    }
    return 0;
}

int epoll_mod_fd(int epoll_fd, int fd, uint32_t events)
{
    struct epoll_event event;
    event.data.fd = fd;
    event.events = events;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_MOD, fd, &event) == -1) {
        perror("epoll_ctl: mod");
        return -1;
    }
    return 0;
}

int epoll_del_fd(int epoll_fd, int fd)
{
    // In kernel versions < 2.6.9, event param is required to be non-null even for DEL.
    // Modern linux allows NULL, but to be safe/portable-ish we pass NULL.
    // Actually epoll_ctl man page says event is ignored for DEL on Linux 2.6.9+.
    if (epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, NULL) == -1) {
        perror("epoll_ctl: del");
        return -1;
    }
    return 0;
}
