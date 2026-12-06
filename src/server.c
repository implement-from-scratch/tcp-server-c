#include "server.h"

#include "connection.h"
#include "epoll_handler.h"
#include "socket_ops.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if defined(__linux__)
    #include <sys/epoll.h>
#endif

#define MAX_EVENTS 128
#define MAX_FDS 65536

/**
 * Global server state.
 * These are static (file-scope) as they are accessed by signal handlers or
 * global cleanup routines within this module.
 */
static volatile sig_atomic_t g_server_running = 1;
static connection_t *g_connections[MAX_FDS];

void server_stop_signal_handler(int sig)
{
    (void)sig;
    g_server_running = 0;
}

/**
 * Extracts connection cleanup to reduce cognitive complexity.
 */
static void close_connection(int epoll_fd, int sock_fd)
{
    if (sock_fd < 0 || sock_fd >= MAX_FDS || !g_connections[sock_fd]) {
        return;
    }

    if (epoll_del_fd(epoll_fd, sock_fd) != 0) {
        fprintf(stderr, "Failed to remove fd %d from epoll\n", sock_fd);
    }

    connection_reset(g_connections[sock_fd]);
    free(g_connections[sock_fd]);
    g_connections[sock_fd] = NULL;
}

/**
 * Handles incoming connections from the listen socket.
 */
static void handle_new_connection(int listen_fd, int epoll_fd)
{
    struct sockaddr_storage client_addr;
    socklen_t client_len = sizeof(client_addr);

    while (1) {
        int conn_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &client_len);
        if (conn_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            break;
        }

        if (conn_fd >= MAX_FDS) {
            fprintf(stderr, "Too many connections (fd > MAX_FDS)\n");
            if (close(conn_fd) != 0) {
                perror("close overflow fd");
            }
            continue;
        }

        if (make_socket_non_blocking(conn_fd) == -1) {
            if (close(conn_fd) != 0) {
                perror("close failed non-blocking");
            }
            continue;
        }

        g_connections[conn_fd] = (connection_t *)malloc(sizeof(connection_t));
        if (!g_connections[conn_fd]) {
            perror("malloc connection");
            if (close(conn_fd) != 0) {
                perror("close failed malloc");
            }
            continue;
        }

        connection_init(g_connections[conn_fd], conn_fd);

        if (epoll_add_fd(epoll_fd, conn_fd, EPOLLIN | EPOLLET) == -1) {
            free(g_connections[conn_fd]);
            g_connections[conn_fd] = NULL;
            if (close(conn_fd) != 0) {
                perror("close failed epoll_add");
            }
            continue;
        }
    }
}

/**
 * Moves data for one client: read what is available, copy it to the write
 * buffer, and write as much as the socket accepts. With edge-triggered epoll
 * the kernel does not report data that was already waiting, so this repeats
 * until no more progress can be made.
 * Returns -1 if the connection failed and must be closed, 0 otherwise.
 */
static int pump_connection(connection_t *conn)
{
    while (1) {
        ssize_t nread = 0;
        if (conn->state == CONN_STATE_CONNECTED) {
            nread = connection_read(conn);
            if (nread < 0) {
                return -1;
            }
        }

        size_t moved = connection_process_echo(conn);

        ssize_t written = 0;
        if (connection_has_pending_write(conn)) {
            written = connection_write(conn);
            if (written < 0) {
                return -1;
            }
        }
        if (connection_has_pending_write(conn)) {
            // The socket send buffer is full. Wait for EPOLLOUT.
            return 0;
        }
        // Stop only when a round moved nothing at all. A write can empty a
        // full write buffer, which lets the next round copy bytes that are
        // still waiting in the read buffer; no new event would report them.
        if (nread == 0 && moved == 0 && written == 0) {
            return 0;
        }
    }
}

/**
 * Processes events on a client socket.
 */
static void process_client_event(int epoll_fd, int sock_fd, uint32_t event_mask)
{
    connection_t *conn = g_connections[sock_fd];
    if (!conn) {
        return;
    }

    if (event_mask & EPOLLERR) {
        close_connection(epoll_fd, sock_fd);
        return;
    }

    if (pump_connection(conn) == -1) {
        close_connection(epoll_fd, sock_fd);
        return;
    }

    int pending = connection_has_pending_write(conn);

    // The client closed its side and everything it sent has been echoed back.
    if (conn->state == CONN_STATE_CLOSING && !pending && conn->read_len == 0) {
        close_connection(epoll_fd, sock_fd);
        return;
    }
    // Both directions are closed, so pending data can never be delivered.
    if ((event_mask & EPOLLHUP) && conn->state == CONN_STATE_CLOSING) {
        close_connection(epoll_fd, sock_fd);
        return;
    }

    uint32_t new_events = EPOLLET;
    if (conn->state == CONN_STATE_CONNECTED) {
        new_events |= EPOLLIN;
    }
    if (pending) {
        new_events |= EPOLLOUT;
    }

    if (epoll_mod_fd(epoll_fd, sock_fd, new_events) == -1) {
        close_connection(epoll_fd, sock_fd);
    }
}

/**
 * Dispatches events from the epoll loop.
 */
static void
dispatch_events(int epoll_fd, int listen_fd, struct epoll_event *events, int event_count)
{
    for (int i = 0; i < event_count; i++) {
        int sock_fd = events[i].data.fd;
        uint32_t event_mask = events[i].events;

        if (sock_fd == listen_fd) {
            handle_new_connection(listen_fd, epoll_fd);
        } else {
            process_client_event(epoll_fd, sock_fd, event_mask);
        }
    }
}

int server_run(const char *port, int backlog)
{
    int listen_fd = -1;
    int epoll_fd = -1;
    struct epoll_event events[MAX_EVENTS];

    listen_fd = make_listen_socket(port, backlog);
    if (listen_fd == -1) {
        fprintf(stderr, "Failed to create listening socket on port %s\n", port);
        return -1;
    }

    epoll_fd = epoll_init();
    if (epoll_fd == -1) {
        if (close(listen_fd) != 0) {
            perror("close listen_fd");
        }
        return -1;
    }

    if (epoll_add_fd(epoll_fd, listen_fd, EPOLLIN | EPOLLET) == -1) {
        if (close(listen_fd) != 0) {
            perror("close listen_fd");
        }
        if (close(epoll_fd) != 0) {
            perror("close epoll_fd");
        }
        return -1;
    }

    printf("Server listening on port %s with backlog %d\n", port, backlog);
    // Flush so that scripts reading our output see the line immediately.
    fflush(stdout);

    int status = 0;

    while (g_server_running) {
        int event_count = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);

        if (event_count == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("epoll_wait");
            status = -1;
            break;
        }

        dispatch_events(epoll_fd, listen_fd, events, event_count);
    }

    printf("Server shutting down...\n");
    if (close(listen_fd) != 0) {
        perror("close listen_fd");
    }
    if (close(epoll_fd) != 0) {
        perror("close epoll_fd");
    }

    for (int i = 0; i < MAX_FDS; i++) {
        if (g_connections[i]) {
            if (close(i) != 0) {
                perror("close connection");
            }
            free(g_connections[i]);
            g_connections[i] = NULL;
        }
    }
    return status;
}
