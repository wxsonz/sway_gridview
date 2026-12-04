# CONTRACT: gui/bridge/

## Job
Hand the core's and sys' results to QML, and QML's clicks and keys back.

## Owns
The window (a layer-shell overlay), the control socket's listener, and the
last open's state: the tree, the tiles model, the thumbnails.

## Publishes (to QML, as the `grid` property of Main.qml)
- Properties: `shown` (the open/close animation's target), `columns`,
  `rows`, `count`, `focusIndex`, `selectedIndex` (writable), `animationMs`,
  `screenWidth`, `screenHeight`, `areaX`, `areaY`, `tiles`, `bgColor`,
  `bgImage`, `bgMode`, `spacing`, `padding`, `iconSize`
- `tiles[i]`: `{workspace, x, y, w, h, delay, windows: [{conId, appId, title,
  order, visible, thumb, screen, slot}], stacks: [rect]}`; `screen` is
  output-local px, `slot` and `stacks` tile-local (core/spread)
- `switchTo(index)`, `focusWindow(index, conId)`, `close()`,
  `step(dx, dy)`, `digit(n) -> bool` (true: a row is waiting),
  `forgetDigit()`, `activateSelected()`
- Image providers: `image://thumb/<conId>?<generation>` (the captured frame),
  `image://icon/<appId>` (the icon theme's icon for the app)
- `gridview-window [flags]`: the flags of core/settings; exit 2 on a bad
  one, 3 when another window already listens

## Uses
core/settings, core/grid, core/spread, core/swaytext, sys/swaystate,
sys/ctl, sys/notify, sys/capture.

## Behaviours (PROOF-10: the open/close feel is the human's check)
- **B1** `open`: sway's tree, background and window frames are read off the
  GUI thread; then the overlay is shown on the focused output and `shown`
  goes true on the next frame. Not when `--allowed-output` names another
  output.
- **B2** `close`: `shown` goes false; the overlay hides after
  `animationMs`. audio-hud hears `grid=1` on open and `grid=0` on close.
- **B3** `switchTo` and `focusWindow` send sway the command off the GUI
  thread, ping the bar, and close with the zoom into that tile.
- **B4** `toggle` while opening or closing is ignored; `quit` ends.

## Rules here
- Convert and forward: an `if` that decides goes in core/ (APP-5).
- Nothing that can block runs on the GUI thread.
