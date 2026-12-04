# CONTRACT: gui/qml/

## Job
Draw the grid and its motion, and pass clicks and keys to the bridge.

## Owns
The look: colours, radii, opacity, easing, the animation itself.

## Publishes
`Main.qml` (the root of the overlay; needs the `grid` property, see
gui/bridge/CONTRACT.md) and `Tile.qml` (one workspace's tile).

## Uses
The bridge's `grid` properties and calls; `image://thumb`, `image://icon`.

## Behaviours (PROOF-10: the human looks at these)
- **B1** Open: the focused workspace's tile starts exactly over the desktop
  and zooms out (ease in-out, `animationMs`); the other tiles pop in one
  after another outward from it; stacks fan out of their pile.
- **B2** Close: the same backwards, into the chosen tile.
- **B3** A tab hidden behind another fades in, since it isn't on the desktop.
- **B4** Keys: Esc closes; arrows move the selection; Enter or Space goes
  there; two digits pick row then column; the first digit waits 1.5 s.
- **B5** Hovering a tile selects it; a click on a window focuses it, on a
  tile goes there, outside every tile closes.

## Rules here
- Layout, look, animation, input and timers only (APP-3). A decision goes in
  core/ through the bridge.
- `make lint` (qmllint) has no warnings.
