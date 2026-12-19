CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2

.PHONY: test clean

test: game_tests
	./game_tests

game_tests: game.c game.h test_game.c
	$(CC) $(CFLAGS) game.c test_game.c -o $@

clean:
	rm -f game_tests
