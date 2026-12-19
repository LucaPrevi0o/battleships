#define _POSIX_C_SOURCE 200809L

#include "network.h"

#include <arpa/inet.h>
#include <assert.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>

static void test_parent_network_ipc(void)
{
    int channel[2];
    assert(pipe(channel) == 0);

    assert(network_send_command(channel[1], NETWORK_COMMAND_SEND,
                                "BS1 HELLO") == 0);
    NetworkCommand command;
    assert(network_receive_command(channel[0], &command) == 1);
    assert(command.type == NETWORK_COMMAND_SEND);
    assert(command.length == strlen("BS1 HELLO"));
    assert(strcmp(command.data, "BS1 HELLO") == 0);

    assert(network_send_command(channel[1], NETWORK_COMMAND_SHUTDOWN,
                                NULL) == 0);
    assert(network_receive_command(channel[0], &command) == 1);
    assert(command.type == NETWORK_COMMAND_SHUTDOWN);
    close(channel[0]);
    close(channel[1]);
}

static uint16_t reserve_port(void)
{
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    assert(socket_fd >= 0);

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = 0
    };
    assert(bind(socket_fd, (struct sockaddr *)&address, sizeof(address)) == 0);
    socklen_t address_length = sizeof(address);
    assert(getsockname(socket_fd, (struct sockaddr *)&address,
                       &address_length) == 0);
    uint16_t port = ntohs(address.sin_port);
    close(socket_fd);
    return port;
}

static int connect_loopback(uint16_t port)
{
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = htons(port)
    };
    for (int attempt = 0; attempt < 100; attempt++) {
        int peer = socket(AF_INET, SOCK_STREAM, 0);
        assert(peer >= 0);
        if (connect(peer, (struct sockaddr *)&address, sizeof(address)) == 0) {
            return peer;
        }
        int error = errno;
        close(peer);
        if (error != ECONNREFUSED && error != EINTR) {
            errno = error;
            return -1;
        }
        struct timespec retry_delay = {.tv_sec = 0, .tv_nsec = 10000000};
        while (nanosleep(&retry_delay, &retry_delay) < 0 && errno == EINTR) {
        }
    }
    errno = ETIMEDOUT;
    return -1;
}

static void close_unless(int fd, int keep_one, int keep_two)
{
    if (fd != keep_one && fd != keep_two) {
        close(fd);
    }
}

static NetworkEvent receive_event(int fd, NetworkEventType expected_type)
{
    struct pollfd descriptor = {.fd = fd, .events = POLLIN};
    assert(poll(&descriptor, 1, 5000) == 1);
    assert(descriptor.revents & POLLIN);

    NetworkEvent event;
    assert(network_receive_event(fd, &event) == 1);
    assert(event.type == expected_type);
    return event;
}

static pid_t start_host_child(const char *port, int command_pipe[2],
                              int event_pipe[2])
{
    assert(pipe(command_pipe) == 0);
    assert(pipe(event_pipe) == 0);
    pid_t child = fork();
    assert(child >= 0);
    if (child == 0) {
        close_unless(command_pipe[0], command_pipe[0], event_pipe[1]);
        close_unless(command_pipe[1], command_pipe[0], event_pipe[1]);
        close_unless(event_pipe[0], command_pipe[0], event_pipe[1]);
        int result = network_child_run(NETWORK_ROLE_HOST, NULL, port,
                                       command_pipe[0], event_pipe[1]);
        _exit(result == 0 ? 0 : 1);
    }
    return child;
}

static pid_t start_join_child(const char *port, int command_pipe[2],
                              int event_pipe[2], int host_command_pipe[2],
                              int host_event_pipe[2])
{
    assert(pipe(command_pipe) == 0);
    assert(pipe(event_pipe) == 0);
    pid_t child = fork();
    assert(child >= 0);
    if (child == 0) {
        close_unless(command_pipe[0], command_pipe[0], event_pipe[1]);
        close_unless(command_pipe[1], command_pipe[0], event_pipe[1]);
        close_unless(event_pipe[0], command_pipe[0], event_pipe[1]);
        close_unless(host_command_pipe[0], command_pipe[0], event_pipe[1]);
        close_unless(host_command_pipe[1], command_pipe[0], event_pipe[1]);
        close_unless(host_event_pipe[0], command_pipe[0], event_pipe[1]);
        close_unless(host_event_pipe[1], command_pipe[0], event_pipe[1]);
        int result = network_child_run(NETWORK_ROLE_JOIN, "127.0.0.1", port,
                                       command_pipe[0], event_pipe[1]);
        _exit(result == 0 ? 0 : 1);
    }
    return child;
}

static void close_parent_pipes(int command_pipe[2], int event_pipe[2])
{
    close(command_pipe[0]);
    close(event_pipe[1]);
}

static void assert_child_status(pid_t child, int expected_status)
{
    int status;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFEXITED(status));
    assert(WEXITSTATUS(status) == expected_status);
}

static void test_host_join_exchange_and_disconnect(void)
{
    char port[6];
    snprintf(port, sizeof(port), "%u", reserve_port());

    int host_commands[2];
    int host_events[2];
    int join_commands[2];
    int join_events[2];
    pid_t host_child = start_host_child(port, host_commands, host_events);
    pid_t join_child = start_join_child(port, join_commands, join_events,
                                        host_commands, host_events);
    close_parent_pipes(host_commands, host_events);
    close_parent_pipes(join_commands, join_events);

    receive_event(host_events[0], NETWORK_EVENT_CONNECTED);
    receive_event(join_events[0], NETWORK_EVENT_CONNECTED);

    assert(network_send_command(join_commands[1], NETWORK_COMMAND_SEND,
                                "BS1 HELLO") == 0);
    NetworkEvent event = receive_event(host_events[0], NETWORK_EVENT_MESSAGE);
    assert(strcmp(event.data, "BS1 HELLO") == 0);

    assert(network_send_command(host_commands[1], NETWORK_COMMAND_SEND,
                                "BS1 ACCEPT") == 0);
    event = receive_event(join_events[0], NETWORK_EVENT_MESSAGE);
    assert(strcmp(event.data, "BS1 ACCEPT") == 0);

    assert(network_send_command(join_commands[1], NETWORK_COMMAND_SHUTDOWN,
                                NULL) == 0);
    receive_event(join_events[0], NETWORK_EVENT_STOPPED);
    receive_event(host_events[0], NETWORK_EVENT_DISCONNECTED);

    close(host_commands[1]);
    close(host_events[0]);
    close(join_commands[1]);
    close(join_events[0]);
    assert_child_status(host_child, 0);
    assert_child_status(join_child, 0);
}

static void test_reject_malformed_peer_line(void)
{
    char port[6];
    snprintf(port, sizeof(port), "%u", reserve_port());

    int host_commands[2];
    int host_events[2];
    pid_t host_child = start_host_child(port, host_commands, host_events);
    close_parent_pipes(host_commands, host_events);

    int peer = connect_loopback((uint16_t)strtoul(port, NULL, 10));
    assert(peer >= 0);

    receive_event(host_events[0], NETWORK_EVENT_CONNECTED);
    static const char malformed[] = "BS2 HELLO\n";
    assert(send(peer, malformed, sizeof(malformed) - 1, 0) ==
           (ssize_t)(sizeof(malformed) - 1));
    NetworkEvent event = receive_event(host_events[0],
                                       NETWORK_EVENT_PROTOCOL_ERROR);
    assert(strstr(event.data, "invalid network line") != NULL);
    receive_event(host_events[0], NETWORK_EVENT_DISCONNECTED);

    close(peer);
    close(host_commands[1]);
    close(host_events[0]);
    assert_child_status(host_child, 1);
}

int main(void)
{
    test_parent_network_ipc();
    test_host_join_exchange_and_disconnect();
    test_reject_malformed_peer_line();
    puts("network child tests passed");
    return 0;
}
