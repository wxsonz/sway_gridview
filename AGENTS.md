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
- v1 (done 2026-12-04): drag a window to another tile (placeholder, glide
  on landing), drag a tile's empty space to move all its windows
  (`gridview move-tile`); tested with a virtual pointer (tests/gui/drag.sh).
- v2 (done 2026-12-04): hover tilt in 3D, the dithered gloss, window and
  tile shadows (gui/shaders), hover lift, captions. Window capture works
  under sway's GPU renderer too (XBGR only there; tests/sys/capture/gpu.sh).
- `sway-grid` merged in (2026-12-04): `gridview go|move <dir>` and
  `gridview where`. The sway config and its scripts live in `~/_dot/sway`
  (install.sh links them into place); the README is for the public, local
  paths go here.
- Ideas not started: frames that stay live while open (each frame is one
  copy per open now); show the output's own picture for the first frames so
  sway's borders and title bars don't vanish at the start of the zoom.

## Quirks
- Tests start their own headless sway (`tests/lib/hsway.sh`: pixman, foot);
  they skip (77) without sway, and the window test without grim and magick.
- Qt logs to the journal when stderr isn't a terminal: set
  `QT_FORCE_STDERR_LOGGING=1` to see QML warnings in a log file.
- A `vpointer` that exits removes its device, and the window gets a pointer
  leave: take screenshots while it still runs (`... wait 3000 &`).
- `GRIDVIEW_RECORD=<file>`: processes and audio-hud pings are written there
  instead of made (sys/exec).
- sway's `get_config` is the main config file only: a `bg` in an `include`d
  file isn't seen (black).
- A named workspace has `"num": -1`; only 1..count are in the grid
  (`go`/`move`/`where` count it as 1, as sway-grid did).
- sway's renderers offer different capture formats: pixman XRGB, gles2 only
  XBGR (red first); vulkan passes `gpu.sh` too (run by hand with
  `HSWAY_RENDERER=vulkan`).
- The audio-hud ping is a POST to 127.0.0.1:7787 that nothing waits on; with
  no audio-hud it fails quietly.
