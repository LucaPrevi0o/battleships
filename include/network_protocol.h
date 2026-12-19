#ifndef BATTLESHIPS_NETWORK_PROTOCOL_H
#define BATTLESHIPS_NETWORK_PROTOCOL_H

#include <stddef.h>

#define NETWORK_MAX_LINE 256

int network_line_validate(const char *line, size_t length);

#endif
