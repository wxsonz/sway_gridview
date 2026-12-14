# CONTRACT: core/swaytext/

## Job
Translate between sway's text (IPC JSON, its commands) and our structs.

## Owns
Only the structs and buffers the caller passes in.

## Publishes
- `swaytext_tree(json, &tree) -> t_err`: a `get_tree` reply into `t_tree`.
  `json` is the caller's `t_json` with `text`, `len`, `tokens` and `cap` set
- `swaytext_reply(json) -> t_err`: `ERR_OK` when every result of a
  `RUN_COMMAND` reply has `"success": true`, else `ERR_REFUSED`
- `swaytext_switch(workspace, out, cap)`, `swaytext_focus(con_id, out, cap)`,
  `swaytext_move(con_id, workspace, out, cap)`: the command text, e.g.
  `workspace number 3`, `[con_id=12] focus`,
  `[con_id=12] move container to workspace number 3`
- `swaytext_take(workspace, out, cap)`: the focused window to `workspace`,
  followed there (`move container to workspace number 7; workspace number
  7`)
- `swaytext_move_tile(&tree, from, to, out, cap)`: every window of
  workspace `from` (sticky ones stay) to `to`, as one `; `-joined line
- `SWAYTEXT_HIDDEN` (`gridview`): the empty workspace sway shows while the
  grid or a slide is up, so the wallpaper shows through (decisions/007)
- `swaytext_hide(current, out, cap)`: `workspace gridview`;
  `ERR_NOT_FOUND` when `current` (a workspace's name) is it already
- `swaytext_reveal(workspace, name, out, cap)`: off the hidden workspace
  to `workspace` (a number), or with 0 to the one called `name`, taking
  along any window that opened there meanwhile:
  `[workspace="^gridview$"] move container to workspace number 3;
  workspace number 3`

## Uses
`lib/json`, `core/types.h`.

## Behaviours (one test each; tests/data/*.json are real headless replies)
- **B1** When `get_tree` has windows on several workspaces, then each window
  has its workspace number, its output, and its content rectangle
  (`rect` moved by `window_rect`), `app_id` (Xwayland: `class`), title and
  `foreign_toplevel_identifier`.
- **B2** Tiled windows come first in tree order, then floating ones; `order`
  counts up per workspace, so a higher one is drawn on top.
- **B3** The focused output is the first in the root's `focus` list; its
  `current_workspace` is `focused_workspace`, `current_name` its name
  (a named one's too); each output's `area` is its workspaces' rectangle
  (the part bars leave free).
- **B4** Windows in the scratchpad or on a workspace without a number are
  left out.
- **B5** When there are more windows or outputs than the caps, then the rest
  are dropped and counted in `windows_dropped` / `outputs_dropped`.
- **B6** When the text is not a sway tree, then `ERR_BAD_INPUT`; when it
  needs more tokens than `cap`, then `ERR_NO_SPACE`.
- B7-B9 were the background read from sway's config, gone with
  decisions/007.
- **B10** A reply with one `"success": false` gives `ERR_REFUSED`.
- **B11** A command that doesn't fit `cap` gives `ERR_NO_SPACE`.
- **B12** A window's `sticky` is read into `is_sticky`.
- **B13** `swaytext_move_tile` moves every window of one workspace, sticky
  ones left out, as one line of `; `-joined moves; nothing to move (or the
  same workspace) gives `ERR_NOT_FOUND`; too long for `cap`, `ERR_NO_SPACE`
  and an empty line.
- **B14** `swaytext_take(7)` moves the focused window to 7 and follows it.
- **B15** `is_visible` says whether the window shows when its workspace
  does, so it is true on a workspace not shown too (sway's own `visible` is
  false there); a window behind the front tab of a tabbed or stacked
  container (its `focus` list's first) is not visible.
- **B16** `swaytext_hide` from `3` gives `workspace gridview`; from
  `gridview` itself, `ERR_NOT_FOUND`.
- **B17** `swaytext_reveal(3, ...)` goes to `workspace number 3`; by name,
  `a "b\` becomes `workspace "a \"b\\"` (quotes and backslashes escaped);
  both move the hidden workspace's windows there first. sway still
  switches when that move finds nothing.
