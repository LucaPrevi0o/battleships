CC ?= cc
CPPFLAGS ?= -Iinclude
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

.PHONY: test clean

test: game_tests ui_tests
	./game_tests
	./ui_tests

game_tests: include/src/game.c include/game.h tests/test_game.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/game.c tests/test_game.c -o $@

ui_tests: include/src/ui.c include/ui.h include/game.h tests/test_ui.c
	$(CC) $(CPPFLAGS) $(CFLAGS) include/src/ui.c tests/test_ui.c -o $@

clean:
	rm -f game_tests ui_tests
