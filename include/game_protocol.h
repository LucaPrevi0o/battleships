#ifndef BATTLESHIPS_GAME_PROTOCOL_H
#define BATTLESHIPS_GAME_PROTOCOL_H

#include "game.h"
#include "network_protocol.h"

#include <stddef.h>

typedef enum {
    GAME_MESSAGE_PLACE,
    GAME_MESSAGE_READY,
    GAME_MESSAGE_FIRE,
    GAME_MESSAGE_START,
    GAME_MESSAGE_SHOT,
    GAME_MESSAGE_RESULT,
    GAME_MESSAGE_WIN,
    GAME_MESSAGE_QUIT
} GameMessageType;

typedef enum {
    GAME_SIDE_HOST,
    GAME_SIDE_JOIN
} GameSide;

typedef struct {
    GameMessageType type;
    unsigned int ship_index;
    int row;
    int col;
    Orientation orientation;
    ShotResult result;
    GameSide winner;
} GameMessage;

int game_message_encode(const GameMessage *message, char *line,
                        size_t line_capacity);
int game_message_decode(const char *line, size_t length,
                        GameMessage *message);

#endif
