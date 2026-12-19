#include "ui.h"

#include <assert.h>
#include <stdio.h>

static void test_cursor_movement_and_bounds(void)
{
    UiInputState input = {
        .row = 0,
        .col = 0,
        .orientation = ORIENTATION_HORIZONTAL
    };
    UiSnapshot snapshot = {.phase = UI_PHASE_SETUP, .can_act = true};
    UiAction action = {0};

    assert(ui_handle_key(&input, &snapshot, 'w', &action) == UI_KEY_IGNORED);
    assert(ui_handle_key(&input, &snapshot, 'a', &action) == UI_KEY_IGNORED);
    assert(ui_handle_key(&input, &snapshot, 's', &action) == UI_KEY_REDRAW);
    assert(input.row == 1 && input.col == 0);
    assert(ui_handle_key(&input, &snapshot, 'd', &action) == UI_KEY_REDRAW);
    assert(input.row == 1 && input.col == 1);

    input.row = BOARD_SIZE - 1;
    input.col = BOARD_SIZE - 1;
    assert(ui_handle_key(&input, &snapshot, 's', &action) == UI_KEY_IGNORED);
    assert(ui_handle_key(&input, &snapshot, 'd', &action) == UI_KEY_IGNORED);
    assert(input.row == BOARD_SIZE - 1 && input.col == BOARD_SIZE - 1);
}

static void test_setup_actions(void)
{
    UiInputState input = {
        .row = 4,
        .col = 3,
        .orientation = ORIENTATION_HORIZONTAL
    };
    UiSnapshot snapshot = {.phase = UI_PHASE_SETUP, .can_act = true};
    UiAction action = {0};

    assert(ui_handle_key(&input, &snapshot, 'r', &action) == UI_KEY_REDRAW);
    assert(input.orientation == ORIENTATION_VERTICAL);
    assert(ui_handle_key(&input, &snapshot, ' ', &action) == UI_KEY_ACTION);
    assert(action.type == UI_ACTION_PLACE);
    assert(action.row == 4 && action.col == 3);
    assert(action.orientation == ORIENTATION_VERTICAL);
}

static void test_combat_actions_and_turn_lock(void)
{
    UiInputState input = {
        .row = 2,
        .col = 7,
        .orientation = ORIENTATION_HORIZONTAL
    };
    UiSnapshot snapshot = {.phase = UI_PHASE_COMBAT, .can_act = false};
    UiAction action = {0};

    assert(ui_handle_key(&input, &snapshot, 'r', &action) == UI_KEY_IGNORED);
    assert(ui_handle_key(&input, &snapshot, ' ', &action) == UI_KEY_IGNORED);
    assert(ui_handle_key(&input, &snapshot, 'a', &action) == UI_KEY_REDRAW);
    assert(input.col == 6);

    snapshot.can_act = true;
    assert(ui_handle_key(&input, &snapshot, ' ', &action) == UI_KEY_ACTION);
    assert(action.type == UI_ACTION_FIRE);
    assert(action.row == 2 && action.col == 6);
}

static void test_quit_action(void)
{
    UiInputState input = {.row = 0, .col = 0};
    UiSnapshot snapshot = {.phase = UI_PHASE_FINISHED, .can_act = false};
    UiAction action = {0};

    assert(ui_handle_key(&input, &snapshot, 'd', &action) == UI_KEY_IGNORED);
    assert(input.row == 0 && input.col == 0);
    assert(ui_handle_key(&input, &snapshot, 'q', &action) == UI_KEY_ACTION);
    assert(action.type == UI_ACTION_QUIT);
}

int main(void)
{
    test_cursor_movement_and_bounds();
    test_setup_actions();
    test_combat_actions_and_turn_lock();
    test_quit_action();
    puts("UI input tests passed");
    return 0;
}
