# CONTRACT: tests/lib/

## Job
Help tests check things without touching the human's session.

## Publishes
- `gvtest.h`: `GV_CHECK(cond, msg)`, `gv_near(a, b)`, `gv_skip(msg)` (exit
  77), `gv_done()`
- `hsway.sh`: `hsway_start` (a headless sway with HOME, every XDG folder and
  `GRIDVIEW_RECORD` in a new temp folder; `HSWAY_EXTRA` adds config lines;
  removed on exit), `hsway_window <app_id> <workspace>` (a foot window,
  titled and showing its app_id)

## Rules here
- A test never reaches the real sway, bar or audio-hud (PROOF-9):
  `hsway_start` unsets `SWAYSOCK` and `WAYLAND_DISPLAY` before it sets its own.
