#include "session.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void place_test_fleet(GameSession *session, GameSession *host,
                             GameMessage host_messages[2],
                             size_t *host_message_count)
{
    static const int rows[FLEET_SIZE] = {0, 2, 4, 6, 8, 8, 8};
    static const int cols[FLEET_SIZE] = {0, 0, 0, 0, 0, 3, 6};

    for (unsigned int ship = 0; ship < FLEET_SIZE; ship++) {
        GameMessage outgoing[2];
        size_t outgoing_count = 0;
        UiAction action = {
            .type = UI_ACTION_PLACE,
            .row = rows[ship],
            .col = cols[ship],
            .orientation = ORIENTATION_HORIZONTAL
        };
        assert(game_session_local_action(session, &action, outgoing,
                                         &outgoing_count) == 0);
        if (session->local_side == GAME_SIDE_JOIN) {
            for (size_t i = 0; i < outgoing_count; i++) {
                GameMessage incoming = outgoing[i];
                *host_message_count = 0;
                assert(game_session_remote_message(host, &incoming,
                                                   host_messages,
                                                   host_message_count) == 0);
            }
        }
    }
}

static void test_setup_turns_and_privacy(void)
{
    GameSession host;
    GameSession join;
    GameMessage messages[2];
    size_t count = 0;
    game_session_init(&host, GAME_SIDE_HOST);
    game_session_init(&join, GAME_SIDE_JOIN);

    place_test_fleet(&host, &host, messages, &count);
    assert(host.phase == UI_PHASE_SETUP);
    assert(host.ready[GAME_SIDE_HOST]);

    place_test_fleet(&join, &host, messages, &count);
    assert(host.phase == UI_PHASE_COMBAT);
    assert(host.can_act);
    assert(count == 1);
    assert(messages[0].type == GAME_MESSAGE_START);

    assert(game_session_remote_message(&join, &messages[0], messages,
                                       &count) == 0);
    assert(join.phase == UI_PHASE_COMBAT);
    assert(!join.can_act);

    UiSnapshot snapshot;
    game_session_snapshot(&join, &snapshot);
    assert(snapshot.player_cells[0] == 'S');
    assert(snapshot.enemy_cells[0] == ' ');
}

static void test_authoritative_turn_flow(void)
{
    GameSession host;
    GameSession join;
    GameMessage outgoing[2];
    size_t count = 0;
    game_session_init(&host, GAME_SIDE_HOST);
    game_session_init(&join, GAME_SIDE_JOIN);

    place_test_fleet(&host, &host, outgoing, &count);
    place_test_fleet(&join, &host, outgoing, &count);
    assert(count == 1 && outgoing[0].type == GAME_MESSAGE_START);
    GameMessage start = outgoing[0];
    assert(game_session_remote_message(&join, &start, outgoing, &count) == 0);

    UiAction host_fire = {.type = UI_ACTION_FIRE, .row = 9, .col = 9};
    assert(game_session_local_action(&host, &host_fire, outgoing, &count) == 0);
    assert(count == 1 && outgoing[0].type == GAME_MESSAGE_SHOT);
    GameMessage incoming = outgoing[0];
    assert(game_session_remote_message(&join, &incoming, outgoing, &count) == 0);
    assert(join.can_act);

    UiAction join_fire = {.type = UI_ACTION_FIRE, .row = 9, .col = 8};
    assert(game_session_local_action(&join, &join_fire, outgoing, &count) == 0);
    assert(count == 1 && outgoing[0].type == GAME_MESSAGE_FIRE);
    incoming = outgoing[0];
    assert(game_session_remote_message(&host, &incoming, outgoing, &count) == 0);
    assert(count == 1 && outgoing[0].type == GAME_MESSAGE_RESULT);
    assert(host.can_act);
    incoming = outgoing[0];
    GameMessage invalid_result = incoming;
    invalid_result.row = -1;
    assert(game_session_remote_message(&join, &invalid_result, outgoing,
                                       &count) == -1);
    assert(game_session_remote_message(&join, &incoming, outgoing, &count) == 0);
    assert(!join.can_act);
    assert(join.enemy_cells[9 * BOARD_SIZE + 8] == 'o');

    assert(game_session_remote_message(&host, &incoming, outgoing, &count) == -1);
}

static void test_disconnect_and_quit(void)
{
    GameSession session;
    GameMessage outgoing[2];
    size_t count = 0;
    game_session_init(&session, GAME_SIDE_HOST);
    game_session_disconnected(&session);
    assert(session.phase == UI_PHASE_FINISHED);
    assert(strstr(session.status, "disconnected") != NULL);

    game_session_init(&session, GAME_SIDE_JOIN);
    GameMessage quit = {.type = GAME_MESSAGE_QUIT};
    assert(game_session_remote_message(&session, &quit, outgoing, &count) == 0);
    assert(session.phase == UI_PHASE_FINISHED);
    UiAction dismiss = {.type = UI_ACTION_QUIT};
    assert(game_session_local_action(&session, &dismiss, outgoing, &count) == 0);
    assert(count == 0);
}

static void test_complete_win_flow(void)
{
    GameSession host;
    GameSession join;
    GameMessage messages[2];
    size_t count = 0;
    game_session_init(&host, GAME_SIDE_HOST);
    game_session_init(&join, GAME_SIDE_JOIN);
    place_test_fleet(&host, &host, messages, &count);
    place_test_fleet(&join, &host, messages, &count);
    GameMessage start = messages[0];
    assert(game_session_remote_message(&join, &start, messages, &count) == 0);

    int miss_number = 0;
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            if (host.boards[GAME_SIDE_JOIN].cells[row][col].ship_index < 0) {
                continue;
            }
            UiAction fire = {
                .type = UI_ACTION_FIRE, .row = row, .col = col
            };
            assert(game_session_local_action(&host, &fire, messages,
                                             &count) == 0);
            size_t host_count = count;
            GameMessage shot = messages[0];
            assert(shot.type == GAME_MESSAGE_SHOT);
            assert(game_session_remote_message(&join, &shot, messages,
                                               &count) == 0);
            if (host.phase == UI_PHASE_FINISHED) {
                assert(host_count == 2 &&
                       messages[1].type == GAME_MESSAGE_WIN);
                GameMessage win = messages[1];
                assert(game_session_remote_message(&join, &win, messages,
                                                   &count) == 0);
                break;
            }

            UiAction reply = {
                .type = UI_ACTION_FIRE,
                .row = miss_number < BOARD_SIZE ? 7 : 9,
                .col = miss_number % BOARD_SIZE
            };
            miss_number++;
            assert(game_session_local_action(&join, &reply, messages,
                                             &count) == 0);
            GameMessage request = messages[0];
            assert(game_session_remote_message(&host, &request, messages,
                                               &count) == 0);
            GameMessage result = messages[0];
            assert(game_session_remote_message(&join, &result, messages,
                                               &count) == 0);
        }
        if (host.phase == UI_PHASE_FINISHED) {
            break;
        }
    }

    assert(host.phase == UI_PHASE_FINISHED);
    assert(join.phase == UI_PHASE_FINISHED);
    assert(strstr(host.status, "win") != NULL);
    assert(strstr(join.status, "lose") != NULL);
}

int main(void)
{
    test_setup_turns_and_privacy();
    test_authoritative_turn_flow();
    test_disconnect_and_quit();
    test_complete_win_flow();
    puts("game session tests passed");
    return 0;
}
