#include "../src/socket_ops.h"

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
    struct addrinfo hints, *res;
    int sfd;
    char buf[128];
    const char *msg = "ThreadPing";

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    if (getaddrinfo(TEST_HOST, SERVER_PORT, &hints, &res) != 0) {
        return NULL;
    }

    sfd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (sfd == -1) {
        freeaddrinfo(res);
        return NULL;
    }

    if (connect(sfd, res->ai_addr, res->ai_addrlen) == -1) {
        close(sfd);
        freeaddrinfo(res);
        return NULL; // Connect failed
    }

    write(sfd, msg, strlen(msg));
    read(sfd, buf, sizeof(buf));

    close(sfd);
    freeaddrinfo(res);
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
