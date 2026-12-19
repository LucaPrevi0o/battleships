#include "network_protocol.h"

#include <errno.h>

int network_line_validate(const char *line, size_t length)
{
    if (line == NULL || length < 5) {
        errno = EINVAL;
        return -1;
    }
    if (length > NETWORK_MAX_LINE) {
        errno = EMSGSIZE;
        return -1;
    }
    if (line[0] != 'B' || line[1] != 'S' || line[2] != '1' ||
        line[3] != ' ' || line[4] == ' ') {
        errno = EPROTONOSUPPORT;
        return -1;
    }

    for (size_t i = 0; i < length; i++) {
        unsigned char byte = (unsigned char)line[i];
        if (byte < 0x20 || byte > 0x7e) {
            errno = EINVAL;
            return -1;
        }
    }
    return 0;
}
