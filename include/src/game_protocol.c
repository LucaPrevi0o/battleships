#include "game_protocol.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *shot_result_name(ShotResult result)
{
    switch (result) {
        case SHOT_HIT: return "HIT";
        case SHOT_MISS: return "MISS";
        case SHOT_SUNK: return "SUNK";
        default: return NULL;
    }
}

int game_message_encode(const GameMessage *message, char *line,
                        size_t line_capacity)
{
    if (message == NULL || line == NULL || line_capacity == 0) {
        errno = EINVAL;
        return -1;
    }

    int length = -1;
    switch (message->type) {
        case GAME_MESSAGE_PLACE:
            if (message->ship_index >= FLEET_SIZE ||
                message->row < 0 || message->row >= BOARD_SIZE ||
                message->col < 0 || message->col >= BOARD_SIZE ||
                (message->orientation != ORIENTATION_HORIZONTAL &&
                 message->orientation != ORIENTATION_VERTICAL)) {
                errno = EINVAL;
                return -1;
            }
            length = snprintf(line, line_capacity, "BS1 PLACE %u %d %d %c",
                              message->ship_index, message->row, message->col,
                              message->orientation == ORIENTATION_HORIZONTAL
                                  ? 'H' : 'V');
            break;
        case GAME_MESSAGE_READY:
            length = snprintf(line, line_capacity, "BS1 READY");
            break;
        case GAME_MESSAGE_FIRE:
            if (message->row < 0 || message->row >= BOARD_SIZE ||
                message->col < 0 || message->col >= BOARD_SIZE) {
                errno = EINVAL;
                return -1;
            }
            length = snprintf(line, line_capacity, "BS1 FIRE %d %d",
                              message->row, message->col);
            break;
        case GAME_MESSAGE_START:
            length = snprintf(line, line_capacity, "BS1 START");
            break;
        case GAME_MESSAGE_SHOT:
        case GAME_MESSAGE_RESULT: {
            const char *result = shot_result_name(message->result);
            if (result == NULL || message->row < 0 ||
                message->row >= BOARD_SIZE || message->col < 0 ||
                message->col >= BOARD_SIZE) {
                errno = EINVAL;
                return -1;
            }
            length = snprintf(line, line_capacity, "BS1 %s %d %d %s",
                              message->type == GAME_MESSAGE_SHOT ? "SHOT" :
                                                                   "RESULT",
                              message->row, message->col, result);
            break;
        }
        case GAME_MESSAGE_WIN:
            if (message->winner != GAME_SIDE_HOST &&
                message->winner != GAME_SIDE_JOIN) {
                errno = EINVAL;
                return -1;
            }
            length = snprintf(line, line_capacity, "BS1 WIN %s",
                              message->winner == GAME_SIDE_HOST ? "HOST" :
                                                                  "JOIN");
            break;
        case GAME_MESSAGE_QUIT:
            length = snprintf(line, line_capacity, "BS1 QUIT");
            break;
        default:
            errno = EINVAL;
            return -1;
    }

    if (length < 0 || (size_t)length >= line_capacity ||
        (size_t)length > NETWORK_MAX_LINE) {
        errno = EMSGSIZE;
        return -1;
    }
    return 0;
}

static int parse_number(const char *token, unsigned long maximum,
                        unsigned long *value)
{
    if (token == NULL || *token == '\0') {
        return -1;
    }
    for (const char *cursor = token; *cursor != '\0'; cursor++) {
        if (*cursor < '0' || *cursor > '9') {
            return -1;
        }
    }

    errno = 0;
    char *end = NULL;
    unsigned long parsed = strtoul(token, &end, 10);
    if (errno != 0 || end == token || *end != '\0' || parsed > maximum) {
        return -1;
    }
    *value = parsed;
    return 0;
}

static size_t split_tokens(char *line, char **tokens, size_t capacity)
{
    size_t count = 0;
    char *cursor = line;
    while (*cursor != '\0') {
        while (*cursor == ' ') {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }
        if (count == capacity) {
            return capacity + 1;
        }
        tokens[count++] = cursor;
        while (*cursor != '\0' && *cursor != ' ') {
            cursor++;
        }
        if (*cursor == ' ') {
            *cursor++ = '\0';
        }
    }
    return count;
}

int game_message_decode(const char *line, size_t length,
                       GameMessage *message)
{
    if (message == NULL || network_line_validate(line, length) < 0) {
        errno = EINVAL;
        return -1;
    }

    char copy[NETWORK_MAX_LINE + 1];
    memcpy(copy, line, length);
    copy[length] = '\0';
    char *tokens[7];
    size_t count = split_tokens(copy, tokens, 7);
    if (count < 2 || count > 6 || strcmp(tokens[0], "BS1") != 0) {
        errno = EPROTO;
        return -1;
    }

    GameMessage decoded = {0};
    unsigned long first;
    unsigned long second;
    unsigned long third;

    if (strcmp(tokens[1], "PLACE") == 0 && count == 6) {
        if (parse_number(tokens[2], FLEET_SIZE - 1, &first) < 0 ||
            parse_number(tokens[3], BOARD_SIZE - 1, &second) < 0 ||
            parse_number(tokens[4], BOARD_SIZE - 1, &third) < 0 ||
            (strcmp(tokens[5], "H") != 0 && strcmp(tokens[5], "V") != 0)) {
            errno = EPROTO;
            return -1;
        }
        decoded.type = GAME_MESSAGE_PLACE;
        decoded.ship_index = (unsigned int)first;
        decoded.row = (int)second;
        decoded.col = (int)third;
        decoded.orientation = strcmp(tokens[5], "H") == 0
                                  ? ORIENTATION_HORIZONTAL
                                  : ORIENTATION_VERTICAL;
    } else if (strcmp(tokens[1], "READY") == 0 && count == 2) {
        decoded.type = GAME_MESSAGE_READY;
    } else if (strcmp(tokens[1], "FIRE") == 0 && count == 4) {
        if (parse_number(tokens[2], BOARD_SIZE - 1, &first) < 0 ||
            parse_number(tokens[3], BOARD_SIZE - 1, &second) < 0) {
            errno = EPROTO;
            return -1;
        }
        decoded.type = GAME_MESSAGE_FIRE;
        decoded.row = (int)first;
        decoded.col = (int)second;
    } else if (strcmp(tokens[1], "START") == 0 && count == 2) {
        decoded.type = GAME_MESSAGE_START;
    } else if ((strcmp(tokens[1], "SHOT") == 0 ||
                strcmp(tokens[1], "RESULT") == 0) && count == 5) {
        if (parse_number(tokens[2], BOARD_SIZE - 1, &first) < 0 ||
            parse_number(tokens[3], BOARD_SIZE - 1, &second) < 0) {
            errno = EPROTO;
            return -1;
        }
        if (strcmp(tokens[4], "HIT") == 0) {
            decoded.result = SHOT_HIT;
        } else if (strcmp(tokens[4], "MISS") == 0) {
            decoded.result = SHOT_MISS;
        } else if (strcmp(tokens[4], "SUNK") == 0) {
            decoded.result = SHOT_SUNK;
        } else {
            errno = EPROTO;
            return -1;
        }
        decoded.type = strcmp(tokens[1], "SHOT") == 0
                           ? GAME_MESSAGE_SHOT : GAME_MESSAGE_RESULT;
        decoded.row = (int)first;
        decoded.col = (int)second;
    } else if (strcmp(tokens[1], "WIN") == 0 && count == 3) {
        if (strcmp(tokens[2], "HOST") != 0 &&
            strcmp(tokens[2], "JOIN") != 0) {
            errno = EPROTO;
            return -1;
        }
        decoded.type = GAME_MESSAGE_WIN;
        decoded.winner = strcmp(tokens[2], "HOST") == 0
                             ? GAME_SIDE_HOST : GAME_SIDE_JOIN;
    } else if (strcmp(tokens[1], "QUIT") == 0 && count == 2) {
        decoded.type = GAME_MESSAGE_QUIT;
    } else {
        errno = EPROTO;
        return -1;
    }

    *message = decoded;
    return 0;
}
