#include "game_protocol.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static void assert_round_trip(const GameMessage *message)
{
    char line[NETWORK_MAX_LINE + 1];
    GameMessage decoded = {0};

    assert(game_message_encode(message, line, sizeof(line)) == 0);
    assert(game_message_decode(line, strlen(line), &decoded) == 0);
    assert(decoded.type == message->type);
    assert(decoded.ship_index == message->ship_index);
    assert(decoded.row == message->row);
    assert(decoded.col == message->col);
    assert(decoded.orientation == message->orientation);
    assert(decoded.result == message->result);
    assert(decoded.winner == message->winner);
}

static void test_round_trips(void)
{
    const GameMessage messages[] = {
        {.type = GAME_MESSAGE_PLACE, .ship_index = 4, .row = 2, .col = 8,
         .orientation = ORIENTATION_VERTICAL},
        {.type = GAME_MESSAGE_READY},
        {.type = GAME_MESSAGE_FIRE, .row = 9, .col = 0},
        {.type = GAME_MESSAGE_START},
        {.type = GAME_MESSAGE_SHOT, .row = 3, .col = 5, .result = SHOT_SUNK},
        {.type = GAME_MESSAGE_RESULT, .row = 0, .col = 9, .result = SHOT_MISS},
        {.type = GAME_MESSAGE_WIN, .winner = GAME_SIDE_JOIN},
        {.type = GAME_MESSAGE_QUIT}
    };

    for (size_t i = 0; i < sizeof(messages) / sizeof(messages[0]); i++) {
        assert_round_trip(&messages[i]);
    }
}

static void test_invalid_encode(void)
{
    char line[NETWORK_MAX_LINE + 1];
    GameMessage message = {.type = GAME_MESSAGE_PLACE, .ship_index = FLEET_SIZE};

    assert(game_message_encode(NULL, line, sizeof(line)) == -1);
    assert(game_message_encode(&message, line, sizeof(line)) == -1);

    message = (GameMessage){.type = GAME_MESSAGE_PLACE, .row = -1};
    assert(game_message_encode(&message, line, sizeof(line)) == -1);
    message = (GameMessage){.type = GAME_MESSAGE_PLACE,
                            .orientation = (Orientation)2};
    assert(game_message_encode(&message, line, sizeof(line)) == -1);
    message = (GameMessage){.type = GAME_MESSAGE_FIRE, .col = BOARD_SIZE};
    assert(game_message_encode(&message, line, sizeof(line)) == -1);
    message = (GameMessage){.type = GAME_MESSAGE_SHOT,
                            .result = (ShotResult)99};
    assert(game_message_encode(&message, line, sizeof(line)) == -1);
    message = (GameMessage){.type = GAME_MESSAGE_WIN,
                            .winner = (GameSide)99};
    assert(game_message_encode(&message, line, sizeof(line)) == -1);
    message = (GameMessage){.type = (GameMessageType)99};
    assert(game_message_encode(&message, line, sizeof(line)) == -1);

    message = (GameMessage){.type = GAME_MESSAGE_READY};
    assert(game_message_encode(&message, line, 4) == -1);
    assert(errno == EMSGSIZE);
}

static void test_invalid_decode(void)
{
    static const char malformed[][32] = {
        "BS1 PLACE 7 0 0 H",
        "BS1 PLACE 0 10 0 H",
        "BS1 PLACE 0 0 0 X",
        "BS1 FIRE -1 0",
        "BS1 FIRE 0 10",
        "BS1 FIRE 1x 2",
        "BS1 SHOT 0 0 UNKNOWN",
        "BS1 WIN PLAYER",
        "BS1 READY extra",
        "BS2 READY",
        "BS1\tREADY"
    };

    for (size_t i = 0; i < sizeof(malformed) / sizeof(malformed[0]); i++) {
        GameMessage decoded;
        assert(game_message_decode(malformed[i], strlen(malformed[i]),
                                   &decoded) == -1);
    }

    GameMessage decoded;
    assert(game_message_decode(NULL, 0, &decoded) == -1);
    assert(game_message_decode("BS1 READY", 9, NULL) == -1);
}

int main(void)
{
    test_round_trips();
    test_invalid_encode();
    test_invalid_decode();
    puts("game protocol tests passed");
    return 0;
}
