#define _POSIX_C_SOURCE 200809L

#include "app.h"
#include "app_internal.h"
#include "session.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static void close_fd(int *fd)
{
    if (*fd >= 0) {
        close(*fd);
        *fd = -1;
    }
}

static void close_pipe(int pipe_fds[2])
{
    close_fd(&pipe_fds[0]);
    close_fd(&pipe_fds[1]);
}

static void child_ui(int snapshot_pipe[2], int action_pipe[2],
                     int command_pipe[2], int event_pipe[2])
{
    close_fd(&snapshot_pipe[1]);
    close_fd(&action_pipe[0]);
    close_pipe(command_pipe);
    close_pipe(event_pipe);
    int result = ui_child_run(snapshot_pipe[0], action_pipe[1], "./table.sh");
    _exit(result == 0 ? 0 : 1);
}

static int wait_child(pid_t pid, int *status)
{
    pid_t result;
    do {
        result = waitpid(pid, status, 0);
    } while (result < 0 && errno == EINTR);
    return result == pid ? 0 : -1;
}

static void child_network(NetworkRole role, const char *host, const char *port,
                          int snapshot_pipe[2], int action_pipe[2],
                          int command_pipe[2], int event_pipe[2])
{
    close_pipe(snapshot_pipe);
    close_pipe(action_pipe);
    close_fd(&command_pipe[1]);
    close_fd(&event_pipe[0]);
    int result = network_child_run(role, host, port, command_pipe[0],
                                   event_pipe[1]);
    _exit(result == 0 ? 0 : 1);
}

int battleships_run(NetworkRole role, const char *host, const char *port)
{
    if ((role != NETWORK_ROLE_HOST && role != NETWORK_ROLE_JOIN) ||
        port == NULL || (role == NETWORK_ROLE_JOIN && host == NULL)) {
        fprintf(stderr, "invalid game configuration\n");
        return 2;
    }

    struct sigaction ignore_pipe = {0};
    ignore_pipe.sa_handler = SIG_IGN;
    sigemptyset(&ignore_pipe.sa_mask);
    if (sigaction(SIGPIPE, &ignore_pipe, NULL) < 0) {
        perror("ignore SIGPIPE");
        return 1;
    }

    int snapshot_pipe[2] = {-1, -1};
    int action_pipe[2] = {-1, -1};
    int command_pipe[2] = {-1, -1};
    int event_pipe[2] = {-1, -1};
    if (pipe(snapshot_pipe) < 0 || pipe(action_pipe) < 0 ||
        pipe(command_pipe) < 0 || pipe(event_pipe) < 0) {
        perror("create child pipes");
        close_pipe(snapshot_pipe);
        close_pipe(action_pipe);
        close_pipe(command_pipe);
        close_pipe(event_pipe);
        return 1;
    }

    GameSession session;
    game_session_init(&session, role == NETWORK_ROLE_HOST
                                    ? GAME_SIDE_HOST : GAME_SIDE_JOIN);
    pid_t ui_pid = fork();
    if (ui_pid < 0) {
        perror("start UI child");
        goto failed_before_children;
    }
    if (ui_pid == 0) {
        child_ui(snapshot_pipe, action_pipe, command_pipe, event_pipe);
    }
    close_fd(&snapshot_pipe[0]);
    close_fd(&action_pipe[1]);

    pid_t network_pid = fork();
    if (network_pid < 0) {
        perror("start network child");
        close_fd(&snapshot_pipe[1]);
        close_fd(&action_pipe[0]);
        waitpid(ui_pid, NULL, 0);
        close_pipe(command_pipe);
        close_pipe(event_pipe);
        return 1;
    }
    if (network_pid == 0) {
        child_network(role, host, port, snapshot_pipe, action_pipe,
                      command_pipe, event_pipe);
    }
    close_fd(&command_pipe[0]);
    close_fd(&event_pipe[1]);

    int result = app_parent_run(&session, snapshot_pipe[1], action_pipe[0],
                                command_pipe[1], event_pipe[0]);
    close_fd(&snapshot_pipe[1]);
    close_fd(&action_pipe[0]);
    close_fd(&command_pipe[1]);
    close_fd(&event_pipe[0]);

    int ui_status;
    int network_status;
    if (wait_child(ui_pid, &ui_status) < 0) {
        perror("wait for UI child");
        return 1;
    }
    if (wait_child(network_pid, &network_status) < 0) {
        perror("wait for network child");
        return 1;
    }
    if (!WIFEXITED(ui_status) || WEXITSTATUS(ui_status) != 0 ||
        !WIFEXITED(network_status) || WEXITSTATUS(network_status) != 0) {
        return 1;
    }
    return result == 0 ? 0 : 1;

failed_before_children:
    close_pipe(snapshot_pipe);
    close_pipe(action_pipe);
    close_pipe(command_pipe);
    close_pipe(event_pipe);
    return 1;
}
