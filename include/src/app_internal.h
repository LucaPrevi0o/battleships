#ifndef BATTLESHIPS_APP_INTERNAL_H
#define BATTLESHIPS_APP_INTERNAL_H

#include "session.h"

int app_parent_run(GameSession *session, int snapshot_fd, int action_fd,
                  int command_fd, int event_fd);

#endif
