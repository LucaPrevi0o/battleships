#include "session.h"
#include "session_internal.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

void session_set_status(GameSession *session, const char *status)
{
    snprintf(session->status, sizeof(session->status), "%s", status);
}

void session_update_can_act(GameSession *session)
{
    session->can_act = session->phase == UI_PHASE_COMBAT &&
                       session->turn == session->local_side;
}

void session_finish(GameSession *session, const char *status)
{
    session->phase = UI_PHASE_FINISHED;
    session->can_act = false;
    session_set_status(session, status);
}

void session_add_message(GameMessage outgoing[2], size_t *count,
                         GameMessage message)
{
    outgoing[(*count)++] = message;
}

void session_maybe_start(GameSession *session, GameMessage outgoing[2],
                         size_t *outgoing_count)
{
    if (session->local_side == GAME_SIDE_HOST &&
        session->phase == UI_PHASE_SETUP &&
        session->ready[GAME_SIDE_HOST] && session->ready[GAME_SIDE_JOIN]) {
        session->phase = UI_PHASE_COMBAT;
        session->turn = GAME_SIDE_HOST;
        session->can_act = true;
        session_set_status(session, "Both fleets ready. Host fires first.");
        session_add_message(outgoing, outgoing_count,
                            (GameMessage){.type = GAME_MESSAGE_START});
    }
}

void game_session_init(GameSession *session, GameSide local_side)
{
    if (session == NULL) {
        return;
    }
    memset(session, 0, sizeof(*session));
    session->local_side = local_side;
    session->turn = GAME_SIDE_HOST;
    session->phase = UI_PHASE_SETUP;
    for (size_t side = 0; side < 2; side++) {
        board_init(&session->boards[side]);
    }
    memset(session->enemy_cells, ' ', sizeof(session->enemy_cells));
    session_set_status(session, local_side == GAME_SIDE_HOST
                                   ? "Place your fleet."
                                   : "Place your fleet while waiting for the host.");
    session->can_act = true;
}

void game_session_snapshot(const GameSession *session, UiSnapshot *snapshot)
{
    if (session == NULL || snapshot == NULL) {
        return;
    }
    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->phase = session->phase;
    snapshot->can_act = session->can_act;
    memcpy(snapshot->enemy_cells, session->enemy_cells,
           sizeof(snapshot->enemy_cells));
    memcpy(snapshot->status, session->status, sizeof(snapshot->status));
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            snapshot->player_cells[row * BOARD_SIZE + col] =
                board_view_cell(&session->boards[session->local_side],
                                VIEW_PLAYER, row, col);
        }
    }
}

static int local_place(GameSession *session, const UiAction *action,
                       GameMessage outgoing[2], size_t *outgoing_count)
{
    GameSide side = session->local_side;
    size_t ship_index = session->next_ship[side];
    if (ship_index >= FLEET_SIZE) {
        errno = EPROTO;
        return -1;
    }
    PlacementResult result =
        board_place_ship(&session->boards[side], (unsigned int)ship_index,
                         action->row, action->col, action->orientation);
    if (result != PLACE_OK) {
        session_set_status(session, "Invalid placement. Move or rotate the ship.");
        return 0;
    }
    session->next_ship[side]++;
    if (side == GAME_SIDE_JOIN) {
        session_add_message(outgoing, outgoing_count,
                            (GameMessage){.type = GAME_MESSAGE_PLACE,
                                          .ship_index = (unsigned int)ship_index,
                                          .row = action->row,
                                          .col = action->col,
                                          .orientation = action->orientation});
    }

    if (session->next_ship[side] == FLEET_SIZE) {
        session->ready[side] = true;
        session->can_act = false;
        session_set_status(session, side == GAME_SIDE_HOST
                                        ? "Fleet ready. Waiting for the other player."
                                        : "Fleet ready. Waiting for the host.");
        if (side == GAME_SIDE_JOIN) {
            session_add_message(outgoing, outgoing_count,
                                (GameMessage){.type = GAME_MESSAGE_READY});
        }
    } else {
        session_set_status(session, "Ship placed. Place the next ship.");
    }
    session_maybe_start(session, outgoing, outgoing_count);
    return 0;
}

void session_record_enemy_result(GameSession *session, int row, int col,
                                 ShotResult result)
{
    char cell = result == SHOT_MISS ? 'o' : result == SHOT_SUNK ? '#' : 'X';
    session->enemy_cells[row * BOARD_SIZE + col] = cell;
}

static int local_fire(GameSession *session, const UiAction *action,
                      GameMessage outgoing[2], size_t *outgoing_count)
{
    if (session->phase != UI_PHASE_COMBAT ||
        session->turn != session->local_side) {
        errno = EPROTO;
        return -1;
    }
    if (action->row < 0 || action->row >= BOARD_SIZE ||
        action->col < 0 || action->col >= BOARD_SIZE) {
        errno = EINVAL;
        return -1;
    }
    if (session->local_side == GAME_SIDE_JOIN) {
        int index = action->row * BOARD_SIZE + action->col;
        if (session->enemy_cells[index] != ' ') {
            session_set_status(session, "That cell has already been fired upon.");
            return 0;
        }
        session_add_message(outgoing, outgoing_count,
                            (GameMessage){.type = GAME_MESSAGE_FIRE,
                                          .row = action->row, .col = action->col});
        session->pending_shot = true;
        session->pending_row = action->row;
        session->pending_col = action->col;
        session->turn = GAME_SIDE_HOST;
        session->can_act = false;
        session_set_status(session, "Shot sent. Waiting for the host.");
        return 0;
    }

    GameSide target = GAME_SIDE_JOIN;
    ShotResult result = board_fire(&session->boards[target], action->row,
                                   action->col);
    if (result != SHOT_HIT && result != SHOT_MISS && result != SHOT_SUNK) {
        session_set_status(session, "That cell has already been fired upon.");
        return 0;
    }
    session_record_enemy_result(session, action->row, action->col, result);
    session_add_message(outgoing, outgoing_count,
                        (GameMessage){.type = GAME_MESSAGE_SHOT,
                                      .row = action->row, .col = action->col,
                                      .result = result});
    if (board_all_ships_sunk(&session->boards[target])) {
        session_add_message(outgoing, outgoing_count,
                            (GameMessage){.type = GAME_MESSAGE_WIN,
                                          .winner = GAME_SIDE_HOST});
        session_finish(session, "You win! The opposing fleet has been sunk.");
        return 0;
    }

    session->turn = GAME_SIDE_JOIN;
    session_update_can_act(session);
    session_set_status(session, result == SHOT_MISS
                                    ? "Miss. Waiting for the other player."
                                    : "Hit. Waiting for the other player.");
    return 0;
}

int game_session_local_action(GameSession *session, const UiAction *action,
                              GameMessage outgoing[2], size_t *outgoing_count)
{
    if (session == NULL || action == NULL || outgoing == NULL ||
        outgoing_count == NULL) {
        errno = EINVAL;
        return -1;
    }
    *outgoing_count = 0;
    if (action->type == UI_ACTION_QUIT) {
        if (session->phase != UI_PHASE_FINISHED) {
            session_add_message(outgoing, outgoing_count,
                                (GameMessage){.type = GAME_MESSAGE_QUIT});
            session_finish(session, "You left the game.");
        }
        return 0;
    }
    if (!session->can_act) {
        errno = EPROTO;
        return -1;
    }
    if (action->type == UI_ACTION_PLACE &&
        session->phase == UI_PHASE_SETUP) {
        return local_place(session, action, outgoing, outgoing_count);
    }
    if (action->type == UI_ACTION_FIRE &&
        session->phase == UI_PHASE_COMBAT) {
        return local_fire(session, action, outgoing, outgoing_count);
    }
    errno = EPROTO;
    return -1;
}
