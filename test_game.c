#include "game.h"

#include <assert.h>
#include <stdio.h>

static void place_test_fleet(Board *board)
{
    static const int rows[FLEET_SIZE] = {0, 2, 4, 6, 8, 8, 8};
    static const int cols[FLEET_SIZE] = {0, 0, 0, 0, 0, 3, 6};
    static const Orientation orientations[FLEET_SIZE] = {
        ORIENTATION_HORIZONTAL,
        ORIENTATION_HORIZONTAL,
        ORIENTATION_HORIZONTAL,
        ORIENTATION_HORIZONTAL,
        ORIENTATION_HORIZONTAL,
        ORIENTATION_HORIZONTAL,
        ORIENTATION_HORIZONTAL
    };

    for (unsigned int i = 0; i < FLEET_SIZE; i++) {
        assert(board_place_ship(board, i, rows[i], cols[i],
                                orientations[i]) == PLACE_OK);
    }
}

static void test_initial_state_and_placement(void)
{
    Board board;
    board_init(&board);

    assert(!board_all_ships_placed(&board));
    assert(!board_all_ships_sunk(&board));
    assert(board_view_cell(&board, VIEW_PLAYER, 0, 0) == ' ');
    assert(board_view_cell(&board, VIEW_OPPONENT, 0, 0) == ' ');
    assert(board_view_cell(&board, VIEW_PLAYER, -1, 0) == '\0');
    assert(board_fire(&board, 0, 0) == SHOT_NOT_READY);
    assert(board_fire(&board, -1, 0) == SHOT_OUT_OF_BOUNDS);
    assert(board_place_ship(&board, 0, 0, 0, ORIENTATION_HORIZONTAL) == PLACE_OK);
    assert(board_view_cell(&board, VIEW_PLAYER, 0, 0) == 'S');
    assert(board_view_cell(&board, VIEW_OPPONENT, 0, 0) == ' ');
    assert(board_place_ship(&board, 0, 2, 0, ORIENTATION_HORIZONTAL) ==
           PLACE_ALREADY_PLACED);
    assert(board_place_ship(&board, FLEET_SIZE, 0, 0, ORIENTATION_HORIZONTAL) ==
           PLACE_INVALID_ARGUMENT);
}

static void test_placement_validation(void)
{
    Board board;
    board_init(&board);
    assert(board_place_ship(&board, 0, 0, 0, ORIENTATION_HORIZONTAL) == PLACE_OK);
    assert(board_place_ship(&board, 1, 0, 4, ORIENTATION_HORIZONTAL) == PLACE_OVERLAP);
    assert(board_place_ship(&board, 1, 1, 5, ORIENTATION_VERTICAL) == PLACE_TOUCHING);
    assert(board_place_ship(&board, 1, 8, 0, ORIENTATION_VERTICAL) ==
           PLACE_OUT_OF_BOUNDS);
    assert(!board.ships[1].placed);

    board_init(&board);
    place_test_fleet(&board);
    assert(board_all_ships_placed(&board));
}

static void test_shots_and_views(void)
{
    Board board;
    board_init(&board);
    place_test_fleet(&board);

    assert(board_fire(&board, 9, 9) == SHOT_MISS);
    assert(board_view_cell(&board, VIEW_PLAYER, 9, 9) == 'o');
    assert(board_view_cell(&board, VIEW_OPPONENT, 9, 9) == 'o');

    assert(board_fire(&board, 0, 0) == SHOT_HIT);
    assert(board_fire(&board, 0, 0) == SHOT_ALREADY_TAKEN);
    assert(board_view_cell(&board, VIEW_PLAYER, 0, 0) == 'X');
    assert(board_view_cell(&board, VIEW_OPPONENT, 0, 1) == ' ');

    for (int col = 1; col < FLEET_LENGTHS[0] - 1; col++) {
        assert(board_fire(&board, 0, col) == SHOT_HIT);
    }
    assert(board_fire(&board, 0, FLEET_LENGTHS[0] - 1) == SHOT_SUNK);
    for (int col = 0; col < FLEET_LENGTHS[0]; col++) {
        assert(board_view_cell(&board, VIEW_PLAYER, 0, col) == '#');
        assert(board_view_cell(&board, VIEW_OPPONENT, 0, col) == '#');
    }
    assert(!board_all_ships_sunk(&board));
}

static void test_game_completion(void)
{
    Board board;
    board_init(&board);
    place_test_fleet(&board);

    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            if (board.cells[row][col].ship_index >= 0) {
                ShotResult result = board_fire(&board, row, col);
                assert(result == SHOT_HIT || result == SHOT_SUNK);
            }
        }
    }
    assert(board_all_ships_sunk(&board));
}

int main(void)
{
    test_initial_state_and_placement();
    test_placement_validation();
    test_shots_and_views();
    test_game_completion();
    puts("game model tests passed");
    return 0;
}
