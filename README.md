# Battleships

A two-player Battleships game in C over TCP. The host owns the authoritative
game state; the joining player sends placement and shot requests. The parent
process coordinates the terminal UI and socket child processes.

## Requirements

- Bash for `table.sh`
- A POSIX system, C11 compiler, and `make`

## Build and test

The project requires a C11 compiler and `make`. To generate API documentation
locally, install Doxygen and Graphviz and run `make docs`; the HTML site is
written to `build/docs/html/`.

```sh
make
make test
make docs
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

`table.sh` accepts tab-separated values from standard input in single-table
mode. For example:

```sh
printf 'S\t\tX\n\t#\to\n' |
  ./table.sh 2 1 2 3 --input - --row-labels --col-labels
```

The printer accepts blank cells, `S` for an intact player ship, `X` for a hit,
`o` for a miss, and `#` for a sunk ship. Unicode symbols are the default;
`--symbols ascii` uses plain characters. A cursor can be previewed with
`--cursor player:B4` or `--cursor enemy:B4`. Colors and blinking are enabled
automatically for terminal output when `~/.bash_commands` is available.

## Documentation and contribution

- The [API documentation site](https://lucaprevi0o.github.io/battleships/) is
  configured for GitHub Actions deployment from `master`. Run `make docs`
  locally to regenerate it.
- Contributor guides are maintained in the
  [GitHub Wiki](https://github.com/LucaPrevi0o/battleships/wiki). Wiki sync runs
  on `master` pushes and manual workflow dispatch; repository administrators
  must configure a `WIKI_TOKEN` Actions secret with write access to the Wiki.
- CI runs `make clean all test` on branch pushes and pull requests targeting
  `master`.
- Issue and pull-request templates are available in GitHub. To create or update
  the repository's standard labels, authenticate with `gh` and run
  `./scripts/sync-labels.sh` from the repository root.
- The Projects workflow adds issues and pull requests to the configured board
  and updates their status: new issues go to Backlog, applying the
`status:ready` label moves an issue to Ready, assignment moves work to In
Progress, review-ready pull requests go to In review, and closed issues or
pull requests go to Done. Draft pull requests are In Progress.
- Configure the repository Actions secret `PROJECT_TOKEN` with a classic
  personal access token that has the `project` and `read:org` scopes. Set the
  repository variables `PROJECT_OWNER`, `PROJECT_NUMBER`, and
  `PROJECT_STATUS_FIELD`, plus `PROJECT_STATUS_BACKLOG`, `PROJECT_STATUS_READY`,
  `PROJECT_STATUS_IN_PROGRESS`, `PROJECT_STATUS_IN_REVIEW`, and
  `PROJECT_STATUS_DONE` to match the board. Manually dispatch the Projects
  workflow to validate the token, field, and status options.
- GitHub blocks `pull_request_target` by default in public repositories. This
  repository allows it only for `.github/workflows/projects.yml` through a
  repository Actions event policy. Keep that exception scoped to this workflow:
  it must use trusted repository code and must never check out or execute PR code.

## Game rules

The model uses a 10x10 board and ships of lengths 5, 4, 3, 3, 2, 2, and 2.
Ships cannot overlap or touch, including diagonally. See
[`AGENTS.md`](./AGENTS.md) for the development plan, process architecture,
controls, and implementation history.
