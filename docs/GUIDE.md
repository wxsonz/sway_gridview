# sway_gridview

[![check](https://github.com/wxsonz/sway_gridview/actions/workflows/check.yml/badge.svg)](https://github.com/wxsonz/sway_gridview/actions/workflows/check.yml)

`gridview` is a workspace grid overview for [sway](https://swaywm.org), in
the spirit of KDE Plasma's desktop grid. Press a key and the screen zooms
out to a grid of your workspaces (5x5 by default, numbered row by row),
each one a live miniature with its windows spread out so you can see and
pick them all.

- click a window to focus it, click a workspace to go there; Esc or a click
  outside closes the grid
- arrows and Enter, or two digits for row then column (`23` = row 2,
  column 3)
- drag a window onto another workspace to move it there; drag a workspace by
  its empty space to move all of its windows
- hover a workspace and it tilts toward the pointer under a soft gloss; the
  window under the pointer lifts and shows its title
- `gridview go left` / `gridview move left` switch workspaces across the
  grid from a key binding, stopping at the edges; with the
  window running, `go` and `switch` slide there as KDE's desktops do: both
  workspaces move together with their windows, live up to the key press

## Install
Needs sway 1.11 or newer (for window capture), Qt 6.5+ with Qt Quick and
Qt Shader Tools, [LayerShellQt](https://invent.kde.org/plasma/layer-shell-qt),
GBM, libdrm and EGL (window pictures stay on the GPU where they can), cmake
and a C17/C++17 compiler. On Arch:
```sh
pacman -S --needed sway qt6-declarative qt6-shadertools qt6-wayland layer-shell-qt mesa libdrm libglvnd cmake
make install            # gridview and gridview-window into ~/.local/bin
```

## Set up
In `~/.config/sway/config`:
```
exec ~/.local/bin/gridview-window
# --no-repeat: sway repeats a held binding, and a repeat would close it again
bindsym --no-repeat $mod+Tab exec ~/.local/bin/gridview toggle

# optional: move around the grid, and take the focused window along
bindsym $mod+Ctrl+Left exec ~/.local/bin/gridview go left
bindsym $mod+Ctrl+Shift+Left exec ~/.local/bin/gridview move left
# ... the same for right, up, down
```
`gridview-window` stays running so the grid opens at once; `gridview
toggle` starts it if it isn't. Flags, given to both:

| flag | default | |
|---|---|---|
| `--columns N`, `--rows N` | 5, 5 | the grid's size |
| `--count N` | columns x rows | how many workspaces it shows |
| `--allowed-output NAME` | any | open the grid only on this output |
| `--animation-ms N` | 200 | zoom time; 0 for none |
| `--window-opacity APP=PERCENT` | 100 | how see-through an app draws itself, e.g. `com.mitchellh.ghostty=95` for ghostty's `background-opacity = 0.95`; give it once per app |

sway copies every window onto black, so a see-through window (a terminal
with a translucent background) would show solid in the grid and the slide.
`--window-opacity` tells gridview how see-through that app is, and the
grid draws its windows so again: the app's id is sway's `app_id`
(`swaymsg -t get_tree`), or an Xwayland window's class. A whole window is
made that see-through, its text too, so keep it at the app's own value.

The grid and the slide are see-through: your wallpaper shows behind them,
live if it moves (a video, an animated background on the layer-shell
background layer). While either is up, sway shows an empty workspace named
`gridview` under it, so your bar may show that name for a moment; a window
that opens meanwhile comes back with you.

`gridview where` prints `row R col C` of the current workspace, for a status
bar. After every switch `gridview` sends `SIGUSR1` to a process named
`sway-status`, so a bar script that waits on that signal can redraw at once.

## Commands
```
gridview toggle|open|close|quit           the grid window
gridview go|move left|right|up|down       neighbouring workspace (move: take
                                          the focused window along)
gridview where                            "row R col C" of the current one
gridview switch <workspace>               go to a workspace
gridview focus <con_id>                   focus a window
gridview move <con_id> <workspace>        move a window
gridview move-tile <from> <to>            move every window of a workspace
gridview layout [--json]                  the grid as it will be drawn
gridview capture <con_id> <file.ppm>      one captured frame of a window
```
`GRIDVIEW_TRACE=1 gridview-window` prints how long each open and slide
takes. The slide takes 0.75 times `--animation-ms` (150 ms by default); `--animation-ms 0` turns
it off with the zoom.

## Develop
`make check` builds with gcc and clang, runs every test (also under ASan and
UBSan) and lints the QML. The tests start their own headless sway in a
temporary home, so they never touch your session; a virtual pointer drives
the drag tests.

- `core/` plain C with no I/O: the grid, the window spread, sway's JSON and
  commands, the empty borders cut off a window's frame
- `sys/` the edges: sway's socket, window capture, the window's control
  socket, notifications
- `cli/` `gridview`, the command; every action goes through it
- `gui/` `gridview-window`: a thin C++ bridge and the QML look (with two
  shaders)
- `tests/` one folder per folder above

Each folder has a `CONTRACT.md` that says what it promises.

## License
[MIT](../LICENSE)
