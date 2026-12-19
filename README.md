# Battleships

A two-player Battleships game in C over TCP. The host owns the authoritative
game state; the joining player sends placement and shot requests. The parent
process coordinates the terminal UI and socket child processes.

## Requirements

- Bash for `table.sh`
- A POSIX system, C11 compiler, and `make`

## Build and test

```sh
make
make test
```

Start the host and then connect the second player:

```sh
./battleships host 5000
./battleships join 127.0.0.1 5000
```

The UI controls are WASD to move, R to rotate during ship placement, Space to
place a ship or fire, and Q to quit. The host takes the first turn. The test
target builds with strict compiler warnings and runs model, UI, network,
application-protocol, and authoritative-session tests. Remove generated
executables with:

```sh
make clean
```

## Source layout

- `include/` contains public C headers.
- `include/src/` contains C implementations.
- `tests/` contains unit tests.

## Process and network architecture

The host accepts one TCP peer; the join role connects to it. Parent/child
communication uses typed pipe messages, and TCP messages are bounded,
printable ASCII lines with the `BS1 ` protocol prefix. The host validates
placement order, readiness, turns, coordinates, and shot outcomes. Its UI
snapshot contains its own board and observed shots only; the joining player
never receives the host's unhit ship locations.

The authoritative session logic is covered by unit tests. A complete local
host/join match, remote quit, clean child shutdown, and terminal restoration
have also been validated end to end.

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
