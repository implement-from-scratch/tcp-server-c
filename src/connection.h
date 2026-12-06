#ifndef CONNECTION_H
#define CONNECTION_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define CONN_BUF_SIZE 4096

typedef enum {
    CONN_STATE_NONE = 0,
    CONN_STATE_CONNECTED,
    CONN_STATE_CLOSING,
    CONN_STATE_CLOSED
} connection_state_t;

typedef struct {
    int fd;
    connection_state_t state;

    // Read buffer
    char read_buf[CONN_BUF_SIZE];
    size_t read_len; // Amount of data currently in read_buf
    size_t read_pos; // Current reading position (if processing stream)

    // Write buffer (for echoing back)
    char write_buf[CONN_BUF_SIZE];
    size_t write_len; // Amount of data waiting to be written
    size_t write_pos; // Amount of data already written

    // Statistics
    uint64_t bytes_received;
    uint64_t bytes_sent;

} connection_t;

/**
 * Initializes a new connection structure.
 */
void connection_init(connection_t *conn, int fd);

/**
 * Resets a connection structure for reuse.
 */
void connection_reset(connection_t *conn);

/**
 * Reads data from the socket into the read buffer until the socket would
 * block, the buffer is full, or the peer closes its side.
 * Returns the number of bytes read (which may be 0), or -1 on error.
 * On EOF, sets conn->state to CONN_STATE_CLOSING.
 */
ssize_t connection_read(connection_t *conn);

/**
 * Writes data from the write buffer to the socket until it is empty or the
 * socket would block.
 * Returns the number of bytes written, -1 on error.
 */
ssize_t connection_write(connection_t *conn);

/**
 * Copies data from read buffer to write buffer (echo logic).
 * Returns number of bytes copied.
 */
size_t connection_process_echo(connection_t *conn);

/**
 * Returns non-zero if the write buffer still holds data for the client.
 */
int connection_has_pending_write(const connection_t *conn);

#endif // CONNECTION_H
