#ifndef BATTLESHIPS_GAME_H
#define BATTLESHIPS_GAME_H

#include <stdbool.h>
#include <stdint.h>

#define BOARD_SIZE 10
#define FLEET_SIZE 7

typedef enum {
    ORIENTATION_HORIZONTAL,
    ORIENTATION_VERTICAL
} Orientation;

typedef enum {
    PLACE_OK,
    PLACE_INVALID_ARGUMENT,
    PLACE_OUT_OF_BOUNDS,
    PLACE_OVERLAP,
    PLACE_TOUCHING,
    PLACE_ALREADY_PLACED
} PlacementResult;

typedef enum {
    SHOT_HIT,
    SHOT_MISS,
    SHOT_SUNK,
    SHOT_INVALID_ARGUMENT,
    SHOT_OUT_OF_BOUNDS,
    SHOT_NOT_READY,
    SHOT_ALREADY_TAKEN
} ShotResult;

typedef enum {
    VIEW_PLAYER,
    VIEW_OPPONENT
} BoardView;

typedef struct {
    int8_t ship_index;
    bool hit;
} BoardCell;

typedef struct {
    int row;
    int col;
    uint8_t length;
    uint8_t hits;
    Orientation orientation;
    bool placed;
} Ship;

typedef struct {
    BoardCell cells[BOARD_SIZE][BOARD_SIZE];
    Ship ships[FLEET_SIZE];
} Board;

extern const uint8_t FLEET_LENGTHS[FLEET_SIZE];

void board_init(Board *board);
PlacementResult board_place_ship(Board *board, unsigned int ship_index,
                                 int row, int col, Orientation orientation);
bool board_all_ships_placed(const Board *board);
bool board_all_ships_sunk(const Board *board);
ShotResult board_fire(Board *board, int row, int col);
char board_view_cell(const Board *board, BoardView view, int row, int col);

#endif
