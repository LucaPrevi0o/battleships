#include "network_protocol.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static void test_valid_messages(void)
{
    static const char hello[] = "BS1 HELLO";
    static const char fire[] = "BS1 FIRE 4 7";

    assert(network_line_validate(hello, sizeof(hello) - 1) == 0);
    assert(network_line_validate(fire, sizeof(fire) - 1) == 0);
}

static void test_invalid_messages(void)
{
    static const char wrong_version[] = "BS2 HELLO";
    static const char empty_type[] = "BS1 ";
    static const char embedded_newline[] = "BS1 FIRE\n0 1";
    static const char embedded_tab[] = "BS1 FIRE\t0 1";
    static const char embedded_nul[] = {'B', 'S', '1', ' ', 'X', '\0', 'Y'};
    char oversized[NETWORK_MAX_LINE + 1];
    memset(oversized, 'X', sizeof(oversized));

    assert(network_line_validate(NULL, 5) == -1);
    assert(network_line_validate("BS1", 3) == -1);
    assert(network_line_validate(wrong_version, sizeof(wrong_version) - 1) == -1);
    assert(network_line_validate(empty_type, sizeof(empty_type) - 1) == -1);
    assert(network_line_validate(embedded_newline, sizeof(embedded_newline) - 1) == -1);
    assert(network_line_validate(embedded_tab, sizeof(embedded_tab) - 1) == -1);
    assert(network_line_validate(embedded_nul, sizeof(embedded_nul)) == -1);
    assert(network_line_validate(oversized, sizeof(oversized)) == -1);
    assert(errno == EMSGSIZE);
}

int main(void)
{
    test_valid_messages();
    test_invalid_messages();
    puts("network protocol tests passed");
    return 0;
}
