# CONTRACT: core/settings/

## Job
Turn the grid's command-line flags into a `t_settings`.

## Owns
Only the `t_settings` the caller passes in.

## Publishes
- `settings_default(&s)`: 5 columns, 5 rows, 25 tiles, 200 ms, any output
  (the same 5x5 as `~/.local/bin/sway-grid` and KDE's grid)
- `settings_take(&s, argc, argv, at) -> int`: reads the flag at `argv[at]`
  and its value. Returns the number of arguments used (2), 0 when `argv[at]`
  is not a settings flag, -1 when its value is missing or out of range
- `settings_finish(&s) -> t_err`: `count` 0 becomes `columns * rows`;
  `ERR_BAD_INPUT` when `count` is more than that
- `settings_allows(&s, output) -> bool`: may the grid open while `output`
  has focus
- `settings_opacity(&s, app_id) -> int32_t`: how opaque that app draws
  itself, in percent; 100 when no `--window-opacity` names it
- Flags: `--columns N` (1-9), `--rows N` (1-9), `--count N` (1-81),
  `--animation-ms N` (0-5000; 0 = no animation), `--allowed-output NAME`
  (empty = any), `--window-opacity APP=PERCENT` (1-100; given again for
  another app, up to `GV_OPACITY_CAP` apps; `APP` is sway's `app_id`, or
  an Xwayland window's class)

## Uses
`core/types.h`.

## Behaviours (one test each)
- **B1** When no flag is given, then the defaults above.
- **B2** When each flag is given with a good value, then that field changes
  and `settings_take` returns 2.
- **B3** When a value is missing, not a whole number, or out of range,
  then `settings_take` returns -1 and nothing changes.
- **B4** When `argv[at]` is something else (`--json`, `toggle`), then 0.
- **B5** When `count` is more than `columns * rows`, then `settings_finish`
  gives `ERR_BAD_INPUT`; when it is 0, it becomes `columns * rows`.
- **B6** When `allowed_output` is empty, every output is allowed; else only
  that name.
- **B7** When an output name is longer than `GV_NAME_CAP - 1`, then -1.
- **B8** `--window-opacity a.b=95` makes `settings_opacity(&s, "a.b")` 95
  and any other app 100; the same app again replaces its percent; an app
  id with `=` in it splits at the last one.
- **B9** `--window-opacity` without `=`, with an empty app, a percent out
  of 1-100, an app id too long, or a new app past `GV_OPACITY_CAP`: -1, and
  nothing changes.
