# Changelog

Notable project changes are recorded here. There are no tagged releases yet;
new work is tracked under **Unreleased**.

## Unreleased

### Added

- Public headers, C implementations, and tests are organized under `include/`,
  `include/src/`, and `tests/`, respectively.
- Terminal table printer with Unicode/ASCII borders, state glyphs, RGB colors,
  side-by-side player/enemy boards, and a blinking coordinate cursor.
- Sample 10x10 player and enemy TSV boards.
- C11 Battleships model for ship placement, shots, sinking, win detection, and
  privacy-safe player/opponent cell views.
- Terminal UI child component for raw key input, cursor navigation, ship
  rotation, placement/fire actions, and `table.sh` rendering.
- Host/join TCP socket child with bounded, versioned line framing and typed
  parent-child IPC events.
- Versioned game messages and authoritative setup, turn, shot, win, quit, and
  disconnect coordination between the UI and socket children.
- `battleships` host/join executable and `make test` coverage for model,
  UI-input, protocols, session flow, and loopback transport.
- Development plan covering game rules, child-process architecture, TCP
  networking, implementation phases, and validation.
