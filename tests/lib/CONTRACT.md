# CONTRACT: tests/lib/

## Job
Help tests check things without touching the human's session.

## Publishes
- `gvtest.h`: `GV_CHECK(cond, msg)`, `gv_near(a, b)`, `gv_skip(msg)` (exit
  77), `gv_done()`
- `hsway.sh`: `hsway_start` (a headless sway with HOME, every XDG folder and
  `GRIDVIEW_RECORD` in a new temp folder; `HSWAY_EXTRA` adds config lines,
  `HSWAY_RENDERER` picks wlroots' renderer (pixman, else e.g. gles2);
  removed on exit), `hsway_window <app_id> <workspace> [command]` (a foot
  window, titled; it shows its app_id, or runs `command`, a shell line
  without single quotes); `hsway_toplevel <app_id>` (its
  `foreign_toplevel_identifier`)
- `capfollow` (built; `$CAPFOLLOW` in tests): `capfollow <toplevel_id> MS
  [later|gpu|stale]` follows one window through sys/capture for MS ms,
  asking again after each pump, and prints `frame W H shm|gpu` for every
  frame. `later`: not asked at watch; it pumps 500 ms first, then prints
  `asked` and asks. `gpu`: the GPU preferred (`capture_prefer_gpu`).
  `stale`: the connection left unread for MS ms, then the window watched
  and pumped once, printing `watch ok|io`, `pump ok|io` (not after `watch
  io`) and `frame W H` if one came (exit 0). Exit 0, 1 when the window gave no frame, 3 without a
  compositor that captures
- `capgpu` (built; `$CAPGPU`): `capgpu <toplevel_id> <render_node> MS`
  copies the window once in shm and prints `shm W H` and its colours, then
  follows it with the GPU preferred for MS ms and, for each frame, imports
  it through EGL (GBM on the render node), reads it back and prints `gpu W
  H` and its colours (`shm-frame W H` for a frame that came in shm). The
  colours: an 8x8 grid of samples, each `R,G,B`, on the same line. Exit 0,
  1 without a GPU frame, 3 without a compositor that captures
- `shadowed` (built; `$SHADOWED`): `shadowed APP_ID [L T R B]`, a window
  in solid `#c03020` that draws a see-through border of its own around
  itself (default 60 px left and top, as Zen's popup does; a client shadow
  all round otherwise), so its buffer is bigger than its window geometry
  (core/margin). Runs until closed
- `vpointer` (built; `$VPOINTER` in tests): a pointer through sway's
  virtual-pointer protocol, since the headless sway has no input devices:
  `vpointer move X Y press wait MS glide X Y STEPS release ...`
  (output-layout px of a 1920x1080 layout). Its protocol's XML is kept here
  (`wlr-virtual-pointer-unstable-v1.xml`, wlroots' MIT licence in it).

## Rules here
- A test never reaches the real sway, bar or audio-hud (PROOF-9):
  `hsway_start` unsets `SWAYSOCK` and `WAYLAND_DISPLAY` before it sets its own.
