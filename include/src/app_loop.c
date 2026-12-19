#include "app_internal.h"

#include "game_protocol.h"
#include "network.h"
#include "ui.h"

#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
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

static void set_finished(GameSession *session, const char *status)
{
    session->phase = UI_PHASE_FINISHED;
    session->can_act = false;
    snprintf(session->status, sizeof(session->status), "%s", status);
}

static int publish_snapshot(int fd, const GameSession *session)
{
    UiSnapshot snapshot;
    game_session_snapshot(session, &snapshot);
    const char *bytes = (const char *)&snapshot;
    size_t offset = 0;
    while (offset < sizeof(snapshot)) {
        ssize_t count = write(fd, bytes + offset, sizeof(snapshot) - offset);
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

static int send_game_messages(int fd, const GameMessage messages[2],
                              size_t count)
{
    for (size_t i = 0; i < count; i++) {
        char line[NETWORK_MAX_LINE + 1];
        if (game_message_encode(&messages[i], line, sizeof(line)) < 0) {
            return -1;
        }
        if (network_send_command(fd, NETWORK_COMMAND_SEND, line) < 0) {
            return -1;
        }
    }
    return 0;
}

static void send_network_shutdown(int command_fd, bool *shutdown_sent)
{
    if (command_fd >= 0 && !*shutdown_sent) {
        if (network_send_command(command_fd, NETWORK_COMMAND_SHUTDOWN, NULL) < 0 &&
            errno != EPIPE) {
            perror("send network shutdown");
        }
        *shutdown_sent = true;
    }
}

static int handle_network_event(GameSession *session, const NetworkEvent *event,
                                int command_fd, bool *network_connected,
                                bool *network_finished, bool *fatal_error)
{
    if (event->type == NETWORK_EVENT_CONNECTED) {
        *network_connected = true;
        GameSide side = session->local_side;
        if (session->phase == UI_PHASE_SETUP &&
            session->next_ship[side] == 0) {
            snprintf(session->status, sizeof(session->status),
                     "Connected. Place your fleet.");
        }
        return 0;
    }
    if (event->type == NETWORK_EVENT_MESSAGE) {
        GameMessage incoming;
        if (game_message_decode(event->data, event->length, &incoming) < 0) {
            set_finished(session, "The other player sent an invalid message.");
            *fatal_error = true;
            return -1;
        }
        GameMessage outgoing[2];
        size_t outgoing_count = 0;
        if (game_session_remote_message(session, &incoming, outgoing,
                                        &outgoing_count) < 0) {
            set_finished(session, "The other player sent an invalid game action.");
            *fatal_error = true;
            return -1;
        }
        if (send_game_messages(command_fd, outgoing, outgoing_count) < 0) {
            perror("send game response");
            game_session_disconnected(session);
            *fatal_error = true;
            return -1;
        }
        return 0;
    }
    if (event->type == NETWORK_EVENT_DISCONNECTED) {
        *network_finished = true;
        if (session->phase != UI_PHASE_FINISHED) {
            game_session_disconnected(session);
        }
        return 0;
    }
    if (event->type == NETWORK_EVENT_STOPPED) {
        *network_finished = true;
        return 0;
    }
    if (event->type == NETWORK_EVENT_PROTOCOL_ERROR ||
        event->type == NETWORK_EVENT_ERROR) {
        char status[UI_STATUS_SIZE];
        snprintf(status, sizeof(status), "Network error: %.*s",
                 (int)(sizeof(status) - sizeof("Network error: ")),
                 event->data);
        set_finished(session, status);
        *fatal_error = true;
        *network_finished = true;
        return -1;
    }
    set_finished(session, "Unexpected network event.");
    *fatal_error = true;
    return -1;
}

int app_parent_run(GameSession *session, int snapshot_fd, int action_fd,
                  int command_fd, int event_fd)
{
    bool ui_finished = false;
    bool network_finished = false;
    bool network_connected = false;
    bool shutdown_sent = false;
    bool fatal_error = false;

    if (publish_snapshot(snapshot_fd, session) < 0) {
        perror("send initial UI snapshot");
        return -1;
    }

    while (!ui_finished) {
        struct pollfd descriptors[2] = {
            {.fd = action_fd, .events = POLLIN},
            {.fd = network_finished ? -1 : event_fd, .events = POLLIN}
        };
        int ready = poll(descriptors, 2, -1);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll game events");
            fatal_error = true;
            break;
        }

        bool changed = false;
        if (descriptors[0].revents & (POLLIN | POLLHUP)) {
            UiAction action;
            int result = read_full(action_fd, &action, sizeof(action));
            if (result == 0) {
                ui_finished = true;
            } else if (result < 0) {
                perror("read UI action");
                fatal_error = true;
                ui_finished = true;
            } else {
                GameMessage outgoing[2];
                size_t outgoing_count = 0;
                if (game_session_local_action(session, &action, outgoing,
                                              &outgoing_count) < 0) {
                    if (errno == EPROTO) {
                        snprintf(session->status, sizeof(session->status),
                                 "Action is not valid in the current game phase.");
                    } else {
                        perror("process UI action");
                        fatal_error = true;
                    }
                }
                if (outgoing_count > 0 &&
                    send_game_messages(command_fd, outgoing, outgoing_count) < 0) {
                    perror("send game action");
                    game_session_disconnected(session);
                    fatal_error = true;
                }
                changed = true;
            }
        }

        if (!network_finished &&
            (descriptors[1].revents & (POLLIN | POLLHUP))) {
            NetworkEvent event;
            int result = network_receive_event(event_fd, &event);
            if (result == 0) {
                network_finished = true;
                if (session->phase != UI_PHASE_FINISHED) {
                    game_session_disconnected(session);
                }
                changed = true;
            } else if (result < 0) {
                perror("read network event");
                set_finished(session, "The network child failed.");
                fatal_error = true;
                network_finished = true;
                changed = true;
            } else {
                handle_network_event(session, &event, command_fd,
                                     &network_connected, &network_finished,
                                     &fatal_error);
                changed = true;
            }
        }

        if (session->phase == UI_PHASE_FINISHED) {
            send_network_shutdown(command_fd, &shutdown_sent);
        }
        if (changed && publish_snapshot(snapshot_fd, session) < 0) {
            if (errno == EPIPE) {
                ui_finished = true;
            } else {
                perror("send UI snapshot");
                fatal_error = true;
                ui_finished = true;
            }
        }
        if (network_finished && !network_connected &&
            session->phase != UI_PHASE_FINISHED) {
            game_session_disconnected(session);
            if (publish_snapshot(snapshot_fd, session) < 0) {
                ui_finished = true;
            }
        }
    }

    send_network_shutdown(command_fd, &shutdown_sent);
    return fatal_error ? -1 : 0;
}
