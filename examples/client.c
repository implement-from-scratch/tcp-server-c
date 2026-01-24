#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define BUF_SIZE 4096

// Simple client that connects, sends data, and expects echo
int main(int argc, char *argv[])
{
    const char *host = "localhost";
    const char *port = "8080";

    if (argc > 1) {
        host = argv[1];
    }
    if (argc > 2) {
        port = argv[2];
    }

    struct addrinfo hints;
    struct addrinfo *result = NULL;
    struct addrinfo *addr_iter = NULL;
    int conn_fd = -1;
    int status = 0;

    memset(&hints, 0, sizeof(struct addrinfo));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    status = getaddrinfo(host, port, &hints, &result);
    if (status != 0) {
        if (fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status)) < 0) {
            perror("fprintf failed");
        }
        return EXIT_FAILURE;
    }

    for (addr_iter = result; addr_iter != NULL; addr_iter = addr_iter->ai_next) {
        conn_fd = socket(addr_iter->ai_family, addr_iter->ai_socktype, addr_iter->ai_protocol);
        if (conn_fd == -1) {
            continue;
        }

        if (connect(conn_fd, addr_iter->ai_addr, addr_iter->ai_addrlen) != -1) {
            break;
        }

        if (close(conn_fd) != 0) {
            perror("close failed during iteration");
        }
        conn_fd = -1;
    }

    freeaddrinfo(result);

    if (addr_iter == NULL) {
        if (fprintf(stderr, "Could not connect to %s:%s\n", host, port) < 0) {
            perror("fprintf failed");
        }
        return EXIT_FAILURE;
    }

    if (printf("Connected to %s:%s\n", host, port) < 0) {
        perror("printf failed");
    }

    // Send loop
    // For demo, we just send stdin or a fixed message
    const char *msg = "Hello from TCP Client!";
    if (write(conn_fd, msg, strlen(msg)) != (ssize_t)strlen(msg)) {
        perror("write");
        if (close(conn_fd) != 0) {
            perror("close after write failed");
        }
        return EXIT_FAILURE;
    }

    if (printf("Sent: %s\n", msg) < 0) {
        perror("printf failed");
    }

    // Read echo
    char buf[BUF_SIZE];
    ssize_t nread = read(conn_fd, buf, BUF_SIZE - 1);
    if (nread <= 0) {
        if (nread < 0) {
            perror("read");
        } else {
            if (fprintf(stderr, "Server closed connection\n") < 0) {
                perror("fprintf failed");
            }
        }
        if (close(conn_fd) != 0) {
            perror("close after read failed");
        }
        return EXIT_FAILURE;
    }

    buf[nread] = '\0';
    if (printf("Received: %s\n", buf) < 0) {
        perror("printf failed");
    }

    if (strcmp(msg, buf) == 0) {
        if (printf("SUCCESS: Echo matches.\n") < 0) {
            perror("printf failed");
        }
    } else {
        if (printf("FAILURE: Echo mismatch.\n") < 0) {
            perror("printf failed");
        }
    }

    if (close(conn_fd) != 0) {
        perror("close failed");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
