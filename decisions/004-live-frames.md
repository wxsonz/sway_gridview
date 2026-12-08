# 004 Frames stay live while the grid is open

Status: accepted (the owner's choice, 2026-12-05)
Date: 2026-12-05

## Context
Each window was copied once per open (003), so a playing video or a
running build stood still in its tile. ext-image-copy-capture keeps a
session per window: after a frame is ready the client may ask for the next,
and the compositor answers only once the window has changed. Measured
2026-12-05 (headless sway 1.12, pixman, a scratch client asking again at
once): a foot window redrawing 10 times a second gave 20 frames in 2 s on
the shown workspace and 21 on a hidden one; a still window gave its first
frame and no more. A resize resends the buffer constraints and fails the
frame in flight (`buffer_constraints`).

## Choice
`sys/capture` keeps one session per window from open to close
(`capture_watch`), hands over the frames that arrived (`capture_pump`), and
asks each window for its next frame (`capture_ask`). The bridge pumps and
asks every `BRIDGE_LIVE_FRAME_MS` (100 ms) on its worker, so a window gives
at most 10 frames a second, and a still one none. Only while the grid
is at rest: not during the open's or the close's zoom (see Cost). Every frame gets a
new shm buffer that the QImage owns, as in 003: no copy, and nothing the GUI
still shows is overwritten. Still shm, no dmabuf.

## Why
The compositor already says when a window changed, so polling costs nothing
for still windows and the rate cap bounds the busy ones. A new buffer per
frame costs a memfd and its page faults, about what a copy into a reused
buffer would; it keeps the frame's lifetime as simple as before. The
re-capture after a move (150 ms later) goes: a moved window redraws at its
new size, and that change comes as a frame.

## Cost
Measured 2026-12-05 (Ryzen 9 7940HX; headless sway, pixman; Qt software
renderer; 4 foot windows each filling a 1920x1080 output; CPU from
/proc/<pid>/stat over 5 s with the grid at rest): all still, the window
2 ms CPU/s and sway 0, no live frames; all redrawing 10 times a second
(about 48 frames/s in all), the window 118 ms CPU/s (about 2.4 ms a frame)
and sway 264 ms CPU/s (about 5.5 ms a frame: it renders each copy). Not
measured on the real GPU renderer, where every copy is a read back from
the GPU.

Measured 2026-12-05 on the owner's laptop (sway 1.12, NVIDIA RTX 4060
laptop, 2560x1440 at 240 Hz, 15 windows; QSG_RENDER_TIMING): Qt drew each
frame in 0-5 ms either way, but the frames that waited on sway (`swap` over
12 ms, up to 75) were 68 of 276 with live frames during the zoom against 5
of 314 without. Each copy is a GPU read back that holds sway's frame up, so
live frames wait for the zoom to end and stop when the close starts.

The open waited for every window's first frame (about 250 ms for the
owner's 15 at 1440p) before the zoom could start. Now only the focused
workspace's windows are asked at once (`capture_watch`'s `now_count`, the
zoom starts on them); the rest are asked when the zoom ends and come in
with gui/shaders/reveal.frag's dithered ripple (gui/qml B1). The zoom
itself went from 300 to 200 ms.

Tiles empty during the zoom broke the picture, so each window's last frame
is now kept between opens, and every window is copied once when the
window starts (gui/bridge B12): the zoom shows them all, the fresh frames
replace them after it, and only a window opened since the last grid fades
in late (overexposed and dithered, no longer a ripple). Live frames are
scaled to half the screen's width on the worker (the focused workspace's
stay full, the close zooms back into them) and come at most 10 a second,
not 30: 15 full-size textures re-made 30 times a second, each a read back
that holds sway's frame up, was the lag seen at rest. Kept frames cost
about 4 MB a window while the grid is closed.
