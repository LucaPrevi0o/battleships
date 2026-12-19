#ifndef BATTLESHIPS_SESSION_H
#define BATTLESHIPS_SESSION_H

#include "game_protocol.h"
#include "ui.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    Board boards[2];
    char enemy_cells[BOARD_SIZE * BOARD_SIZE];
    size_t next_ship[2];
    bool ready[2];
    GameSide local_side;
    GameSide turn;
    UiPhase phase;
    bool can_act;
    bool pending_shot;
    int pending_row;
    int pending_col;
    char status[UI_STATUS_SIZE];
} GameSession;

void game_session_init(GameSession *session, GameSide local_side);
void game_session_snapshot(const GameSession *session, UiSnapshot *snapshot);
int game_session_local_action(GameSession *session, const UiAction *action,
                              GameMessage outgoing[2], size_t *outgoing_count);
int game_session_remote_message(GameSession *session,
                                const GameMessage *message,
                                GameMessage outgoing[2],
                                size_t *outgoing_count);
void game_session_disconnected(GameSession *session);

#endif
