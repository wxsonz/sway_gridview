# 006 A switch slides, drawn by the resident window

Status: accepted (the owner's choice, 2026-12-09)
Date: 2026-12-09

## Context
KDE slides from one desktop to the next: both move together, with their
live windows, the moment the key is pressed. sway switches at once and has
no animation. A bar overlay that slid a screenshot was tried first
(`~/_dot/sway/bar`, 2026-12-09): sway reports a switch only after the new
desktop is drawn, so it flashed, and it couldn't show a desktop that isn't
on screen, only old pictures of it. The owner: "doesn't feel like KDE".

## Choice
`gridview go` and `gridview switch` hand the switch to the running window
(`slide <workspace>` on the control socket). The window reads sway and the
frames of both workspaces' windows (as an open does, B1), shows itself at
the zoom's start, where the focused tile exactly covers the desktop, and only
then sends sway the switch, behind itself. The camera then goes from the
old tile to the new one at that full size, on two critically damped
springs in a row (eased in and out, settled in the animation's 200 ms), and the window hides. A `slide` during a slide sends its
switch at once and the spring bends toward the new tile, keeping its
speed, but never faster than one press peaks at (a run of presses
piled up speed and whipped across: "too fast when im wasd spam"); `go` steps from the slide's target, not sway's, so a press while
the slide is still being read isn't lost (the owner: "it just lock me in
place … wasd spam"). With no window running, or `--animation-ms 0`, the
CLI switches as before.

## Why
The window already has everything: frames of windows on hidden workspaces
(ext-image-copy-capture), a resident overlay (002), and tiles that at
progress 0 are the desktops at full size with the grid's spacing between
them, as KDE's gap between desktops. Switching behind the overlay is what
makes it flash-free.

## Cost
- A key press waits for the read and the first frames before anything
  moves: about 50 ms headless (002's open), not yet measured on the GPU.
  `GRIDVIEW_TRACE` prints it.
- `go` and `switch` return once the window has the line; sway switches a
  moment later.
- sway's borders vanish while it slides (frames are the windows alone), as
  at the start of the zoom.
