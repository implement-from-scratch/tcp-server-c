#include "server.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * Sets up signal handlers for graceful shutdown and SIGPIPE ignoring.
 */
static void setup_signals(void)
{
    struct sigaction signal_action;
    memset(&signal_action, 0, sizeof(signal_action));
    signal_action.sa_handler = server_stop_signal_handler;
    if (sigemptyset(&signal_action.sa_mask) != 0) {
        perror("sigemptyset");
    }

    if (sigaction(SIGINT, &signal_action, NULL) == -1) {
        perror("sigaction SIGINT");
        exit(EXIT_FAILURE);
    }
    if (sigaction(SIGTERM, &signal_action, NULL) == -1) {
        perror("sigaction SIGTERM");
        exit(EXIT_FAILURE);
    }

    // Ignore SIGPIPE to prevent crash on write to closed socket
    struct sigaction signal_ignore;
    memset(&signal_ignore, 0, sizeof(signal_ignore));
    signal_ignore.sa_handler = SIG_IGN;
    if (sigemptyset(&signal_ignore.sa_mask) != 0) {
        perror("sigemptyset ignore");
    }
    if (sigaction(SIGPIPE, &signal_ignore, NULL) == -1) {
        perror("sigaction SIGPIPE");
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char *argv[])
{
    const char *port = "8080";
    int connection_backlog = 128; // Default backlog

    if (argc >= 2) {
        port = argv[1];
    }

    // Simple arg parsing
    // Usage: ./tcp_server [port] [backlog]
    if (argc >= 3) {
        char *end_ptr = NULL;
        long val = strtol(argv[2], &end_ptr, 10);
        if (end_ptr != argv[2] && *end_ptr == '\0') {
            connection_backlog = (int)val;
        }
    }

    setup_signals();

    return server_run(port, connection_backlog) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
