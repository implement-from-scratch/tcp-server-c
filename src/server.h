#ifndef SERVER_H
#define SERVER_H

/**
 * Main loop of the server.
 * port: Port string (e.g., "8080").
 * backlog: Listen backlog queue size.
 */
void server_run(const char *port, int backlog);

/**
 * Sets the global running flag to 0, causing the main loop to exit.
 * Safe to call from signal handlers.
 */
void server_stop_signal_handler(int sig);

#endif // SERVER_H
