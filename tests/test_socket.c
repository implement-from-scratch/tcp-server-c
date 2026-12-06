#include "../src/socket_ops.h"

#include <assert.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

// Port "0" asks the kernel for any free port, so the tests never collide
// with a server or another test that is already running.

static void test_create_and_bind(void)
{
    printf("Testing create_and_bind...\n");
    int sfd = create_and_bind("0");
    assert(sfd >= 0);

    struct sockaddr_storage addr;
    socklen_t len = sizeof(addr);
    assert(getsockname(sfd, (struct sockaddr *)&addr, &len) == 0);
    assert(addr.ss_family == AF_INET || addr.ss_family == AF_INET6);

    int reuse = 0;
    socklen_t optlen = sizeof(reuse);
    assert(getsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &reuse, &optlen) == 0);
    assert(reuse != 0);

    close(sfd);
    printf("PASSED\n");
}

static void test_create_and_bind_invalid_port(void)
{
    printf("Testing create_and_bind with an invalid port...\n");
    assert(create_and_bind("not-a-port") == -1);
    printf("PASSED\n");
}

static void test_make_listen_socket(void)
{
    printf("Testing make_listen_socket...\n");
    int sfd = make_listen_socket("0", 10);
    assert(sfd >= 0);

    int accepting = 0;
    socklen_t optlen = sizeof(accepting);
    assert(getsockopt(sfd, SOL_SOCKET, SO_ACCEPTCONN, &accepting, &optlen) == 0);
    assert(accepting != 0);

    int flags = fcntl(sfd, F_GETFL, 0);
    assert(flags != -1 && (flags & O_NONBLOCK));

    close(sfd);
    printf("PASSED\n");
}

static void test_make_socket_non_blocking(void)
{
    printf("Testing make_socket_non_blocking...\n");
    int fds[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    assert((fcntl(fds[0], F_GETFL, 0) & O_NONBLOCK) == 0);
    assert(make_socket_non_blocking(fds[0]) == 0);
    assert(fcntl(fds[0], F_GETFL, 0) & O_NONBLOCK);
    close(fds[0]);
    close(fds[1]);
    printf("PASSED\n");
}

int main(void)
{
    printf("=== Running Socket Tests ===\n");
    test_create_and_bind();
    test_create_and_bind_invalid_port();
    test_make_listen_socket();
    test_make_socket_non_blocking();
    printf("=== Socket Tests Complete ===\n");
    return 0;
}
