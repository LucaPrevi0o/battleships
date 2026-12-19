# Battleships

A two-player Battleships game in C over TCP is planned. The project currently
contains the board printer, a tested game-rules model, and a terminal UI child
and socket child component. Parent-process integration needed for a playable
application is not implemented yet.

## Requirements

- Bash for `table.sh`
- A POSIX system, C11 compiler, and `make`

## Build and test

```sh
make test
```

The test target builds with strict compiler warnings and runs the game-model,
UI-input, protocol, and local TCP transport tests. Remove the generated test
executables with:

```sh
make clean
```

## Source layout

- `include/` contains public C headers.
- `include/src/` contains C implementations.
- `tests/` contains unit tests.

## Socket child

The reusable socket child API is declared in `include/network.h`. The host
accepts one TCP peer; the join role connects to it. Parent/child communication
uses typed pipe messages, and TCP messages are bounded, printable ASCII lines
with the `BS1 ` protocol prefix. The game-specific protocol and application
event loop will be added in a later phase.

## Preview the board printer

The sample files contain 10x10 player and enemy-field states:

```sh
./table.sh 1 1 10 10 \
  --player player-sample.tsv \
  --enemy enemy-sample.tsv \
  --row-labels --col-labels
```

The printer accepts blank cells, `S` for an intact player ship, `X` for a hit,
`o` for a miss, and `#` for a sunk ship. Unicode symbols are the default;
`--symbols ascii` uses plain characters. A cursor can be previewed with
`--cursor player:B4` or `--cursor enemy:B4`. Colors and blinking are enabled
automatically for terminal output when `~/.bash_commands` is available.

## Game rules

The model uses a 10x10 board and ships of lengths 5, 4, 3, 3, 2, 2, and 2.
Ships cannot overlap or touch, including diagonally. See
[`AGENTS.md`](./AGENTS.md) for the development plan, process architecture,
controls, and remaining implementation steps.
