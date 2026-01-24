#include "server.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void setup_signals(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = server_stop_signal_handler;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction SIGINT");
        exit(EXIT_FAILURE);
    }
    if (sigaction(SIGTERM, &sa, NULL) == -1) {
        perror("sigaction SIGTERM");
        exit(EXIT_FAILURE);
    }

    // Ignore SIGPIPE to prevent crash on write to closed socket
    struct sigaction sa_pipe;
    memset(&sa_pipe, 0, sizeof(sa_pipe));
    sa_pipe.sa_handler = SIG_IGN;
    sigemptyset(&sa_pipe.sa_mask);
    if (sigaction(SIGPIPE, &sa_pipe, NULL) == -1) {
        perror("sigaction SIGPIPE");
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char *argv[])
{
    const char *port = "8080";
    int backlog = 128; // Default backlog

    if (argc >= 2) {
        port = argv[1];
    }

    // Simple arg parsing
    // Usage: ./tcp_server [port] [backlog]
    if (argc >= 3) {
        backlog = atoi(argv[2]);
    }

    setup_signals();

    server_run(port, backlog);

    return EXIT_SUCCESS;
}
