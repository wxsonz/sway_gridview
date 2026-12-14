# Fields more than one folder reads (FLOW-9)

All in `core/types.h`. px = layout px (sway's logical coordinates).

| Field | Type | Unit | Writer | Readers | Meaning |
|---|---|---|---|---|---|
| `t_tree.outputs[GV_OUTPUT_CAP]` | `t_output` | - | core/swaytext | core/spread, cli, gui/bridge | outputs in sway's order, `__i3` left out |
| `t_tree.output_count`, `outputs_dropped` | `int32_t` | - | core/swaytext | same | kept; past the cap (FLOW-3) |
| `t_tree.windows[GV_WINDOW_CAP]` | `t_window` | - | core/swaytext | core/spread, cli, gui/bridge | windows of numbered workspaces |
| `t_tree.window_count`, `windows_dropped` | `int32_t` | - | core/swaytext | same | kept; past the cap or on a dropped output |
| `t_tree.focused_output` | `int32_t` | index | core/swaytext | core/spread, cli, gui/bridge | first of root's `focus`; -1 none |
| `t_tree.focused_workspace` | `int32_t` | number | core/swaytext | cli, gui/bridge | that output's current workspace; 0 when named |
| `t_output.name` | `char[]` | - | core/swaytext | cli, gui/bridge, core/settings | `eDP-2`; matches `QScreen::name()` |
| `t_output.rect` | `t_rect` | px | core/swaytext | core/spread, cli, gui/bridge | the whole output |
| `t_output.area` | `t_rect` | px | core/swaytext | cli, gui/bridge | what bars leave free (its workspaces' rect) |
| `t_output.current_workspace` | `int32_t` | number | core/swaytext | core/swaytext | 0 when it's a named one |
| `t_output.current_name` | `char[]` | - | core/swaytext | gui/bridge | its current workspace's name, named or not |
| `t_window.con_id` | `int64_t` | - | core/swaytext | cli, gui/bridge | sway's container id |
| `t_window.workspace` | `int32_t` | number | core/swaytext | core/spread, gui/bridge | 1.. |
| `t_window.output` | `int32_t` | index | core/swaytext | core/spread | its workspace's output |
| `t_window.rect` | `t_rect` | px | core/swaytext | core/spread | content: `rect` moved by `window_rect` |
| `t_window.order` | `int32_t` | - | core/swaytext | gui/bridge | per workspace, tiled then floating; higher on top |
| `t_window.is_floating`, `is_focused`, `is_visible` | `bool` | - | core/swaytext | gui/bridge | as sway says |
| `t_window.app_id`, `title` | `char[]` | - | core/swaytext | cli, gui/bridge | app_id, else Xwayland class |
| `t_window.toplevel_id` | `char[]` | - | core/swaytext | sys/capture (via cli, gui/bridge) | `foreign_toplevel_identifier` |
| `t_settings.*` | `int32_t`, `char[]` | ms for `animation_ms` | core/settings | everyone | the flags; `count <= columns * rows` |
| `t_settings.opacities[GV_OPACITY_CAP]`, `opacity_count` | `t_app_opacity` | percent, 1-100 | core/settings | gui/bridge (through `settings_opacity`) | one per app id, the last `--window-opacity` for it |

Invariants: `window_count <= GV_WINDOW_CAP`, `output_count <= GV_OUTPUT_CAP`,
every `t_window.output < output_count`; `settings.count <= columns * rows
<= GV_TILE_CAP`.
