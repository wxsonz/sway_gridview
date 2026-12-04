# sway_gridview
`gridview`: a workspace grid overview for sway, the equivalent of `~/_dot/kde_simplegrid`: the
focused output zooms out to a 5x5 grid of workspaces (1-25, row by row, the
same grid as `~/.local/bin/sway-grid`), each tile a live miniature with its
stacked windows spread out.

Run: `gridview toggle` (starts the resident window, `gridview-window`,
the first time)
Check everything: `make check`
Layout:
- `lib/json/` JSON text into tokens
- `core/` pure C: `settings` (flags), `swaytext` (sway's JSON, config and
  commands), `grid` (tiles, ripple, keys), `spread` (windows in a tile)
- `sys/` the edges: `swayipc` (the socket), `swaystate` (state and commands
  in our types), `capture` (window frames), `ctl` (the window's socket),
  `notify` (bar and audio-hud pings), `exec` (every process, recorded in tests)
- `cli/` `gridview`, the command: every action (APP-4)
- `gui/` `gridview-window`: `bridge/` (C++), `qml/` (the look)
- `tests/` one folder per folder above; `tests/lib/hsway.sh` runs a headless
  sway so no test touches your session

## Use
Needs sway 1.11 or newer (window capture), Qt 6.5+, LayerShellQt.
```sh
make install            # gridview and gridview-window into ~/.local/bin
```
Then in `~/.config/sway/config`, the same key as KDE:
```
exec gridview-window --allowed-output eDP-2
bindsym $mod+Tab exec gridview toggle
```
`--allowed-output` is optional (KDE's `AllowedScreen`; without it the grid
opens on any output). Other flags: `--columns`, `--rows`, `--count`,
`--animation-ms` (default 300, KDE's at default speed; 0 = none).

In the grid: click a window to focus it, click a tile to go there, click
outside or Esc to close; arrows and Enter; two digits for row then column
(`11` top-left, `23` row 2 column 3). After a switch, `sway-status` gets
USR1 (as `sway-grid` does), and audio-hud hears when the grid shows.

## Debug
- `gridview layout --json`: the grid exactly as the window will draw it
- `gridview capture <con_id> out.ppm`: one frame of a window, as captured
- `GRIDVIEW_TRACE=1 gridview-window`: how long each open takes

## License
[MIT](LICENSE)
