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
- Live frames (2026-12-05, decisions/004): one capture session per window
  while the grid shows; a window that changes gets a new frame, at most
  ~30 a second; tests/sys/capture/live.sh, tests/gui/window.sh.
- Snappier open (2026-12-05, decisions/004): 200 ms zoom; only the
  focused workspace is copied before it, the others show their kept frame
  (copied at start, kept between opens) until fresh ones come after it; a
  window new since the last grid fades in (gui/shaders/reveal.frag). Live
  frames: half size, 10 a second. The Meta+Tab binding needs
  `--no-repeat`: a held key's repeats closed the grid again.
- GPU frames (2026-12-05, decisions/005): with Qt on OpenGL, frames are
  dmabufs sway copies into on the GPU, imported through EGL and blitted
  into mipmapped textures on the render thread (gui/bridge/gpu_texture);
  shm stays for the CLI, the software renderer and as the fallback.
  tests/sys/capture/gpu.sh and tests/gui/gpu.sh (a render node needed).
- Frames cut to the window (2026-12-06, core/margin, bridge B14): sway
  copies a window with every surface it has, so Zen (a see-through popup
  198 px up and left of it) and Electron apps (their own drawn shadow) came
  with black bands, the window small and off-centre in its thumbnail. A
  frame whose shape isn't the window's has its black borders found along 3
  rows and columns and cut off; GPU frames read those back on the render
  thread. A border that runs on into the window's own black (Discord's
  stream view) is sized from the other pair and the window's shape. `gridview capture` cuts too. tests/gui/margin.sh with
  tests/lib/shadowed.
- huewire colours (2026-12-07, bridge B15): the focus ring, an empty
  window card, captions and the faint outlines follow huewire's scheme
  (`~/.cache/huewire/scheme.json`), read again at each open; the
  background already did (huewire.conf's `output bg`, through the include).
- Stale capture connection (2026-12-08, capture B10, bridge B16): after
  hours closed the grid stopped opening, its worker at 100% CPU. While
  the grid is closed nobody reads the capture connection; sway drops it,
  mid-message, at the next open's first request, and libwayland's
  `wl_display_roundtrip` spun on it forever. Round trips are our own now
  (bounded, a hang-up is an error) and an open makes the connection again.
  tests/sys/capture/stale.sh, tests/gui/stale.sh.
- Slide (2026-12-09, decisions/006, bridge B17, core/grid B9): `go` and
  `switch` hand the switch to the running window (`slide <n>`), which shows
  the zoom's start, switches sway behind it and pans to the new tile at
  full size; a second `go` turns the pan. Replaced a screenshot slide in
  `~/_dot/sway/bar` that flashed. tests/gui/slide.sh. 32 ms read and first
  frame at 36-82 ms headless; not measured on the GPU yet.
- No wrap (2026-12-09, core/grid B8): `go` and `move` stop at the grid's
  edges (`grid_neighbour`); sway-grid and KDE wrapped round.
- Ideas not started: show the output's own picture for the first frames so
  sway's borders and title bars don't vanish at the start of the zoom.

## Quirks
- Tests start their own headless sway (`tests/lib/hsway.sh`: pixman, foot);
  they skip (77) without sway, the window tests without grim and magick,
  and `tests/gui/control.sh` without socat too.
- Qt logs to the journal when stderr isn't a terminal: set
  `QT_FORCE_STDERR_LOGGING=1` to see QML warnings in a log file.
- A `vpointer` that exits removes its device, and the window gets a pointer
  leave: take screenshots while it still runs (`... wait 3000 &`).
- `GRIDVIEW_RECORD=<file>`: processes and audio-hud pings are written there
  instead of made (sys/exec).
- sway's `get_config` is the main config file only: a `bg` in an `include`d
  file isn't seen (black).
- sway's `visible` is false for every window on a workspace not shown:
  `is_visible` is worked out from tabs instead (core/swaytext B15), or the
  zoom into another workspace fades its windows out.
- A named workspace has `"num": -1`; only 1..count are in the grid
  (`go`/`move`/`where` count it as 1, as sway-grid did).
- sway's renderers offer different capture formats: pixman XRGB, gles2 only
  XBGR (red first); vulkan passes `gpu.sh` too (run by hand with
  `HSWAY_RENDERER=vulkan`).
- The tests draw with Qt's software renderer, which skips shaders (the
  reveal, shadows, gloss): look at those on a GPU, a headless sway with
  `HSWAY_RENDERER=gles2` and the window without `QT_QUICK_BACKEND`.
- Qt leaves `GL_SCISSOR_TEST` on between frames: raw GL in a texture
  factory (gpu_texture.cpp) must turn it off around a blit, or only the
  last scissor rect is copied.
- `GRIDVIEW_NO_GPU_FRAMES=1`: frames in shm even with Qt on OpenGL.
- libwayland 1.26 reads a half message left at a closed connection's end
  again and again without an error: never call `wl_display_roundtrip` or
  `wl_display_dispatch` on the capture connection; `sys/capture`'s
  `roundtrip` and `wait_events` take a hang-up as broken. sway closes a
  client whose unread events outgrow its buffer only once the client next
  sends something.
- gridview works on the focused output. A second screen is kept out of
  the grid by `~/_dot/sway` (2026-12-08): workspaces 1-25 are assigned to
  the laptop, the other screen shows the named workspace `tv` (num -1, so
  never a tile), Meta+Tab and `go` focus the laptop first, and
  `sway-screens` brings tv's windows back on unplug. Without that, sway
  gives a new screen the lowest free number, and moving into that tile
  moves the grid onto the TV.
- CI's container needs `--shm-size` (check.yml): at Docker's 64 MB the
  parallel tests' sways die of SIGBUS/SIGSEGV. Reproduce CI locally with
  `docker run --cpus=4` on archlinux and `ctest -j 4`.
- The audio-hud ping is a POST to 127.0.0.1:7787 that nothing waits on; with
  no audio-hud it fails quietly.
