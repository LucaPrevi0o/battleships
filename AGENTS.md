# Battleships development plan

## Goal

Build a two-player Battleships game in C over TCP. Each player runs one process
on their own terminal. The existing `table.sh` is the terminal board renderer.

## Confirmed game rules

- Each board is 10x10, addressed as columns A-J and rows 1-10.
- The fleet has ship lengths 5, 4, 3, 3, 2, 2, 2.
- Ships may not overlap or touch, including diagonally.
- Players place ships sequentially, horizontally or vertically. Invalid
  placements do not change the board.
- During setup, WASD moves the cursor on the player's board, R rotates the
  current ship, and Space places it.
- During combat, WASD moves the cursor on the enemy field and Space fires.
- Each player fires once per turn; a hit does not grant another shot. The
  server takes the first turn.
- A shot is recorded once. A sunk ship is shown as sunk on every segment.
  The first player to sink the whole opposing fleet wins.
- Q requests a clean quit. A disconnected peer ends the current game.

## Process and network architecture

- The parent process coordinates game state and child processes; it never
  reads terminal input.
- A UI child is the only process that reads keys from the terminal. It owns
  terminal raw mode, restores terminal settings on every exit path, and uses
  the cursor and board-file options of `table.sh` to render updates.
- A network child owns TCP accept/connect, socket reads/writes, and message
  framing. It exchanges messages with the parent over local IPC pipes.
- The host's parent process is authoritative and owns both fleets and the turn
  state. The joining player's parent sends placement and shot requests; it
  cannot decide or apply remote results.
- Parents exchange UI actions and render snapshots with their children over
  pipes. The host sends only the joining player's own board and their
  opponent-field observations; it never reveals the host's unhit ship cells.
- The TCP protocol is versioned, bounded, and line-framed. The network child
  transports complete messages; the parent validates their type, phase, turn,
  coordinates, and placement/shot legality.
- The application protocol defines ordered fleet placement, readiness, start,
  fire requests, shot results, wins, and clean quit messages. The host parent
  applies every remote request to authoritative boards; the join parent keeps
  its own fleet and only observed enemy-cell results.
- Host and join commands are `./battleships host <port>` and
  `./battleships join <host> <port>`.
- Shutdown closes pipes and sockets, restores the terminal, and waits for
  children. Errors are reported rather than silently ignored.

## Implementation steps

1. **Game model and unit tests** — implement board/ship state, placement
   validation (bounds, overlap, and all eight neighboring cells), shots,
   sinking, win detection, and player-safe cell views. Add a C11 build/test
   entry point. No processes or networking in this step.
2. **Terminal UI child** — implement key handling, setup/combat cursor
   movement, ship rotation and placement, and rendering through `table.sh`.
   Define and test the parent/UI pipe messages. The UI child alone reads keys.
3. **Socket child** — implement host/client TCP connection and bounded,
   versioned line transport. Define and test local parent/network IPC and
   malformed/disconnected peer handling.
4. **Authoritative game flow** — connect both child channels to the parent
   event loop. Implement setup synchronization, turn enforcement, shot
   results, privacy-safe snapshots, win/loss, and quit/disconnect behavior.
5. **End-to-end validation** — document build and launch, test two local
   processes as host and joiner, exercise a complete game and error paths, and
   verify terminal restoration and child cleanup.

## Progress

- [x] Review and complete the development plan.
- [x] Game model and unit tests.
- [x] Terminal UI child.
- [x] Socket child.
- [x] Authoritative game flow.
- [x] End-to-end validation.

## Versioning

- The local Git repository keeps track of every update. The initial implementation commit was created at the end of step 2. `.gitignore` excludes generated test binaries and build artifacts.
- Every further implementation step should be performed in a separate branch and squash-merged on the `master` branch when fully implemented and tested.
- Every branch should contain multiple commits to split the progress on every phase (around 300 changes per commit at most). In order to keep track of smaller patches, the use of `.diff` files that contain incremental updates is suggested: a small portion of code update is applied, a `.diff` file containing such updates is saved, then another incremental update can be performed, in order to keep track of smaller individual changes.
- The `CHANGELOG` and `README` files should be updated reflecting recent changes and/or updates, as wella s this file (if needed). If this file needs to be updated, it should be reported in the commit description.