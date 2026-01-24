#include "../src/socket_ops.h" // Assumes correct -I path

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void test_create_and_bind(void)
{
    printf("Testing create_and_bind...\n");
    int sfd = create_and_bind("9999");
    if (sfd == -1) {
        printf("FAILED: Could not bind to port 9999. (Is it in use?)\n");
        // We don't abort main test suite if port is busy, but it fails this test.
    } else {
        printf("PASSED: Socket created and bound. FD: %d\n", sfd);
        close(sfd);
    }
}

void test_make_listen_socket(void)
{
    printf("Testing make_listen_socket...\n");
    int sfd = make_listen_socket("9998", 10);
    if (sfd == -1) {
        printf("FAILED: Could not listen on port 9998.\n");
    } else {
        printf("PASSED: Listen socket created. FD: %d\n", sfd);
        close(sfd);
    }
}

int main(void)
{
    printf("=== Running Socket Tests ===\n");
    test_create_and_bind();
    test_make_listen_socket();
    printf("=== Socket Tests Complete ===\n");
    return 0;
}
