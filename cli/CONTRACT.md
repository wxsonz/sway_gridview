# CONTRACT: cli/

## Job
`gridview`, the command: every action the grid can take (APP-4).

## Owns
Its own output. It changes sway only through `sys/swaystate`.

## Publishes: the commands
```
gridview toggle|open|close|quit [flags]   tell the window; toggle and open
                                            start it first if it isn't running
gridview layout [--json] [flags]          the grid of the focused output
gridview switch <workspace>               go to a workspace
gridview focus <con_id>                   focus a window (sway follows it)
gridview move <con_id> <workspace>        move a window to a workspace
gridview move-tile <from> <to>            move every window of a workspace
                                            (sticky ones stay)
gridview go left|right|up|down [flags]    the neighbouring workspace, held
                                            at the edges (sway-grid's go)
gridview move left|right|up|down [flags]  take the focused window there and
                                            follow it (sway-grid's move)
gridview where [flags]                    "row R col C" of the current one
gridview capture <con_id> <file.ppm>      one frame of a window, as the grid
                                            sees it (to debug, PROOF-5)
```
`flags` are core/settings' (`--columns`, `--rows`, `--count`,
`--animation-ms`, `--allowed-output`, `--window-opacity`). The window started by `toggle` or
`open` gets the same flags. The window is `$GRIDVIEW_WINDOW`, else
`gridview-window` next to this command, else on `PATH`.
`switch`, `focus`, `move`, `move-tile` and `go` then ping the bar
(`sys/notify`). `go` and `switch` hand the switch to the running window,
which slides there (`slide <workspace>`, decisions/006; `go` adds its step,
`slide <workspace> <dx> <dy>`, so a press during a slide steps from where
the slide is going) and pings the bar
itself; they return once it has the line. With no window running they
switch themselves; they never start one.

## Exit codes
0 done; 1 sway or the window said no, or I/O failed; 2 bad usage;
3 no sway (`SWAYSOCK`), or the window could not be started.

## `layout --json`
```json
{"output": "eDP-2", "screen": {"x": 0, "y": 0, "w": 2560, "h": 1440},
 "area": {"x": 0, "y": 0, "w": 2560, "h": 1415},
 "columns": 5, "rows": 5, "focus": 0, "windows_dropped": 0,
 "tiles": [{"workspace": 1, "rect": {"x": 9.6, ...}, "delay": 0,
   "windows": [{"con_id": 7, "app_id": "foot", "title": "~",
     "real": {...}, "slot": {...}}],
   "stacks": [{...}]}]}
```
`screen` and `area` are layout px; `tiles[].rect` is output-local; `real`
and `slot` are tile-local (core/spread). `focus` is the index of the focused
workspace's tile, -1 when it isn't in the grid. Plain `layout` prints one
line per tile: `tile <n> workspace <n> windows <n> stacks <n>`.

## Uses
core/settings, core/grid, core/spread, core/swaytext, sys/swaystate,
sys/ctl, sys/exec, sys/notify, sys/capture, core/margin.

## Behaviours (tests/cli/*.sh, against a headless sway)
- **B1** `layout --json` of a known tree gives its tiles and windows, and
  a tabbed workspace's windows as one stack.
- **B2** `switch 4` makes workspace 4 focused and records the bar ping.
- **B3** `focus <id>` of a window on another workspace makes it focused.
- **B4** `move <id> 6` puts the window on workspace 6.
- **B5** `capture <id> out.ppm` of a window on a hidden workspace writes a
  PPM of the window's size that isn't one flat colour; empty borders sway
  copied around it are cut off (core/margin).
- **B6** No `SWAYSOCK`: exit 3. A bad workspace or flag: exit 2.
- **B7** `toggle` with no window running records `spawn: <window> <flags>`.
- **B8** `move-tile 2 8` moves every window of workspace 2 to 8 and
  records the bar ping; `move-tile` of an empty workspace exits 1.
- **B9** From workspace 1, `go left` stays on 1 (the edge holds) and
  `go right` goes to 2, `where` saying `row 1 col 2`; `move down` takes
  the focused window to 7 and follows it; `go sideways` exits 2.
- **B10** With a window running, `go right` sends it `slide 2` and sway
  switches (tests/gui/slide.sh).
- **B11** `quit` returns once the window has stopped listening (3 s at
  most, then exit 1), so a `toggle` right after starts a new one instead of
  reaching the old one as it ends (tests/gui/control.sh).
