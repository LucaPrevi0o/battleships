#include "session_internal.h"

#include <errno.h>

static int remote_place(GameSession *session, const GameMessage *message)
{
    if (session->local_side != GAME_SIDE_HOST ||
        session->phase != UI_PHASE_SETUP || session->ready[GAME_SIDE_JOIN] ||
        message->ship_index != session->next_ship[GAME_SIDE_JOIN]) {
        errno = EPROTO;
        return -1;
    }
    PlacementResult result =
        board_place_ship(&session->boards[GAME_SIDE_JOIN], message->ship_index,
                         message->row, message->col, message->orientation);
    if (result != PLACE_OK) {
        errno = EPROTO;
        return -1;
    }
    session->next_ship[GAME_SIDE_JOIN]++;
    session_set_status(session, "The other player is placing their fleet.");
    return 0;
}

static int remote_fire(GameSession *session, const GameMessage *message,
                       GameMessage outgoing[2], size_t *outgoing_count)
{
    if (session->local_side != GAME_SIDE_HOST ||
        session->phase != UI_PHASE_COMBAT ||
        session->turn != GAME_SIDE_JOIN) {
        errno = EPROTO;
        return -1;
    }
    ShotResult result = board_fire(&session->boards[GAME_SIDE_HOST],
                                   message->row, message->col);
    if (result != SHOT_HIT && result != SHOT_MISS && result != SHOT_SUNK) {
        errno = EPROTO;
        return -1;
    }
    session_add_message(outgoing, outgoing_count,
                        (GameMessage){.type = GAME_MESSAGE_RESULT,
                                      .row = message->row, .col = message->col,
                                      .result = result});
    if (board_all_ships_sunk(&session->boards[GAME_SIDE_HOST])) {
        session_add_message(outgoing, outgoing_count,
                            (GameMessage){.type = GAME_MESSAGE_WIN,
                                          .winner = GAME_SIDE_JOIN});
        session_finish(session, "You lose. Your fleet has been sunk.");
        return 0;
    }
    session_record_enemy_result(session, message->row, message->col, result);
    session->turn = GAME_SIDE_HOST;
    session_update_can_act(session);
    session_set_status(session, "The other player fired. Your turn.");
    return 0;
}

static int remote_shot(GameSession *session, const GameMessage *message)
{
    if (session->local_side != GAME_SIDE_JOIN ||
        session->phase != UI_PHASE_COMBAT ||
        session->turn != GAME_SIDE_HOST) {
        errno = EPROTO;
        return -1;
    }
    ShotResult actual = board_fire(&session->boards[GAME_SIDE_JOIN],
                                   message->row, message->col);
    if (actual != message->result) {
        errno = EPROTO;
        return -1;
    }
    session->turn = GAME_SIDE_JOIN;
    session_update_can_act(session);
    session_set_status(session, "The host fired. Your turn.");
    return 0;
}

static int remote_result(GameSession *session, const GameMessage *message)
{
    if (session->local_side != GAME_SIDE_JOIN ||
        session->phase != UI_PHASE_COMBAT ||
        session->turn != GAME_SIDE_HOST || !session->pending_shot ||
        message->row < 0 || message->row >= BOARD_SIZE ||
        message->col < 0 || message->col >= BOARD_SIZE ||
        (message->result != SHOT_HIT && message->result != SHOT_MISS &&
         message->result != SHOT_SUNK) ||
        session->pending_row != message->row ||
        session->pending_col != message->col ||
        session->enemy_cells[message->row * BOARD_SIZE + message->col] != ' ') {
        errno = EPROTO;
        return -1;
    }
    session_record_enemy_result(session, message->row, message->col,
                                message->result);
    session->pending_shot = false;
    session_set_status(session, message->result == SHOT_MISS
                                    ? "Your shot missed. Waiting for the host."
                                    : "Your shot hit. Waiting for the host.");
    return 0;
}

int game_session_remote_message(GameSession *session,
                                const GameMessage *message,
                                GameMessage outgoing[2],
                                size_t *outgoing_count)
{
    if (session == NULL || message == NULL || outgoing == NULL ||
        outgoing_count == NULL) {
        errno = EINVAL;
        return -1;
    }
    *outgoing_count = 0;
    switch (message->type) {
        case GAME_MESSAGE_PLACE:
            return remote_place(session, message);
        case GAME_MESSAGE_READY:
            if (session->local_side != GAME_SIDE_HOST ||
                session->phase != UI_PHASE_SETUP ||
                session->ready[GAME_SIDE_JOIN] ||
                !board_all_ships_placed(&session->boards[GAME_SIDE_JOIN])) {
                errno = EPROTO;
                return -1;
            }
            session->ready[GAME_SIDE_JOIN] = true;
            session_maybe_start(session, outgoing, outgoing_count);
            return 0;
        case GAME_MESSAGE_FIRE:
            return remote_fire(session, message, outgoing, outgoing_count);
        case GAME_MESSAGE_START:
            if (session->local_side != GAME_SIDE_JOIN ||
                session->phase != UI_PHASE_SETUP ||
                !session->ready[GAME_SIDE_JOIN]) {
                errno = EPROTO;
                return -1;
            }
            session->phase = UI_PHASE_COMBAT;
            session->turn = GAME_SIDE_HOST;
            session->can_act = false;
            session_set_status(session, "Game started. Waiting for the host's shot.");
            return 0;
        case GAME_MESSAGE_SHOT:
            return remote_shot(session, message);
        case GAME_MESSAGE_RESULT:
            return remote_result(session, message);
        case GAME_MESSAGE_WIN:
            if (session->phase != UI_PHASE_COMBAT ||
                (message->winner != GAME_SIDE_HOST &&
                 message->winner != GAME_SIDE_JOIN)) {
                errno = EPROTO;
                return -1;
            }
            session_finish(session, message->winner == session->local_side
                                        ? "You win!"
                                        : "You lose.");
            return 0;
        case GAME_MESSAGE_QUIT:
            session_finish(session, "The other player left the game.");
            return 0;
    }
    errno = EPROTO;
    return -1;
}

void game_session_disconnected(GameSession *session)
{
    if (session != NULL) {
        session_finish(session, "The other player disconnected.");
    }
}
