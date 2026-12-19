#ifndef BATTLESHIPS_SESSION_INTERNAL_H
#define BATTLESHIPS_SESSION_INTERNAL_H

#include "session.h"

void session_set_status(GameSession *session, const char *status);
void session_update_can_act(GameSession *session);
void session_finish(GameSession *session, const char *status);
void session_add_message(GameMessage outgoing[2], size_t *count,
                         GameMessage message);
void session_maybe_start(GameSession *session, GameMessage outgoing[2],
                         size_t *outgoing_count);
void session_record_enemy_result(GameSession *session, int row, int col,
                                 ShotResult result);

#endif
