# CONTRACT: tests/lib/

## Job
Help tests check things without touching the human's session.

## Publishes
- `gvtest.h`: `GV_CHECK(cond, msg)`, `gv_near(a, b)`, `gv_skip(msg)` (exit
  77), `gv_done()`
- `hsway.sh`: `hsway_start` (a headless sway with HOME, every XDG folder and
  `GRIDVIEW_RECORD` in a new temp folder; `HSWAY_EXTRA` adds config lines,
  `HSWAY_RENDERER` picks wlroots' renderer (pixman, else e.g. gles2);
  removed on exit), `hsway_window <app_id> <workspace>` (a foot window,
  titled and showing its app_id)
- `vpointer` (built; `$VPOINTER` in tests): a pointer through sway's
  virtual-pointer protocol, since the headless sway has no input devices:
  `vpointer move X Y press wait MS glide X Y STEPS release ...`
  (output-layout px of a 1920x1080 layout). Its protocol's XML is kept here
  (`wlr-virtual-pointer-unstable-v1.xml`, wlroots' MIT licence in it).

## Rules here
- A test never reaches the real sway, bar or audio-hud (PROOF-9):
  `hsway_start` unsets `SWAYSOCK` and `WAYLAND_DISPLAY` before it sets its own.
