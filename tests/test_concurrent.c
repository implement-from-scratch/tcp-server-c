
#include <netdb.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define NUM_THREADS 10
#define SERVER_PORT "8080"
#define TEST_HOST "localhost"

void *client_thread(void *arg)
{
    (void)arg;
    struct addrinfo hints;
    struct addrinfo *result = NULL;
    int sock_fd = -1;
    char buf[128];
    const char *msg = "ThreadPing";

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(TEST_HOST, SERVER_PORT, &hints, &result) != 0) {
        return NULL;
    }

    sock_fd = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (sock_fd == -1) {
        freeaddrinfo(result);
        return NULL;
    }

    if (connect(sock_fd, result->ai_addr, result->ai_addrlen) == -1) {
        close(sock_fd);
        freeaddrinfo(result);
        return NULL; // Connect failed
    }

    write(sock_fd, msg, strlen(msg));
    read(sock_fd, buf, sizeof(buf));

    close(sock_fd);
    freeaddrinfo(result);
    return NULL;
}

int main(void)
{
    printf("=== Running Concurrent Tests ===\n");
    printf("Note: This test requires the server to be running on %s\n", SERVER_PORT);

    pthread_t threads[NUM_THREADS];

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], NULL, client_thread, NULL);
    }

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    printf("Spawned %d client threads. (Check server stats if possible)\n", NUM_THREADS);
    printf("=== Concurrent Tests Complete ===\n");
    return 0;
}
