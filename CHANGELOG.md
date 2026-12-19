# Changelog

Notable project changes are recorded here. Each milestone links to the commit
that records it; phase changes are squash-merged where noted.

## Unreleased

### Repository automation — 2026-12-19

**Contribution templates and labels:** [`f635384`](https://github.com/LucaPrevi0o/battleships/commit/f635384)

- Added structured bug-report and feature-request forms, a template chooser,
  and a pull-request checklist.
- Added an idempotent `gh` script to create or update issue type, priority, and
  status labels.

**Continuous integration:** [`d767dab`](https://github.com/LucaPrevi0o/battleships/commit/d767dab)

- Added GitHub Actions CI for branch pushes, pull requests targeting `master`,
  and manual runs. It builds the game and runs the full test suite with strict
  compiler warnings.

**Generated documentation and publishing:** squash merge
[`9a885ab`](https://github.com/LucaPrevi0o/battleships/commit/9a885ab)

- Added Doxygen configuration and `make docs` for reproducible local API docs.
- Added a GitHub Pages workflow and configured Pages to publish the generated
  documentation.
- Added Markdown contributor guides and a Wiki synchronization workflow,
  which requires the repository's `WIKI_TOKEN` Actions secret.

### GitHub Projects automation — 2026-12-19

**Squash merge:** [`3428af9`](https://github.com/LucaPrevi0o/battleships/commit/3428af9)

- Added an Actions workflow that idempotently adds issues and pull requests to
  the configured Project and maps issue/PR events to the agreed status values.
- Added the `status:ready` label to mark issues whose requirements are ready to
  start, plus a manual workflow run that validates Project access and status
  configuration.
- Uses the `PROJECT_TOKEN` Actions secret (classic PAT `project` and `read:org`
  scopes) and repository variables for the board, field, and status options.

### Automation follow-up — 2026-12-19

**Publishing and event-policy fixes:** squash merge
[`c41058c`](https://github.com/LucaPrevi0o/battleships/commit/c41058c)

- Installed Graphviz in the documentation workflow; the Pages deployment now
  completes successfully.
- Scoped the public-repository `pull_request_target` exception to the Projects
  workflow, which checks out only trusted repository code.
- Normalized the wrapped JSON response from `gh project item-list`. PR #3
  merged as [`f8ff602`](https://github.com/LucaPrevi0o/battleships/commit/f8ff602)
  uses the ID returned by `gh project item-add` to avoid an unreliable immediate
  refresh. Live issue and PR status transitions were verified on the board.

## [1.0.0] — 2026-12-19

**Tag and release:** [v1.0](https://github.com/LucaPrevi0o/battleships/releases/tag/v1.0)
at [`59a9af3`](https://github.com/LucaPrevi0o/battleships/commit/59a9af3).

### Authoritative multiplayer game flow — 2026-12-19

**Squash-merge:** [`27fa144`](https://github.com/LucaPrevi0o/battleships/commit/27fa1448b2ca9d3ca6cd464d7444fdd7ed6786bf)

- Added the `./battleships host <port>` and `./battleships join <host> <port>`
  executable entry points.
- Added the versioned game-message protocol for ship placement, readiness,
  game start, fire requests, shot results, wins, and clean quits.
- Made the host authoritative for both fleets, placement validation, readiness,
  turn order, shot outcomes, and win detection. The host takes the first turn;
  a hit does not grant another shot.
- Coordinated the parent process with the UI and TCP child processes over
  pipes. Added privacy-safe UI snapshots that do not reveal the host's unhit
  ships to the joining player.
- Added setup, combat, win/loss, quit, and disconnect handling, including
  terminal restoration and child-process cleanup.
- Added protocol and session tests. A full local host/join match, remote quit,
  clean child shutdown, and terminal restoration were exercised end to end.
  The full test suite also passed with AddressSanitizer and
  UndefinedBehaviorSanitizer.

### Host/join TCP transport — 2026-12-19

**Squash-merge:** [`02d59e1`](https://github.com/LucaPrevi0o/battleships/commit/02d59e1a73832122127d6a83896a85b9fd9c6400)

- Added a network child that accepts one TCP peer in host mode or connects to
  the host in join mode.
- Added typed parent/network pipe commands and events, plus bounded,
  printable, newline-framed `BS1 ` messages.
- Added handling and tests for loopback exchange, malformed frames,
  disconnection, and graceful child shutdown.

### C source-tree organization — 2026-12-19

**Squash-merge:** [`3a5e662`](https://github.com/LucaPrevi0o/battleships/commit/3a5e6628d1772e6b1c649c6de3d13d1f3023fad4)

- Organized public headers under `include/`, C implementations under
  `include/src/`, and tests under `tests/`.
- Updated build targets, include paths, and project documentation to match.

### Terminal UI child — 2026-12-19

**Squash-merge:** [`c64201a`](https://github.com/LucaPrevi0o/battleships/commit/c64201a392245a28ed990a7b663a22d466f0af9e)

- Added a UI child that reads keyboard input in terminal raw mode, navigates
  the board with WASD, rotates ships with R, and sends place, fire, and quit
  actions to the parent.
- Added snapshot rendering through `table.sh` and temporary TSV board files.
  The UI child restores the terminal when it exits.
- Added unit tests for UI controls and parent/UI updates.

### Initial game model and terminal renderer — 2026-12-19

**Initial commit:** [`fe4c9d3`](https://github.com/LucaPrevi0o/battleships/commit/fe4c9d36d230765582885c29af02fa3036ccec6b)

- Added the C game model and tests for the 10x10 board, fleet placement,
  bounds, overlap and touching rules (including diagonals), shots, sinking, win
  detection, and player-safe versus opponent-safe cell views.
- Added `table.sh`, a configurable terminal table printer with dimensions,
  row/column labels, alignment, padding, Unicode/ASCII/no-border styles, and
  TSV input.
- Extended the printer for side-by-side Battleships player/enemy boards,
  Unicode/ASCII ship, hit, miss, and sunk symbols, RGB color helpers from
  `~/.bash_commands`, and a coordinate cursor using the `BLINK` style; added
  sample player and enemy TSV files.

### Project plan and documentation — 2026-12-19

**Commits:** [`ce7c6b3`](https://github.com/LucaPrevi0o/battleships/commit/ce7c6b39d543c02fdc5458a839a4fd1b1bc4322e)
and [`cd51555`](https://github.com/LucaPrevi0o/battleships/commit/cd51555580df5eba092b815ab4396d11195cbacc)

- Added the development plan, confirmed game rules, architecture and phase
  checklist, and documented the branch and squash-merge workflow.
- Added the initial README, changelog, and `.gitignore`.
