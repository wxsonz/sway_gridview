# sway_gridview

The sway equivalent of `~/_dot/kde_simplegrid` (its readme lists the
features; its `ScreenView.qml` is the reference for every look and motion).

## Code design
Follow my Code Book: ~/_research/software/me/code-book.md
(read it first, then the chapters it names). Kind: desktop (book-c,
book-desktop).
Check command: `make check`. One folder's tests:
`ctest --test-dir build -R '^core/grid/'`.
Differences from the book:
- Look numbers (spacing, padding, icon size) are `#define`s in
  `core/grid/grid.h` and `core/spread/spread.h`, not a data table
  (decisions/001).
- QML follows Qt's style (4 spaces, camelCase), as in huewire.

## Where things stand
- v0 (done 2026-12-04): grid, frames, stack spread, zoom and ripple, click,
  Esc, arrows, Enter, two digits; extras: sway-status USR1, audio-hud ping,
  `--allowed-output`.
- v1 (next): drag a window to another tile; drag a tile's empty space to
  move all its windows (`gridview move` exists for it; core/spread's
  `spread_layout` takes the dragged window's slot).
- v2: hover tilt in 3D, the dithered gloss (`kde_simplegrid/.../gloss.frag`),
  window shadows and hover lift, captions.
- Ideas not started: frames that stay live while open (each frame is one
  copy per open now); show the output's own picture for the first frames so
  sway's borders and title bars don't vanish at the start of the zoom.

## Quirks
- Tests start their own headless sway (`tests/lib/hsway.sh`: pixman, foot);
  they skip (77) without sway, and the window test without grim and magick.
- `GRIDVIEW_RECORD=<file>`: processes and audio-hud pings are written there
  instead of made (sys/exec).
- sway's `get_config` is the main config file only: a `bg` in an `include`d
  file isn't seen (black).
- A named workspace has `"num": -1`; only 1..count are in the grid.
