# Battleships

A two-player Battleships game in C over TCP is planned. The project currently
contains the board printer and a tested game-rules model; the interactive UI,
networking, and playable application are not implemented yet.

## Requirements

- Bash for `table.sh`
- A C11 compiler and `make` for the game model tests

## Build and test

```sh
make test
```

The test target builds with strict compiler warnings and runs the board-model
tests. Remove the generated test executable with:

```sh
make clean
```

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
