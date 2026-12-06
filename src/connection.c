#include "connection.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

void connection_init(connection_t *conn, int sock_fd)
{
    conn->fd = sock_fd;
    conn->state = CONN_STATE_CONNECTED;
    conn->read_len = 0;
    conn->read_pos = 0;
    conn->write_len = 0;
    conn->write_pos = 0;
    conn->bytes_received = 0;
    conn->bytes_sent = 0;

    // We don't strictly need to zero the buffers, but it helps debugging
    memset(conn->read_buf, 0, CONN_BUF_SIZE);
    memset(conn->write_buf, 0, CONN_BUF_SIZE);
}

void connection_reset(connection_t *conn)
{
    if (conn->fd != -1) {
        close(conn->fd);
    }
    conn->fd = -1;
    conn->state = CONN_STATE_NONE;
}

ssize_t connection_read(connection_t *conn)
{
    ssize_t total_read = 0;

    while (1) {
        // Calculate available space in read buffer
        size_t available = CONN_BUF_SIZE - conn->read_len;
        if (available == 0) {
            // Buffer full. Stop reading until the echo logic drains it.
            break;
        }

        ssize_t bytes_read = read(conn->fd, conn->read_buf + conn->read_len, available);
        if (bytes_read == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // No more data available right now
                break;
            } else if (errno == EINTR) {
                continue;
            } else {
                // Error
                perror("read");
                return -1;
            }
        } else if (bytes_read == 0) {
            // EOF: the client will send nothing more. Data already read in
            // this call is still returned so that it can be echoed before
            // the connection is closed.
            conn->state = CONN_STATE_CLOSING;
            break;
        }

        conn->read_len += (size_t)bytes_read;
        conn->bytes_received += (uint64_t)bytes_read;
        total_read += bytes_read;
    }

    return total_read;
}

ssize_t connection_write(connection_t *conn)
{
    ssize_t total_written = 0;

    while (conn->write_pos < conn->write_len) {
        size_t to_write = conn->write_len - conn->write_pos;
        ssize_t bytes_written = write(conn->fd, conn->write_buf + conn->write_pos, to_write);

        if (bytes_written == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            } else if (errno == EINTR) {
                continue;
            } else {
                perror("write");
                return -1;
            }
        }

        conn->write_pos += (size_t)bytes_written;
        conn->bytes_sent += (uint64_t)bytes_written;
        total_written += bytes_written;
    }

    // If we wrote everything, reset write buffer
    if (conn->write_pos == conn->write_len) {
        conn->write_pos = 0;
        conn->write_len = 0;
    } else {
        // Compact write buffer if needed?
        if (conn->write_pos > 0 && conn->write_len > 0) {
            size_t remaining = conn->write_len - conn->write_pos;
            memmove(conn->write_buf, conn->write_buf + conn->write_pos, remaining);
            conn->write_len = remaining;
            conn->write_pos = 0;
        }
    }

    return total_written;
}

size_t connection_process_echo(connection_t *conn)
{
    size_t processed = 0;

    // Data available to process
    size_t data_available = conn->read_len - conn->read_pos;
    if (data_available == 0) {
        return 0;
    }

    // Space available in write buffer
    size_t space_available = CONN_BUF_SIZE - conn->write_len;

    size_t to_copy = (data_available < space_available) ? data_available : space_available;

    if (to_copy > 0) {
        memcpy(conn->write_buf + conn->write_len, conn->read_buf + conn->read_pos, to_copy);
        conn->write_len += to_copy;
        conn->read_pos += to_copy;
        processed += to_copy;
    }

    // If we processed everything in read buffer, reset it
    if (conn->read_pos == conn->read_len) {
        conn->read_pos = 0;
        conn->read_len = 0;
    } else {
        // Compact read buffer to avoid running out of space at the end
        size_t remaining = conn->read_len - conn->read_pos;
        memmove(conn->read_buf, conn->read_buf + conn->read_pos, remaining);
        conn->read_len = remaining;
        conn->read_pos = 0;
    }

    return processed;
}

int connection_has_pending_write(const connection_t *conn)
{
    return conn->write_pos < conn->write_len;
}
