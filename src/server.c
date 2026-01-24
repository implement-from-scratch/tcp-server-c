#include "server.h"

#include "connection.h"
#include "epoll_handler.h"
#include "socket_ops.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <unistd.h>

#define MAX_EVENTS 128
#define MAX_FDS 65536

static volatile sig_atomic_t server_running = 1;

// Global connection table
// Indexed by FD. Simple and fast O(1) lookup.
static connection_t *connections[MAX_FDS];

void server_stop_signal_handler(int sig)
{
    (void)sig;
    server_running = 0;
}

static void handle_new_connection(int listen_fd, int epoll_fd)
{
    struct sockaddr_storage client_addr;
    socklen_t client_len = sizeof(client_addr);

    // Loop to accept all incoming connections (Edge Triggered behavior)
    while (1) {
        int conn_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &client_len);
        if (conn_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break; // Processed all incoming connections
            } else if (errno == EINTR) {
                continue;
            } else {
                perror("accept");
                break;
            }
        }

        if (conn_fd >= MAX_FDS) {
            fprintf(stderr, "Too many connections (fd > MAX_FDS)\n");
            close(conn_fd);
            continue;
        }

        if (make_socket_non_blocking(conn_fd) == -1) {
            close(conn_fd);
            continue;
        }

        // Allocate connection state
        // In a strictly zero-malloc path we would use a pre-allocated pool
        connections[conn_fd] = malloc(sizeof(connection_t));
        if (!connections[conn_fd]) {
            perror("malloc connection");
            close(conn_fd);
            continue;
        }

        connection_init(connections[conn_fd], conn_fd);

        // Add to epoll: Monitor Input and Edge Triggered
        if (epoll_add_fd(epoll_fd, conn_fd, EPOLLIN | EPOLLET) == -1) {
            free(connections[conn_fd]);
            connections[conn_fd] = NULL;
            close(conn_fd);
            continue;
        }

        // printf("New connection: fd=%d\n", conn_fd);
    }
}

static void close_connection(int epoll_fd, int fd)
{
    if (fd < 0 || fd >= MAX_FDS || !connections[fd])
        return;

    epoll_del_fd(epoll_fd, fd);
    close(fd);

    // printf("Closed connection: fd=%d. Received: %lu, Sent: %lu\n",
    //        fd, connections[fd]->bytes_received, connections[fd]->bytes_sent);

    free(connections[fd]);
    connections[fd] = NULL;
}

void server_run(const char *port, int backlog)
{
    int listen_fd, epoll_fd;
    struct epoll_event events[MAX_EVENTS];

    // Initialize listening socket
    listen_fd = make_listen_socket(port, backlog);
    if (listen_fd == -1) {
        fprintf(stderr, "Failed to create listening socket on port %s\n", port);
        exit(EXIT_FAILURE);
    }

    // Initialize epoll
    epoll_fd = epoll_init();
    if (epoll_fd == -1) {
        close(listen_fd);
        exit(EXIT_FAILURE);
    }

    // Add listening socket to epoll
    // We use EPOLLET (Edge Triggered) for listener too, so we must accept loop
    if (epoll_add_fd(epoll_fd, listen_fd, EPOLLIN | EPOLLET) == -1) {
        close(listen_fd);
        close(epoll_fd);
        exit(EXIT_FAILURE);
    }

    printf("Server listening on port %s with backlog %d\n", port, backlog);

    while (server_running) {
        int n = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);

        if (n == -1) {
            if (errno == EINTR)
                continue; // Interrupted by signal
            perror("epoll_wait");
            break;
        }

        for (int i = 0; i < n; i++) {
            int fd = events[i].data.fd;
            uint32_t evt = events[i].events;

            if (fd == listen_fd) {
                handle_new_connection(listen_fd, epoll_fd);
            } else {
                // Client socket event
                if (!connections[fd])
                    continue; // Should not happen if logic is correct

                if (evt & (EPOLLERR | EPOLLHUP)) {
                    close_connection(epoll_fd, fd);
                    continue;
                }

                if (evt & EPOLLIN) {
                    ssize_t res = connection_read(connections[fd]);
                    if (res == 0) {
                        // EOF
                        close_connection(epoll_fd, fd);
                        continue;
                    } else if (res < 0) {
                        // Error
                        close_connection(epoll_fd, fd);
                        continue;
                    }

                    // Process data (Echo)
                    connection_process_echo(connections[fd]);
                }

                if (evt & EPOLLOUT) {
                    if (connection_write(connections[fd]) == -1) {
                        close_connection(epoll_fd, fd);
                        continue;
                    }
                }

                // Check if we have data pending to write
                // If yes, ensure we are listening for EPOLLOUT
                // If no, we can remove EPOLLOUT to save calls (though in ET we might just leave
                // same mask) In ET: You only get EPOLLOUT when socket becomes writable. Strategies:
                // 1. Always keep EPOLLIN | EPOLLOUT. (Might busy loop if we have nothing to write?
                // No, EPOLLET prevents that loop unless we write return EAGAIN?)
                //    Wait, ET EPOLLOUT fires only when state changes from Unwritable -> Writable.
                //    So if we are writable, it fires once.
                //    Actually, simpler strategy:
                //    - Only enable EPOLLOUT when we have something in write_buf AND we failed to
                //    write it all (EAGAIN).
                //    - Or if we added data to write_buf.

                uint32_t new_events = EPOLLIN | EPOLLET;
                if (connections[fd]->write_len > connections[fd]->write_pos) {
                    new_events |= EPOLLOUT;
                }

                epoll_mod_fd(epoll_fd, fd, new_events);

                // If we also just closed, this mod might fail/be useless, but we handled close
                // above.
            }
        }
    }

    printf("Server shutting down...\n");
    close(listen_fd);
    close(epoll_fd);
    // Cleanup remaining connections
    for (int i = 0; i < MAX_FDS; i++) {
        if (connections[i]) {
            close(i); // Just close FD, no need to epoll_del
            free(connections[i]);
        }
    }
}
