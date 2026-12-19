#define _POSIX_C_SOURCE 200809L

#include "ui.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

static struct termios saved_terminal;
static volatile sig_atomic_t terminal_saved;
static volatile sig_atomic_t termination_signal;

static void restore_terminal(void)
{
    if (terminal_saved) {
        if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_terminal) < 0) {
            perror("restore terminal settings");
        }
        terminal_saved = 0;
    }
}

static void handle_termination(int signal_number)
{
    termination_signal = signal_number;
}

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
            if (errno == EINTR && !termination_signal) {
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
            if (errno == EINTR && !termination_signal) {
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

static int write_grid(int fd, const char *cells)
{
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            char cell = cells[row * BOARD_SIZE + col];
            if (cell != ' ' && cell != 'S' && cell != 'X' &&
                cell != 'o' && cell != '#') {
                errno = EINVAL;
                return -1;
            }
            if (cell != ' ' && write_full(fd, &cell, 1) < 0) {
                return -1;
            }
            if (col + 1 < BOARD_SIZE && write_full(fd, "\t", 1) < 0) {
                return -1;
            }
        }
        if (write_full(fd, "\n", 1) < 0) {
            return -1;
        }
    }
    return 0;
}

static int render_snapshot(const UiSnapshot *snapshot,
                           const UiInputState *input,
                           const char *table_script)
{
    char player_path[] = "/tmp/battleships-player-XXXXXX";
    char enemy_path[] = "/tmp/battleships-enemy-XXXXXX";
    char cursor[32];
    const char *side = snapshot->phase == UI_PHASE_SETUP ? "player" : "enemy";
    int player_fd = mkstemp(player_path);
    if (player_fd < 0) {
        perror("mkstemp player board");
        return -1;
    }

    int enemy_fd = mkstemp(enemy_path);
    if (enemy_fd < 0) {
        perror("mkstemp enemy board");
        close(player_fd);
        unlink(player_path);
        return -1;
    }

    int result = -1;
    if (write_grid(player_fd, snapshot->player_cells) < 0 ||
        write_grid(enemy_fd, snapshot->enemy_cells) < 0) {
        perror("write board snapshot");
        goto cleanup;
    }
    if (close(player_fd) < 0) {
        player_fd = -1;
        perror("close player board");
        goto cleanup;
    }
    player_fd = -1;
    if (close(enemy_fd) < 0) {
        enemy_fd = -1;
        perror("close enemy board");
        goto cleanup;
    }
    enemy_fd = -1;

    int written = snprintf(cursor, sizeof(cursor), "%s:%c%d", side,
                           'A' + input->col, input->row + 1);
    if (written < 0 || (size_t)written >= sizeof(cursor)) {
        fprintf(stderr, "cursor coordinate is too long\n");
        goto cleanup;
    }

    static const char clear_screen[] = "\033[H\033[2J";
    if (write_full(STDOUT_FILENO, clear_screen, sizeof(clear_screen) - 1) < 0) {
        perror("clear terminal");
        goto cleanup;
    }

    char status[UI_STATUS_SIZE + 1];
    memcpy(status, snapshot->status, UI_STATUS_SIZE);
    status[UI_STATUS_SIZE] = '\0';
    if (dprintf(STDOUT_FILENO, "%s\n", status) < 0) {
        perror("write status");
        goto cleanup;
    }
    const char *controls = snapshot->phase == UI_PHASE_SETUP
                               ? "WASD move | R rotate | Space place | Q quit"
                           : snapshot->phase == UI_PHASE_COMBAT
                               ? "WASD move | Space fire | Q quit"
                               : "Q quit";
    if (dprintf(STDOUT_FILENO, "%s\n", controls) < 0) {
        perror("write controls");
        goto cleanup;
    }

    pid_t printer = fork();
    if (printer < 0) {
        perror("fork table printer");
        goto cleanup;
    }
    if (printer == 0) {
        execl(table_script, table_script, "--rows", "10", "--cols", "10",
              "--player", player_path, "--enemy", enemy_path,
              "--row-labels", "--col-labels", "--cursor", cursor,
              (char *)NULL);
        perror("exec table.sh");
        _exit(127);
    }

    int status_code;
    while (waitpid(printer, &status_code, 0) < 0) {
        if (errno != EINTR) {
            perror("wait for table printer");
            goto cleanup;
        }
        if (termination_signal) {
            goto cleanup;
        }
    }
    if (!WIFEXITED(status_code) || WEXITSTATUS(status_code) != 0) {
        fprintf(stderr, "table printer failed\n");
        goto cleanup;
    }
    result = 0;

cleanup:
    if (player_fd >= 0) {
        close(player_fd);
    }
    if (enemy_fd >= 0) {
        close(enemy_fd);
    }
    unlink(player_path);
    unlink(enemy_path);
    return result;
}

UiKeyResult ui_handle_key(UiInputState *state, const UiSnapshot *snapshot,
                          char key, UiAction *action)
{
    if (state == NULL || snapshot == NULL || action == NULL) {
        return UI_KEY_IGNORED;
    }

    if (key == 'q' || key == 'Q') {
        *action = (UiAction){.type = UI_ACTION_QUIT};
        return UI_KEY_ACTION;
    }
    if (snapshot->phase == UI_PHASE_FINISHED) {
        return UI_KEY_IGNORED;
    }

    int next_row = state->row;
    int next_col = state->col;
    switch (key) {
        case 'w':
        case 'W':
            next_row--;
            break;
        case 's':
        case 'S':
            next_row++;
            break;
        case 'a':
        case 'A':
            next_col--;
            break;
        case 'd':
        case 'D':
            next_col++;
            break;
        case 'r':
        case 'R':
            if (snapshot->phase == UI_PHASE_SETUP && snapshot->can_act) {
                state->orientation =
                    state->orientation == ORIENTATION_HORIZONTAL
                        ? ORIENTATION_VERTICAL
                        : ORIENTATION_HORIZONTAL;
                return UI_KEY_REDRAW;
            }
            return UI_KEY_IGNORED;
        case ' ':
            if (!snapshot->can_act ||
                (snapshot->phase != UI_PHASE_SETUP &&
                 snapshot->phase != UI_PHASE_COMBAT)) {
                return UI_KEY_IGNORED;
            }
            *action = (UiAction){
                .type = snapshot->phase == UI_PHASE_SETUP
                            ? UI_ACTION_PLACE
                            : UI_ACTION_FIRE,
                .row = state->row,
                .col = state->col,
                .orientation = state->orientation
            };
            return UI_KEY_ACTION;
        default:
            return UI_KEY_IGNORED;
    }

    if (next_row < 0) {
        next_row = 0;
    } else if (next_row >= BOARD_SIZE) {
        next_row = BOARD_SIZE - 1;
    }
    if (next_col < 0) {
        next_col = 0;
    } else if (next_col >= BOARD_SIZE) {
        next_col = BOARD_SIZE - 1;
    }

    if (next_row == state->row && next_col == state->col) {
        return UI_KEY_IGNORED;
    }
    state->row = next_row;
    state->col = next_col;
    return UI_KEY_REDRAW;
}

int ui_child_run(int snapshot_fd, int action_fd, const char *table_script)
{
    if (table_script == NULL) {
        fprintf(stderr, "table script path is required\n");
        return -1;
    }
    termination_signal = 0;
    int snapshot_fd_flags = fcntl(snapshot_fd, F_GETFD);
    int action_fd_flags = fcntl(action_fd, F_GETFD);
    if (snapshot_fd_flags < 0 || action_fd_flags < 0 ||
        fcntl(snapshot_fd, F_SETFD, snapshot_fd_flags | FD_CLOEXEC) < 0 ||
        fcntl(action_fd, F_SETFD, action_fd_flags | FD_CLOEXEC) < 0) {
        perror("set UI pipe close-on-exec");
        return -1;
    }

    if (tcgetattr(STDIN_FILENO, &saved_terminal) < 0) {
        perror("read terminal settings");
        return -1;
    }

    struct termios raw_terminal = saved_terminal;
    raw_terminal.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    raw_terminal.c_iflag &= (tcflag_t)~(IXON | ICRNL);
    raw_terminal.c_cc[VMIN] = 1;
    raw_terminal.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw_terminal) < 0) {
        perror("enable terminal input mode");
        return -1;
    }
    terminal_saved = 1;

    struct sigaction action = {0};
    action.sa_handler = handle_termination;
    sigemptyset(&action.sa_mask);
    struct sigaction ignore_pipe = {0};
    ignore_pipe.sa_handler = SIG_IGN;
    sigemptyset(&ignore_pipe.sa_mask);
    if (sigaction(SIGPIPE, &ignore_pipe, NULL) < 0 ||
        sigaction(SIGINT, &action, NULL) < 0 ||
        sigaction(SIGTERM, &action, NULL) < 0 ||
        sigaction(SIGHUP, &action, NULL) < 0 ||
        sigaction(SIGQUIT, &action, NULL) < 0) {
        perror("install UI signal handler");
        restore_terminal();
        return -1;
    }

    UiSnapshot snapshot;
    int read_status = read_full(snapshot_fd, &snapshot, sizeof(snapshot));
    if (read_status != 1) {
        if (read_status < 0) {
            perror("read initial UI snapshot");
        }
        restore_terminal();
        return read_status == 0 ? 0 : -1;
    }

    UiInputState input = {
        .row = 0,
        .col = 0,
        .orientation = ORIENTATION_HORIZONTAL
    };
    if (render_snapshot(&snapshot, &input, table_script) < 0) {
        restore_terminal();
        return -1;
    }

    struct pollfd descriptors[2] = {
        {.fd = STDIN_FILENO, .events = POLLIN},
        {.fd = snapshot_fd, .events = POLLIN}
    };

    for (;;) {
        int ready = poll(descriptors, 2, -1);
        if (ready < 0) {
            if (errno == EINTR) {
                if (termination_signal) {
                    restore_terminal();
                    return 128 + termination_signal;
                }
                continue;
            }
            perror("poll UI input");
            restore_terminal();
            return -1;
        }
        if (termination_signal) {
            restore_terminal();
            return 128 + termination_signal;
        }

        if (descriptors[1].revents & (POLLIN | POLLHUP)) {
            UiSnapshot update;
            read_status = read_full(snapshot_fd, &update, sizeof(update));
            if (read_status <= 0) {
                restore_terminal();
                return read_status == 0 ? 0 : -1;
            }
            if (update.phase != snapshot.phase) {
                input.row = 0;
                input.col = 0;
                input.orientation = ORIENTATION_HORIZONTAL;
            }
            snapshot = update;
            if (render_snapshot(&snapshot, &input, table_script) < 0) {
                restore_terminal();
                return -1;
            }
        }

        if (descriptors[0].revents & (POLLIN | POLLHUP)) {
            char key;
            ssize_t count = read(STDIN_FILENO, &key, 1);
            if (count == 0) {
                restore_terminal();
                return 0;
            }
            if (count < 0) {
                if (errno == EINTR) {
                    if (termination_signal) {
                        restore_terminal();
                        return 128 + termination_signal;
                    }
                    continue;
                }
                perror("read keyboard input");
                restore_terminal();
                return -1;
            }

            UiAction game_action = {0};
            UiKeyResult key_result =
                ui_handle_key(&input, &snapshot, key, &game_action);
            if (key_result == UI_KEY_ACTION) {
                if (write_full(action_fd, &game_action,
                               sizeof(game_action)) < 0) {
                    perror("send UI action");
                    restore_terminal();
                    return -1;
                }
                if (game_action.type == UI_ACTION_QUIT) {
                    restore_terminal();
                    return 0;
                }
                snapshot.can_act = false;
                snprintf(snapshot.status, sizeof(snapshot.status),
                         "Waiting for game update...");
                if (render_snapshot(&snapshot, &input, table_script) < 0) {
                    restore_terminal();
                    return -1;
                }
            } else if (key_result == UI_KEY_REDRAW &&
                       render_snapshot(&snapshot, &input, table_script) < 0) {
                restore_terminal();
                return -1;
            }
        }

        if ((descriptors[0].revents | descriptors[1].revents) &
            (POLLERR | POLLNVAL)) {
            fprintf(stderr, "UI pipe or terminal failed\n");
            restore_terminal();
            return -1;
        }
    }
}
