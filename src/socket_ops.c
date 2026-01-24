#include "socket_ops.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

int make_socket_non_blocking(int sfd)
{
    int flags;
    int status;

    flags = fcntl(sfd, F_GETFL, 0);
    if (flags == -1) {
        perror("fcntl");
        return -1;
    }

    flags |= O_NONBLOCK;
    status = fcntl(sfd, F_SETFL, flags);
    if (status == -1) {
        perror("fcntl");
        return -1;
    }

    return 0;
}

int create_and_bind(const char *port)
{
    struct addrinfo hints;
    struct addrinfo *result = NULL;
    struct addrinfo *addr_iter = NULL;
    int status;
    int sfd = -1;

    memset(&hints, 0, sizeof(struct addrinfo));
    hints.ai_family = AF_UNSPEC;     /* Return IPv4 and IPv6 choices */
    hints.ai_socktype = SOCK_STREAM; /* We want a TCP socket */
    hints.ai_flags = AI_PASSIVE;     /* All interfaces */

    status = getaddrinfo(NULL, port, &hints, &result);
    if (status != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
        return -1;
    }

    for (addr_iter = result; addr_iter != NULL; addr_iter = addr_iter->ai_next) {
        sfd = socket(addr_iter->ai_family, addr_iter->ai_socktype, addr_iter->ai_protocol);
        if (sfd == -1) {
            continue;
        }

        /* Set SO_REUSEADDR to allow restarting server immediately */
        int enable = 1;
        if (setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0) {
            perror("setsockopt(SO_REUSEADDR) failed");
            close(sfd);
            continue; // Should we continue or error? Usually if setsockopt fails it's weird, but
                      // let's try next addr.
        }

        status = bind(sfd, addr_iter->ai_addr, addr_iter->ai_addrlen);
        if (status == 0) {
            /* We managed to bind successfully! */
            break;
        }

        close(sfd);
    }

    if (addr_iter == NULL) {
        fprintf(stderr, "Could not bind\n");
        freeaddrinfo(result);
        return -1;
    }

    freeaddrinfo(result);
    return sfd;
}

int make_listen_socket(const char *port, int backlog)
{
    int sfd = -1;

    sfd = create_and_bind(port);
    if (sfd == -1) {
        return -1; // Specific error printed in create_and_bind
    }

    if (make_socket_non_blocking(sfd) == -1) {
        close(sfd);
        return -1;
    }

    if (listen(sfd, backlog) == -1) {
        perror("listen");
        close(sfd);
        return -1;
    }

    return sfd;
}
