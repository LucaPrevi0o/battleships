#ifndef BATTLESHIPS_NETWORK_H
#define BATTLESHIPS_NETWORK_H

#include "network_protocol.h"

#include <stdint.h>

#define NETWORK_DATA_CAPACITY (NETWORK_MAX_LINE + 1)

typedef enum {
    NETWORK_ROLE_HOST,
    NETWORK_ROLE_JOIN
} NetworkRole;

typedef enum {
    NETWORK_COMMAND_SEND,
    NETWORK_COMMAND_SHUTDOWN
} NetworkCommandType;

typedef struct {
    NetworkCommandType type;
    uint16_t length;
    char data[NETWORK_DATA_CAPACITY];
} NetworkCommand;

typedef enum {
    NETWORK_EVENT_CONNECTED,
    NETWORK_EVENT_MESSAGE,
    NETWORK_EVENT_DISCONNECTED,
    NETWORK_EVENT_PROTOCOL_ERROR,
    NETWORK_EVENT_ERROR,
    NETWORK_EVENT_STOPPED
} NetworkEventType;

typedef struct {
    NetworkEventType type;
    int error_code;
    uint16_t length;
    char data[NETWORK_DATA_CAPACITY];
} NetworkEvent;

int network_send_command(int fd, NetworkCommandType type, const char *line);
int network_receive_command(int fd, NetworkCommand *command);
int network_receive_event(int fd, NetworkEvent *event);
int network_child_run(NetworkRole role, const char *host, const char *port,
                      int command_fd, int event_fd);

#endif
