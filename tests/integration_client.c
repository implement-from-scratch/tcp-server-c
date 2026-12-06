/*
 * Integration client: opens many concurrent connections to a running server
 * and checks that every byte sent comes back unchanged.
 *
 * Usage: integration_client <port>
 *
 * Message sizes cover a single byte, exactly one server buffer (4096), one
 * byte more than a buffer, and sizes far larger than the socket buffers, which
 * forces the server through its partial-write path. Half of the clients close
 * their write side after sending (like `nc -N`), and must still receive the
 * full echo followed by EOF.
 */

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define NUM_CLIENTS 24
#define TIMEOUT_MS 10000

static const size_t MESSAGE_SIZES[] = {1, 100, 4096, 4097, 65536, 262144};
#define NUM_SIZES (sizeof(MESSAGE_SIZES) / sizeof(MESSAGE_SIZES[0]))

static const char *g_port = NULL;

typedef struct {
    int id;
    size_t size;
    int half_close;
    int ok;
    char error[128];
    int saved_errno; // formatted in main: strerror is not thread safe
} client_job_t;

static int connect_to_server(void)
{
    struct addrinfo hints;
    struct addrinfo *result = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo("localhost", g_port, &hints, &result) != 0) {
        return -1;
    }

    int sock_fd = -1;
    for (struct addrinfo *ai = result; ai != NULL; ai = ai->ai_next) {
        sock_fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (sock_fd == -1) {
            continue;
        }
        if (connect(sock_fd, ai->ai_addr, ai->ai_addrlen) == 0) {
            break;
        }
        close(sock_fd);
        sock_fd = -1;
    }
    freeaddrinfo(result);
    return sock_fd;
}

static void *run_client(void *arg)
{
    client_job_t *job = (client_job_t *)arg;
    unsigned char *sent = malloc(job->size);
    unsigned char *received = malloc(job->size);
    if (!sent || !received) {
        snprintf(job->error, sizeof(job->error), "out of memory");
        goto out;
    }
    for (size_t i = 0; i < job->size; i++) {
        sent[i] = (unsigned char)((i * 31 + (size_t)job->id) & 0xff);
    }

    int sock_fd = connect_to_server();
    if (sock_fd == -1) {
        snprintf(job->error, sizeof(job->error), "connect failed");
        goto out;
    }
    if (fcntl(sock_fd, F_SETFL, fcntl(sock_fd, F_GETFL, 0) | O_NONBLOCK) == -1) {
        snprintf(job->error, sizeof(job->error), "fcntl failed");
        close(sock_fd);
        goto out;
    }

    size_t nsent = 0;
    size_t nrecv = 0;
    int write_closed = 0;
    int got_eof = 0;

    // Write and read at the same time. Writing everything first would
    // deadlock once both directions' socket buffers are full.
    while (!got_eof && !(nrecv == job->size && !job->half_close)) {
        struct pollfd pfd = {.fd = sock_fd, .events = POLLIN, .revents = 0};
        if (nsent < job->size) {
            pfd.events |= POLLOUT;
        }
        int ready = poll(&pfd, 1, TIMEOUT_MS);
        if (ready == 0) {
            snprintf(job->error,
                     sizeof(job->error),
                     "timeout: sent %zu, received %zu of %zu",
                     nsent,
                     nrecv,
                     job->size);
            break;
        }
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            job->saved_errno = errno;
            snprintf(job->error, sizeof(job->error), "poll");
            break;
        }

        if ((pfd.revents & POLLOUT) && nsent < job->size) {
            ssize_t nbytes = write(sock_fd, sent + nsent, job->size - nsent);
            if (nbytes > 0) {
                nsent += (size_t)nbytes;
            } else if (nbytes < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                job->saved_errno = errno;
                snprintf(job->error, sizeof(job->error), "write");
                break;
            }
        }
        if (job->half_close && nsent == job->size && !write_closed) {
            if (shutdown(sock_fd, SHUT_WR) != 0) {
                job->saved_errno = errno;
                snprintf(job->error, sizeof(job->error), "shutdown");
                break;
            }
            write_closed = 1;
        }

        if (pfd.revents & (POLLIN | POLLHUP | POLLERR)) {
            unsigned char buf[16384];
            ssize_t nbytes = read(sock_fd, buf, sizeof(buf));
            if (nbytes > 0) {
                if (nrecv + (size_t)nbytes > job->size) {
                    snprintf(job->error, sizeof(job->error), "received more than was sent");
                    break;
                }
                memcpy(received + nrecv, buf, (size_t)nbytes);
                nrecv += (size_t)nbytes;
            } else if (nbytes == 0) {
                got_eof = 1;
            } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                job->saved_errno = errno;
                snprintf(job->error, sizeof(job->error), "read");
                break;
            }
        }
    }
    close(sock_fd);

    if (job->error[0] == '\0') {
        if (nrecv != job->size) {
            snprintf(job->error,
                     sizeof(job->error),
                     "received %zu of %zu bytes before EOF",
                     nrecv,
                     job->size);
        } else if (memcmp(sent, received, job->size) != 0) {
            snprintf(job->error, sizeof(job->error), "echoed data differs from data sent");
        } else if (job->half_close && !got_eof) {
            snprintf(job->error, sizeof(job->error), "server did not close after echoing");
        } else {
            job->ok = 1;
        }
    }

out:
    free(sent);
    free(received);
    return NULL;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        return 2;
    }
    g_port = argv[1];

    pthread_t threads[NUM_CLIENTS];
    client_job_t jobs[NUM_CLIENTS];
    memset(jobs, 0, sizeof(jobs));

    for (int i = 0; i < NUM_CLIENTS; i++) {
        jobs[i].id = i;
        jobs[i].size = MESSAGE_SIZES[(size_t)i % NUM_SIZES];
        jobs[i].half_close = (i / (int)NUM_SIZES) % 2;
        if (pthread_create(&threads[i], NULL, run_client, &jobs[i]) != 0) {
            fprintf(stderr, "pthread_create failed\n");
            return 1;
        }
    }

    int failures = 0;
    for (int i = 0; i < NUM_CLIENTS; i++) {
        pthread_join(threads[i], NULL);
        printf("%s client %2d: %6zu bytes%s%s%s%s%s\n",
               jobs[i].ok ? "ok:  " : "FAIL:",
               jobs[i].id,
               jobs[i].size,
               jobs[i].half_close ? ", half-close" : "",
               jobs[i].ok ? "" : ": ",
               jobs[i].error,
               jobs[i].saved_errno ? ": " : "",
               jobs[i].saved_errno ? strerror(jobs[i].saved_errno) : "");
        if (!jobs[i].ok) {
            failures++;
        }
    }

    if (failures != 0) {
        printf("%d of %d clients failed.\n", failures, NUM_CLIENTS);
        return 1;
    }
    printf("All %d clients received a correct echo.\n", NUM_CLIENTS);
    return 0;
}
