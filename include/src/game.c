#include "game.h"
#include <stddef.h>

const uint8_t FLEET_LENGTHS[FLEET_SIZE] = {5, 4, 3, 3, 2, 2, 2};

static bool in_bounds(int row, int col) {
    return row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE;
}

void board_init(Board *board)
{

    if (board == NULL) return;

    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {

            board -> cells[row][col].ship_index = -1;
            board -> cells[row][col].hit = false;
        }
    }

    for (unsigned int i = 0; i < FLEET_SIZE; i++) board -> ships[i] = (Ship){
            .row = 0,
            .col = 0,
            .length = FLEET_LENGTHS[i],
            .hits = 0,
            .orientation = ORIENTATION_HORIZONTAL,
            .placed = false
        };
}

PlacementResult board_place_ship(Board *board, unsigned int ship_index,
                                 int row, int col, Orientation orientation) {

    if (board == NULL || ship_index >= FLEET_SIZE ||
        (orientation != ORIENTATION_HORIZONTAL &&
         orientation != ORIENTATION_VERTICAL)) return PLACE_INVALID_ARGUMENT;

    Ship *ship = &board -> ships[ship_index];
    if (ship -> placed) return PLACE_ALREADY_PLACED;

    int row_step = orientation == ORIENTATION_VERTICAL ? 1 : 0;
    int col_step = orientation == ORIENTATION_HORIZONTAL ? 1 : 0;

    for (int segment = 0; segment < ship -> length; segment++) {
        
        int segment_row = row + segment * row_step;
        int segment_col = col + segment * col_step;
        if (!in_bounds(segment_row, segment_col)) return PLACE_OUT_OF_BOUNDS;
        
        if (board -> cells[segment_row][segment_col].ship_index >= 0) return PLACE_OVERLAP;

        for (int neighbor_row = segment_row - 1;
             neighbor_row <= segment_row + 1; neighbor_row++) {

            for (int neighbor_col = segment_col - 1;
                 neighbor_col <= segment_col + 1; neighbor_col++) {

                if (in_bounds(neighbor_row, neighbor_col) &&
                    board -> cells[neighbor_row][neighbor_col].ship_index >= 0) return PLACE_TOUCHING;
            }
        }
    }

    ship -> row = row;
    ship -> col = col;
    ship -> orientation = orientation;
    ship -> placed = true;

    for (int segment = 0; segment < ship -> length; segment++) {

        int segment_row = row + segment * row_step;
        int segment_col = col + segment * col_step;
        board -> cells[segment_row][segment_col].ship_index = (int8_t)ship_index;
    }

    return PLACE_OK;
}

bool board_all_ships_placed(const Board *board) {

    if (board == NULL) return false;
    
    for (unsigned int i = 0; i < FLEET_SIZE; i++) {
        if (!board -> ships[i].placed) return false;
    }
    return true;
}

bool board_all_ships_sunk(const Board *board) {

    if (!board_all_ships_placed(board)) return false;

    for (unsigned int i = 0; i < FLEET_SIZE; i++) {
        if (board -> ships[i].hits < board -> ships[i].length) return false;
    }
    return true;
}

ShotResult board_fire(Board *board, int row, int col) {

    if (board == NULL) return SHOT_INVALID_ARGUMENT;
    if (!in_bounds(row, col)) return SHOT_OUT_OF_BOUNDS;
    if (!board_all_ships_placed(board)) return SHOT_NOT_READY;

    BoardCell *cell = &board -> cells[row][col];
    if (cell -> hit) return SHOT_ALREADY_TAKEN;
    cell -> hit = true;

    if (cell -> ship_index < 0) return SHOT_MISS;

    Ship *ship = &board -> ships[(unsigned int)cell -> ship_index];
    ship -> hits++;
    return ship -> hits == ship -> length ? SHOT_SUNK : SHOT_HIT;
}

char board_view_cell(const Board *board, BoardView view, int row, int col) {

    if (board == NULL || !in_bounds(row, col) ||
        (view != VIEW_PLAYER && view != VIEW_OPPONENT)) return '\0';

    const BoardCell *cell = &board -> cells[row][col];
    if (cell -> ship_index < 0) return cell -> hit ? 'o' : ' ';

    const Ship *ship = &board -> ships[(unsigned int)cell -> ship_index];
    if (ship -> hits == ship -> length) return '#';
    if (cell -> hit) return 'X';
    return view == VIEW_PLAYER ? 'S' : ' ';
}
