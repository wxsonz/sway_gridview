# CONTRACT: gui/bridge/

## Job
Hand the core's and sys' results to QML, and QML's clicks and keys back.

## Owns
The window (a layer-shell overlay), the control socket's listener, and the
last open's state: the tree (read again after each move), the tiles model,
the thumbnails. Two worker threads (`Worker`): one runs everything that
talks to sway, the capture connection and audio-hud, one job at a time in
the order asked; the other reads the control socket's lines.

## Publishes (to QML, as the `grid` property of Main.qml)
- Properties: `shown` (the open/close animation's target), `columns`,
  `rows`, `count`, `focusIndex`, `selectedIndex` (writable), `animationMs`,
  `screenWidth`, `screenHeight`, `areaX`, `areaY`, `tiles`, `thumbs`,
  `bgColor`, `bgImage`, `bgMode`, `accentColor`, `cardColor`, `textColor`,
  `captionColor` (B15), `spacing`, `padding`, `iconSize`, `sliding`,
  `slideFrom`, `slideTo` (B17)
- `tiles[i]`: `{workspace, x, y, w, h, delay, windows: [{conId, appId, title,
  order, visible, movable, screen, slot}], stacks: [rect]}`; `screen` is
  output-local px, `slot` and `stacks` tile-local (core/spread); `movable`
  is false for a sticky window
- `thumbs`: `{"<conId>": url}`, the latest frame of each window (a new url
  each time the window changes); at open it already holds every window's
  kept frame (B12)
- `switchTo(index)`, `focusWindow(index, conId)`, `close()`,
  `step(dx, dy)`, `digit(n) -> bool` (true: a row is waiting),
  `forgetDigit()`, `activateSelected()`, `slideDone()` (B17)
- `dragLayout(index, conId, over) -> {slots: {"<conId>": rect}, stacks,
  placeholder}`: tile index's layout while window conId is held over tile
  over (-1: none); `placeholder` only where it would land (core/spread B8)
- `moveWindow(conId, to)`, `moveTile(from, to)`: tile indexes
- Image providers: `image://thumb/<conId>?<generation>` (the captured frame),
  `image://icon/<appId>` (the icon theme's icon for the app)
- `gridview-window [flags]`: the flags of core/settings; exit 2 on a bad
  one, 3 when another window already listens

## Uses
core/settings, core/grid, core/spread, core/margin, core/swaytext,
sys/swaystate, sys/ctl, sys/notify, sys/capture.

## Behaviours (PROOF-10: the open/close feel is the human's check)
- **B1** `open`: sway's tree, background and the frames of the focused
  workspace's windows are read off the GUI thread; then the overlay is
  shown on the focused output and `shown` goes true on the next frame. The
  other windows aren't copied during the zoom: they show their kept frame
  (B12), and their fresh ones come once it ends (B11). Not when
  `--allowed-output` names another output.
- **B2** `close`: `shown` goes false; the overlay hides after
  `animationMs`. audio-hud hears `grid=1` on open and `grid=0` on close.
- **B3** `switchTo` and `focusWindow` send sway the command off the GUI
  thread, ping the bar, and close with the zoom into that tile.
- **B4** `toggle` while opening or closing is ignored; `quit` ends.
- **B5** `moveWindow` and `moveTile` send sway the move off the GUI thread,
  ping the bar, read the tree again and lay the tiles out anew
  (`layoutChanged`, sway refused or not). The grid stays open; the moved
  windows' new frames come as live frames (B11) once they redraw.
- **B6** A drag let go near where it started, on its own tile, is a click.
- **B7** The QML failing to load prints its errors and exits 1.
- **B8** Commands to sway and reads of it run in the order they were asked:
  a layout read after a move never replaces one read after a later move,
  and a click right after a drop reaches sway after the drop's move.
- **B9** A control-socket client that connects and says nothing doesn't
  freeze the grid: its line is read off the GUI thread.
- **B10** `quit` while an open is still being read waits for that read,
  then ends with exit 0 (no job outlives the window).
- **B11** While the grid is at rest (from the end of the open's zoom to
  the start of the close's), every window not framed yet gets its first
  frame, and a window that changes gets a new frame
  (`thumbsChanged`), at most every `BRIDGE_LIVE_FRAME_MS` (decisions/004),
  on hidden workspaces too; after close nothing is followed. Frames are
  scaled down to half the screen's width off the GUI thread, but for the
  focused workspace's windows, which the close may zoom back into.
- **B12** Each window's last frame is kept between opens (a window that's
  gone, dropped at the next open). When the window starts, every window on
  the grid's workspaces is copied once off the GUI thread, so the first
  open has a picture for each too.
- **B13** When Qt draws with OpenGL (and `GRIDVIEW_NO_GPU_FRAMES` is
  unset), frames come as GPU buffers (sys/capture B9) and become textures
  on the render thread without passing through memory (decisions/005): not
  scaled down, live up to every `BRIDGE_GPU_FRAME_MS`. The grid looks as it
  does with shm frames. An import that fails puts the next open back on
  shm. Qt's software renderer always gets shm.
- **B14** A frame whose shape isn't its window's in sway is cut to the
  window inside the empty borders sway copied around it (a client's own
  shadow, a popup past its edge; core/margin), in memory or on the render
  thread from a few rows and columns read back; a frame of the window's
  shape is shown whole.

- **B15** At each open the colours are read again from huewire's scheme,
  `$XDG_CACHE_HOME/huewire/scheme.json` (else `~/.cache`'s; a pair's dark
  side): `accentColor` its `accent`, `cardColor` `surface2`, `textColor`
  `fg`, `captionColor` `surface0`. With no file, or a role missing, the
  built-in colour: `#3daee9`, `#2a2a33`, `#dcd7ba`, `#1f1f29`.
- **B16** The capture connection is kept between opens, and sway may have
  dropped it meanwhile (sys/capture B10). An open that finds it broken
  makes it again at once, and still gets its frames
  (tests/gui/stale.sh).
- **B17** `slide <n>` from the control socket (decisions/006), with the
  grid closed: sway's tree and the frames of both workspaces' windows are
  read off the GUI thread as for an open; the overlay is shown on the
  focused output without taking the keyboard, `shown` staying false (the
  zoom's start: the focused tile covers the desktop); on its first frame
  sway is sent the switch and `sliding` goes true with `slideFrom` and
  `slideTo` the two tiles' indexes. QML pans and calls `slideDone()`;
  the overlay hides. A `slide` while sliding sends its switch at once and
  moves `slideTo`; one while the read is on only moves the target. A
  `slide` with a step (`go`) while sliding goes that step from the slide's
  target (core/grid's neighbour), not from sway's: presses add up. Plain
  switch, no overlay: with the grid open, `--animation-ms 0`, another
  output than `--allowed-output`, a focused or target workspace outside
  the grid, or the target already focused. tests/gui/slide.sh.

## Rules here
- Convert and forward: an `if` that decides goes in core/ (APP-5).
- Nothing that can block runs on the GUI thread.
