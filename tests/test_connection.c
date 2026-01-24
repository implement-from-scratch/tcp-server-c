#include "../src/connection.h"
#include "../src/socket_ops.h" // Needed for make_socket_non_blocking

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

void test_connection_init(void)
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

void test_read_write_echo(void)
{
    printf("Testing read/write/echo via socketpair...\n");

    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == -1) {
        perror("socketpair");
        return;
    }

    // sv[0] is strictly for our connection_t
    // sv[1] acts as the "client"

    // IMPORTANT: Set sv[0] to non-blocking so connection_read loop terminates
    if (make_socket_non_blocking(sv[0]) == -1) {
        perror("make_socket_non_blocking");
        return;
    }

    // Write to client side
    const char *msg = "Hello";
    write(sv[1], msg, strlen(msg));

    connection_t conn;
    connection_init(&conn, sv[0]);

    // Test Read
    ssize_t n = connection_read(&conn);
    assert(n == 5);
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
    ssize_t nrecv = read(sv[1], buf, sizeof(buf));
    buf[nrecv] = '\0';
    assert(nrecv == 5);
    assert(strcmp(buf, "Hello") == 0);

    close(sv[0]);
    close(sv[1]);
    printf("PASSED\n");
}

int main(void)
{
    printf("=== Running Connection Tests ===\n");
    test_connection_init();
    test_read_write_echo();
    printf("=== Connection Tests Complete ===\n");
    return 0;
}
