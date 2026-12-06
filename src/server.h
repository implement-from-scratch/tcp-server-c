#ifndef SERVER_H
#define SERVER_H

/**
 * Main loop of the server. Runs until SIGINT or SIGTERM.
 * port: Port string (e.g., "8080").
 * backlog: Listen backlog queue size.
 * Returns 0 after a clean shutdown, -1 if the server could not start or failed.
 */
int server_run(const char *port, int backlog);

/**
 * Sets the global running flag to 0, causing the main loop to exit.
 * Safe to call from signal handlers.
 */
void server_stop_signal_handler(int sig);

#endif // SERVER_H
