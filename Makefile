CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

.PHONY: test clean

test: game_tests ui_tests
	./game_tests
	./ui_tests

game_tests: game.c game.h test_game.c
	$(CC) $(CFLAGS) game.c test_game.c -o $@

ui_tests: ui.c ui.h game.h test_ui.c
	$(CC) $(CFLAGS) ui.c test_ui.c -o $@

clean:
	rm -f game_tests ui_tests
