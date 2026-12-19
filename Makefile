CC ?= cc
CPPFLAGS ?= -Iinclude
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

.PHONY: all docs test clean

all: battleships

docs:
	mkdir -p build/docs
	doxygen Doxyfile

test: game_tests ui_tests network_protocol_tests network_tests game_protocol_tests session_tests
	./game_tests
	./ui_tests
	./network_protocol_tests
	./network_tests
	./game_protocol_tests
	./session_tests
	./tests/test_project_automation.sh

game_tests: include/src/game.c include/game.h tests/test_game.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/game.c tests/test_game.c -o $@

ui_tests: include/src/ui.c include/ui.h include/game.h tests/test_ui.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/ui.c tests/test_ui.c -o $@

network_protocol_tests: include/src/network_protocol.c include/network_protocol.h tests/test_network_protocol.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/network_protocol.c tests/test_network_protocol.c -o $@

network_tests: include/src/network.c include/src/network_protocol.c include/network.h include/network_protocol.h tests/test_network.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/network.c include/src/network_protocol.c tests/test_network.c -o $@

game_protocol_tests: include/src/game_protocol.c include/src/network_protocol.c include/game_protocol.h include/game.h include/network_protocol.h tests/test_game_protocol.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/game_protocol.c include/src/network_protocol.c tests/test_game_protocol.c -o $@

session_tests: include/src/session.c include/src/session_remote.c include/src/game.c include/src/game_protocol.c include/src/network_protocol.c include/session.h include/game_protocol.h include/ui.h tests/test_session.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/session.c include/src/session_remote.c include/src/game.c include/src/game_protocol.c include/src/network_protocol.c tests/test_session.c -o $@

battleships: main.c include/src/app.c include/src/app_loop.c include/src/session.c include/src/session_remote.c include/src/ui.c include/src/network.c include/src/game.c include/src/game_protocol.c include/src/network_protocol.c
	$(CC) $(CPPFLAGS) $(CFLAGS) main.c include/src/app.c include/src/app_loop.c include/src/session.c include/src/session_remote.c include/src/ui.c include/src/network.c include/src/game.c include/src/game_protocol.c include/src/network_protocol.c -o $@

clean:
	rm -f battleships game_tests ui_tests network_protocol_tests network_tests game_protocol_tests session_tests
	rm -rf build/docs
