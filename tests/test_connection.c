#include "../src/connection.h"
#include "../src/socket_ops.h" // Needed for make_socket_non_blocking

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void test_connection_init(void)
{
    printf("Testing connection_init...\n");
    connection_t conn;
    connection_init(&conn, 10);
    assert(conn.fd == 10);
    assert(conn.state == CONN_STATE_CONNECTED);
    assert(conn.read_len == 0);
    assert(conn.write_len == 0);
    printf("PASSED\n");
}

static void test_read_write_echo(void)
{
    printf("Testing read/write/echo via socketpair...\n");

    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);

    // sockets[0] is strictly for our connection_t
    // sockets[1] acts as the "client"

    // IMPORTANT: Set sockets[0] to non-blocking so connection_read loop terminates
    assert(make_socket_non_blocking(sockets[0]) == 0);

    // Write to client side
    const char *msg = "Hello";
    assert(write(sockets[1], msg, strlen(msg)) == 5);

    connection_t conn;
    connection_init(&conn, sockets[0]);

    // Test Read
    ssize_t bytes_read = connection_read(&conn);
    assert(bytes_read == 5);
    assert(conn.read_len == 5);
    assert(strncmp(conn.read_buf, "Hello", 5) == 0);

    // Test Echo Logic (Move read_buf -> write_buf)
    size_t processed = connection_process_echo(&conn);
    assert(processed == 5);
    assert(conn.read_len == 0); // Should be reset
    assert(conn.write_len == 5);
    assert(strncmp(conn.write_buf, "Hello", 5) == 0);

    // Test Write
    ssize_t written = connection_write(&conn);
    assert(written == 5);
    assert(conn.write_len == 0); // Should be reset

    // Verify client received it
    char buf[100];
    ssize_t bytes_received = read(sockets[1], buf, sizeof(buf) - 1);
    assert(bytes_received == 5);
    buf[bytes_received] = '\0';
    assert(strcmp(buf, "Hello") == 0);

    close(sockets[0]);
    close(sockets[1]);
    printf("PASSED\n");
}

static void test_read_would_block(void)
{
    printf("Testing read with no data available...\n");
    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
    assert(make_socket_non_blocking(sockets[0]) == 0);

    connection_t conn;
    connection_init(&conn, sockets[0]);
    assert(connection_read(&conn) == 0);
    assert(conn.state == CONN_STATE_CONNECTED);

    close(sockets[0]);
    close(sockets[1]);
    printf("PASSED\n");
}

static void test_read_data_then_eof(void)
{
    printf("Testing read of data followed by EOF...\n");
    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
    assert(make_socket_non_blocking(sockets[0]) == 0);

    // The client sends data and closes its write side before the server reads.
    assert(write(sockets[1], "bye", 3) == 3);
    assert(shutdown(sockets[1], SHUT_WR) == 0);

    connection_t conn;
    connection_init(&conn, sockets[0]);
    // The data must be returned, not lost because EOF followed it.
    assert(connection_read(&conn) == 3);
    assert(conn.state == CONN_STATE_CLOSING);
    assert(strncmp(conn.read_buf, "bye", 3) == 0);

    close(sockets[0]);
    close(sockets[1]);
    printf("PASSED\n");
}

static void test_read_buffer_full(void)
{
    printf("Testing read when the buffer is already full...\n");
    int sockets[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
    assert(make_socket_non_blocking(sockets[0]) == 0);
    assert(write(sockets[1], "x", 1) == 1);

    connection_t conn;
    connection_init(&conn, sockets[0]);
    conn.read_len = CONN_BUF_SIZE;
    // A full buffer reads nothing but is not EOF.
    assert(connection_read(&conn) == 0);
    assert(conn.state == CONN_STATE_CONNECTED);

    close(sockets[0]);
    close(sockets[1]);
    printf("PASSED\n");
}

static void test_echo_partial_when_write_buffer_full(void)
{
    printf("Testing echo when the write buffer has little space...\n");
    connection_t conn;
    connection_init(&conn, -1);
    memset(conn.read_buf, 'a', 100);
    conn.read_len = 100;
    conn.write_len = CONN_BUF_SIZE - 40;

    assert(connection_process_echo(&conn) == 40);
    assert(conn.write_len == CONN_BUF_SIZE);
    // The 60 bytes that did not fit are moved to the front of read_buf.
    assert(conn.read_len == 60);
    assert(conn.read_pos == 0);
    assert(connection_has_pending_write(&conn));
    printf("PASSED\n");
}

int main(void)
{
    printf("=== Running Connection Tests ===\n");
    test_connection_init();
    test_read_write_echo();
    test_read_would_block();
    test_read_data_then_eof();
    test_read_buffer_full();
    test_echo_partial_when_write_buffer_full();
    printf("=== Connection Tests Complete ===\n");
    return 0;
}
