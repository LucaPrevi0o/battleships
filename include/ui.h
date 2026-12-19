#ifndef BATTLESHIPS_UI_H
#define BATTLESHIPS_UI_H

#include "game.h"

#include <stdbool.h>

#define UI_STATUS_SIZE 128

typedef enum {
    UI_PHASE_SETUP,
    UI_PHASE_COMBAT,
    UI_PHASE_FINISHED
} UiPhase;

typedef struct {
    UiPhase phase;
    bool can_act;
    char player_cells[BOARD_SIZE * BOARD_SIZE];
    char enemy_cells[BOARD_SIZE * BOARD_SIZE];
    char status[UI_STATUS_SIZE];
} UiSnapshot;

typedef enum {
    UI_ACTION_PLACE,
    UI_ACTION_FIRE,
    UI_ACTION_QUIT
} UiActionType;

typedef struct {
    UiActionType type;
    int row;
    int col;
    Orientation orientation;
} UiAction;

typedef struct {
    int row;
    int col;
    Orientation orientation;
} UiInputState;

typedef enum {
    UI_KEY_IGNORED,
    UI_KEY_REDRAW,
    UI_KEY_ACTION
} UiKeyResult;

UiKeyResult ui_handle_key(UiInputState *state, const UiSnapshot *snapshot,
                          char key, UiAction *action);
int ui_child_run(int snapshot_fd, int action_fd, const char *table_script);

#endif
