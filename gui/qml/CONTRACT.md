# CONTRACT: gui/qml/

## Job
Draw the grid and its motion, and pass clicks and keys to the bridge.

## Owns
The look: colours, radii, opacity, easing, the animation itself.

## Publishes
`Main.qml` (the root of the overlay; needs the `grid` property, see
gui/bridge/CONTRACT.md), `Tile.qml` (one workspace's tile) and
`WindowThumb.qml` (one window in a tile), `SoftShadow.qml` (a shadow drawn
by `gui/shaders/shadow.frag`); `gui/shaders/gloss.frag` is kde_simplegrid's,
`gui/shaders/reveal.frag` (a window's first frame appearing) and
`gui/shaders/seethrough.frag` (a see-through window) are ours.

## Uses
The bridge's `grid` properties and calls; `image://thumb`, `image://icon`.

## Behaviours (PROOF-10: the human looks at these)
- **B1** Open: the focused workspace's tile starts exactly over the desktop
  and zooms out (ease in-out, `animationMs`); the other tiles pop in one
  after another outward from it; stacks fan out of their pile. Every
  window shows its picture from the start (the bridge's kept frames); one
  that has none yet (opened since the last grid) is empty, its icon aside,
  until its frame comes after the zoom, then fades in overexposed, settling
  as its dots dither in (`gui/shaders/reveal.frag`). The software renderer
  shows it at once.
- **B2** Close: the same backwards, into the chosen tile.
- **B3** A tab hidden behind another fades in, since it isn't on the desktop.
- **B4** Keys: Esc closes; arrows move the selection; Enter or Space goes
  there; two digits pick row then column; the first digit waits 1.5 s.
- **B5** Hovering a tile selects it; a click on a window focuses it, on a
  tile goes there, outside every tile closes.
- **B6** Dragging a window: it follows the pointer, its tile closes the gap,
  the tile under it shows where it would land (core/spread B8) and the
  window shrinks to that size; let go there, it moves (sway re-tiles) and
  glides into its new place. A sticky window can't land anywhere; let go
  over its own tile or nowhere, it glides back.
- **B7** Dragging a tile by its empty space carries a shrunken copy; let go
  over another tile, all its windows (sticky ones aside) move there.
- **B8** Hovering a tile tilts it toward the pointer in 3D (7 degrees at
  most), lifts it with a deeper shadow and lights it with a dithered gloss
  under the pointer; the hovered window lifts a little, comes to the front
  and shows its title. Nothing tilts or lifts during a drag. One hover for
  the whole grid (Main's pointerArea); shaders need a GPU (the software
  renderer in the tests leaves shadows and gloss out).
- **B9** Slide (the bridge's B17): the tiles at the zoom's start, every
  workspace at full size; the camera goes from the old tile to the new on
  a critically damped spring (as KWin's slide), within 1.5 px of a
  desktop's width at 0.75 times `animationMs` (150 ms by default), so both
  desktops move together with the grid's spacing between them. A new
  target mid-way keeps the camera's speed and bends toward it. Nothing
  takes clicks or keys meanwhile.
- **B10** The background is clear (the bridge's B18): the output's own
  wallpaper shows between the tiles, through each tile's tint, and around
  the desktops while they slide; nothing of the grid paints over it.
- **B11** A window whose `opacity` is under 1 (core/settings'
  `--window-opacity`) is drawn that see-through (`gui/shaders/
  seethrough.frag`; sway's copy is the window over black, so this is how
  it looks on the desktop), its reveal too, with no shadow under it; at
  the slide's start it matches the desktop. Needs a GPU, as the other
  shaders (tests/gui/gpu.sh).

## Rules here
- Layout, look, animation, input and timers only (APP-3). A decision goes in
  core/ through the bridge.
- `make lint` (qmllint) has no warnings.
