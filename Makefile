CC ?= cc
CPPFLAGS ?= -Iinclude
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

.PHONY: test clean

test: game_tests ui_tests network_protocol_tests network_tests
	./game_tests
	./ui_tests
	./network_protocol_tests
	./network_tests

game_tests: include/src/game.c include/game.h tests/test_game.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/game.c tests/test_game.c -o $@

ui_tests: include/src/ui.c include/ui.h include/game.h tests/test_ui.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/ui.c tests/test_ui.c -o $@

network_protocol_tests: include/src/network_protocol.c include/network_protocol.h tests/test_network_protocol.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/network_protocol.c tests/test_network_protocol.c -o $@

network_tests: include/src/network.c include/src/network_protocol.c include/network.h include/network_protocol.h tests/test_network.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/network.c include/src/network_protocol.c tests/test_network.c -o $@

clean:
	rm -f game_tests ui_tests network_protocol_tests network_tests
