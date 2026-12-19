#include "app.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "host") == 0) {
        return battleships_run(NETWORK_ROLE_HOST, NULL, argv[2]);
    }
    if (argc == 4 && strcmp(argv[1], "join") == 0) {
        return battleships_run(NETWORK_ROLE_JOIN, argv[2], argv[3]);
    }

    fprintf(stderr, "Usage: %s host <port> | join <host> <port>\n", argv[0]);
    return 2;
}