#define _POSIX_C_SOURCE 200809L

#include "network.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

static int read_full(int fd, void *buffer, size_t length)
{
    size_t offset = 0;
    char *bytes = buffer;

    while (offset < length) {
        ssize_t count = read(fd, bytes + offset, length - offset);
        if (count == 0) {
            return offset == 0 ? 0 : -1;
        }
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        offset += (size_t)count;
    }
    return 1;
}

static int write_full(int fd, const void *buffer, size_t length)
{
    size_t offset = 0;
    const char *bytes = buffer;

    while (offset < length) {
        ssize_t count = write(fd, bytes + offset, length - offset);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (count == 0) {
            return -1;
        }
        offset += (size_t)count;
    }
    return 0;
}

int network_send_command(int fd, NetworkCommandType type, const char *line)
{
    NetworkCommand command = {.type = type};

    if (type == NETWORK_COMMAND_SEND) {
        if (line == NULL) {
            errno = EINVAL;
            return -1;
        }
        size_t length = strlen(line);
        if (network_line_validate(line, length) < 0) {
            return -1;
        }
        command.length = (uint16_t)length;
        memcpy(command.data, line, length);
        command.data[length] = '\0';
    } else if (type != NETWORK_COMMAND_SHUTDOWN || line != NULL) {
        errno = EINVAL;
        return -1;
    }

    return write_full(fd, &command, sizeof(command));
}

int network_receive_command(int fd, NetworkCommand *command)
{
    if (command == NULL) {
        errno = EINVAL;
        return -1;
    }

    int result = read_full(fd, command, sizeof(*command));
    if (result != 1) {
        return result;
    }

    if (command->type == NETWORK_COMMAND_SHUTDOWN) {
        if (command->length != 0) {
            errno = EPROTO;
            return -1;
        }
    } else if (command->type == NETWORK_COMMAND_SEND) {
        if (command->length > NETWORK_MAX_LINE ||
            command->data[command->length] != '\0' ||
            network_line_validate(command->data, command->length) < 0) {
            errno = EPROTO;
            return -1;
        }
    } else {
        errno = EPROTO;
        return -1;
    }
    return 1;
}

static int send_event(int fd, NetworkEventType type, int error_code,
                      const char *data, size_t length)
{
    NetworkEvent event = {
        .type = type,
        .error_code = error_code
    };

    if (data == NULL && length > 0) {
        errno = EINVAL;
        return -1;
    }
    if (type == NETWORK_EVENT_MESSAGE && length > NETWORK_MAX_LINE) {
        errno = EMSGSIZE;
        return -1;
    }
    if (length > NETWORK_MAX_LINE) {
        length = NETWORK_MAX_LINE;
    }
    if (length > 0) {
        memcpy(event.data, data, length);
        event.data[length] = '\0';
        event.length = (uint16_t)length;
    }
    return write_full(fd, &event, sizeof(event));
}

static int send_event_text(int fd, NetworkEventType type, int error_code,
                           const char *text)
{
    return send_event(fd, type, error_code, text, strlen(text));
}

int network_receive_event(int fd, NetworkEvent *event)
{
    if (event == NULL) {
        errno = EINVAL;
        return -1;
    }

    int result = read_full(fd, event, sizeof(*event));
    if (result != 1) {
        return result;
    }
    if (event->type < NETWORK_EVENT_CONNECTED ||
        event->type > NETWORK_EVENT_STOPPED ||
        event->length > NETWORK_MAX_LINE ||
        event->data[event->length] != '\0') {
        errno = EPROTO;
        return -1;
    }
    if (event->type == NETWORK_EVENT_MESSAGE &&
        network_line_validate(event->data, event->length) < 0) {
        errno = EPROTO;
        return -1;
    }
    return 1;
}

static bool valid_port(const char *port)
{
    if (port == NULL || *port == '\0') {
        return false;
    }
    for (const char *cursor = port; *cursor != '\0'; cursor++) {
        if (*cursor < '0' || *cursor > '9') {
            return false;
        }
    }

    errno = 0;
    char *end = NULL;
    unsigned long number = strtoul(port, &end, 10);
    return errno == 0 && end != port && *end == '\0' &&
           number > 0 && number <= 65535;
}

static int create_host_listener(const char *port, int event_fd)
{
    struct addrinfo hints = {0};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    struct addrinfo *addresses = NULL;
    int lookup = getaddrinfo(NULL, port, &hints, &addresses);
    if (lookup != 0) {
        send_event_text(event_fd, NETWORK_EVENT_ERROR, lookup,
                        gai_strerror(lookup));
        return -1;
    }

    int listener = -1;
    int last_error = EADDRNOTAVAIL;
    for (struct addrinfo *address = addresses; address != NULL;
         address = address->ai_next) {
        listener = socket(address->ai_family, address->ai_socktype,
                          address->ai_protocol);
        if (listener < 0) {
            last_error = errno;
            continue;
        }

        int reuse = 1;
        if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse,
                       sizeof(reuse)) < 0 ||
            bind(listener, address->ai_addr, address->ai_addrlen) < 0 ||
            listen(listener, 1) < 0) {
            last_error = errno;
            close(listener);
            listener = -1;
            continue;
        }
        break;
    }
    freeaddrinfo(addresses);

    if (listener < 0) {
        char message[NETWORK_DATA_CAPACITY];
        int length = snprintf(message, sizeof(message), "listen: %s",
                              strerror(last_error));
        if (length < 0) {
            return -1;
        }
        send_event_text(event_fd, NETWORK_EVENT_ERROR, last_error, message);
    }
    return listener;
}

static int accept_peer(int listener, int command_fd, int event_fd)
{
    struct pollfd descriptors[2] = {
        {.fd = listener, .events = POLLIN},
        {.fd = command_fd, .events = POLLIN}
    };

    for (;;) {
        int ready = poll(descriptors, 2, -1);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (descriptors[1].revents & (POLLIN | POLLHUP)) {
            NetworkCommand command;
            int result = network_receive_command(command_fd, &command);
            if (result == 0 ||
                (result == 1 && command.type == NETWORK_COMMAND_SHUTDOWN)) {
                send_event(event_fd, NETWORK_EVENT_STOPPED, 0, NULL, 0);
                return -2;
            }
            if (result < 0) {
                send_event(event_fd, NETWORK_EVENT_PROTOCOL_ERROR, errno,
                           "invalid local network command",
                           sizeof("invalid local network command") - 1);
                return -1;
            }
            send_event_text(event_fd, NETWORK_EVENT_ERROR, EAGAIN,
                            "not connected yet");
        }
        if (descriptors[0].revents & POLLIN) {
            int peer = accept(listener, NULL, NULL);
            if (peer >= 0) {
                return peer;
            }
            if (errno != EINTR) {
                return -1;
            }
        }
        if ((descriptors[0].revents | descriptors[1].revents) &
            (POLLERR | POLLNVAL)) {
            errno = EIO;
            return -1;
        }
    }
}

static int connect_peer(const char *host, const char *port, int event_fd)
{
    struct addrinfo hints = {0};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *addresses = NULL;
    int lookup = getaddrinfo(host, port, &hints, &addresses);
    if (lookup != 0) {
        send_event_text(event_fd, NETWORK_EVENT_ERROR, lookup,
                        gai_strerror(lookup));
        return -1;
    }

    int peer = -1;
    int last_error = ECONNREFUSED;
    for (struct addrinfo *address = addresses; address != NULL;
         address = address->ai_next) {
        for (int attempt = 0; attempt < 50; attempt++) {
            peer = socket(address->ai_family, address->ai_socktype,
                          address->ai_protocol);
            if (peer < 0) {
                last_error = errno;
                break;
            }
            if (connect(peer, address->ai_addr, address->ai_addrlen) == 0) {
                break;
            }
            last_error = errno;
            close(peer);
            peer = -1;
            if (last_error != ECONNREFUSED && last_error != EINTR) {
                break;
            }
            struct timespec retry_delay = {.tv_sec = 0, .tv_nsec = 100000000};
            while (nanosleep(&retry_delay, &retry_delay) < 0 && errno == EINTR) {
            }
        }
        if (peer >= 0) {
            break;
        }
    }
    freeaddrinfo(addresses);

    if (peer < 0) {
        char message[NETWORK_DATA_CAPACITY];
        int length = snprintf(message, sizeof(message), "connect: %s",
                              strerror(last_error));
        if (length < 0) {
            return -1;
        }
        send_event_text(event_fd, NETWORK_EVENT_ERROR, last_error, message);
    }
    return peer;
}

static int send_line(int socket_fd, const NetworkCommand *command)
{
    char frame[NETWORK_DATA_CAPACITY + 1];
    memcpy(frame, command->data, command->length);
    frame[command->length] = '\n';
    size_t offset = 0;

    while (offset < (size_t)command->length + 1) {
        ssize_t count = send(socket_fd, frame + offset,
                             (size_t)command->length + 1 - offset,
                             MSG_NOSIGNAL);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (count == 0) {
            errno = EPIPE;
            return -1;
        }
        offset += (size_t)count;
    }
    return 0;
}

static int process_socket_data(int event_fd, const char *bytes, size_t length,
                               char *line, size_t *line_length)
{
    for (size_t i = 0; i < length; i++) {
        unsigned char byte = (unsigned char)bytes[i];
        if (byte == '\n') {
            if (network_line_validate(line, *line_length) < 0) {
                send_event(event_fd, NETWORK_EVENT_PROTOCOL_ERROR, errno,
                           "invalid network line",
                           sizeof("invalid network line") - 1);
                return -1;
            }
            if (send_event(event_fd, NETWORK_EVENT_MESSAGE, 0, line,
                           *line_length) < 0) {
                return -1;
            }
            *line_length = 0;
            continue;
        }
        if (byte < 0x20 || byte > 0x7e ||
            *line_length >= NETWORK_MAX_LINE) {
            int error = *line_length >= NETWORK_MAX_LINE ? EMSGSIZE : EINVAL;
            send_event(event_fd, NETWORK_EVENT_PROTOCOL_ERROR, error,
                       "invalid network frame",
                       sizeof("invalid network frame") - 1);
            return -1;
        }
        line[(*line_length)++] = (char)byte;
    }
    return 0;
}

static int run_connected_peer(int socket_fd, int command_fd, int event_fd)
{
    if (send_event(event_fd, NETWORK_EVENT_CONNECTED, 0, NULL, 0) < 0) {
        return -1;
    }

    struct pollfd descriptors[2] = {
        {.fd = socket_fd, .events = POLLIN},
        {.fd = command_fd, .events = POLLIN}
    };
    char line[NETWORK_MAX_LINE + 1];
    size_t line_length = 0;
    char bytes[512];

    for (;;) {
        int ready = poll(descriptors, 2, -1);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            int error = errno;
            send_event(event_fd, NETWORK_EVENT_ERROR, error, strerror(error),
                       strlen(strerror(error)));
            return -1;
        }

        if (descriptors[1].revents & (POLLIN | POLLHUP)) {
            NetworkCommand command;
            int result = network_receive_command(command_fd, &command);
            if (result == 0 ||
                (result == 1 && command.type == NETWORK_COMMAND_SHUTDOWN)) {
                shutdown(socket_fd, SHUT_RDWR);
                send_event(event_fd, NETWORK_EVENT_STOPPED, 0, NULL, 0);
                return 0;
            }
            if (result < 0) {
                int error = errno;
                send_event(event_fd, NETWORK_EVENT_PROTOCOL_ERROR, error,
                           "invalid local network command",
                           sizeof("invalid local network command") - 1);
                return -1;
            }
            if (send_line(socket_fd, &command) < 0) {
                int error = errno;
                send_event(event_fd, NETWORK_EVENT_ERROR, error,
                           strerror(error), strlen(strerror(error)));
                send_event(event_fd, NETWORK_EVENT_DISCONNECTED, error, NULL, 0);
                return -1;
            }
        }

        if (descriptors[0].revents & (POLLIN | POLLHUP)) {
            ssize_t count = recv(socket_fd, bytes, sizeof(bytes), 0);
            if (count == 0) {
                if (line_length > 0) {
                    send_event(event_fd, NETWORK_EVENT_PROTOCOL_ERROR,
                               EPROTO, "unterminated network frame",
                               sizeof("unterminated network frame") - 1);
                }
                send_event(event_fd, NETWORK_EVENT_DISCONNECTED, 0, NULL, 0);
                return 0;
            }
            if (count < 0) {
                if (errno == EINTR) {
                    continue;
                }
                int error = errno;
                send_event(event_fd, NETWORK_EVENT_ERROR, error,
                           strerror(error), strlen(strerror(error)));
                send_event(event_fd, NETWORK_EVENT_DISCONNECTED, error, NULL, 0);
                return -1;
            }
            if (process_socket_data(event_fd, bytes, (size_t)count, line,
                                    &line_length) < 0) {
                shutdown(socket_fd, SHUT_RDWR);
                send_event(event_fd, NETWORK_EVENT_DISCONNECTED, EPROTO, NULL, 0);
                return -1;
            }
        }

        if ((descriptors[0].revents | descriptors[1].revents) &
            (POLLERR | POLLNVAL)) {
            send_event(event_fd, NETWORK_EVENT_ERROR, EIO,
                       "network descriptor failed",
                       sizeof("network descriptor failed") - 1);
            return -1;
        }
    }
}

int network_child_run(NetworkRole role, const char *host, const char *port,
                      int command_fd, int event_fd)
{
    if ((role != NETWORK_ROLE_HOST && role != NETWORK_ROLE_JOIN) ||
        command_fd < 0 || event_fd < 0 || !valid_port(port) ||
        (role == NETWORK_ROLE_JOIN && (host == NULL || *host == '\0'))) {
        send_event(event_fd, NETWORK_EVENT_ERROR, EINVAL,
                   "invalid network configuration",
                   sizeof("invalid network configuration") - 1);
        errno = EINVAL;
        return -1;
    }

    struct sigaction ignore_pipe = {0};
    ignore_pipe.sa_handler = SIG_IGN;
    sigemptyset(&ignore_pipe.sa_mask);
    if (sigaction(SIGPIPE, &ignore_pipe, NULL) < 0) {
        int error = errno;
        send_event(event_fd, NETWORK_EVENT_ERROR, error, strerror(error),
                   strlen(strerror(error)));
        return -1;
    }

    int socket_fd;
    if (role == NETWORK_ROLE_HOST) {
        int listener = create_host_listener(port, event_fd);
        if (listener < 0) {
            return -1;
        }
        socket_fd = accept_peer(listener, command_fd, event_fd);
        int accept_error = errno;
        close(listener);
        if (socket_fd == -2) {
            return 0;
        }
        if (socket_fd < 0) {
            send_event(event_fd, NETWORK_EVENT_ERROR, accept_error,
                       strerror(accept_error), strlen(strerror(accept_error)));
            return -1;
        }
    } else {
        socket_fd = connect_peer(host, port, event_fd);
        if (socket_fd < 0) {
            return -1;
        }
    }

    int result = run_connected_peer(socket_fd, command_fd, event_fd);
    int saved_error = errno;
    close(socket_fd);
    errno = saved_error;
    return result;
}
