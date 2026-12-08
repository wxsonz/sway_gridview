# CONTRACT: core/grid/

## Job
Place one tile per workspace on the focused output, and say which tile the
keys pick.

## Owns
Only the `t_grid` and the pending row the caller passes in.

## Publishes
- `grid_place(&input, &grid)`: tile rectangles in output-local px. Every
  tile has the output's aspect ratio (so the zoom from full screen to a tile
  is uniform), tiles sit `spacing_px` apart, and the grid is centred in the
  free `area` (the part bars leave). Tile `i` is workspace `i + 1`, row by
  row, like `~/.local/bin/sway-grid`.
- `grid.delay[i]`: 0..0.45, the share of the open animation tile `i` waits,
  growing with its distance from the focused tile (the ripple)
- `grid_slides(count, from, to) -> bool`: a switch between these
  workspaces slides (decisions/006)
- `grid_neighbour(columns, rows, workspace, dx, dy) -> workspace`: the
  workspace `go`/`move` goes to; held at the edges
- `grid_step(&grid, from, dx, dy) -> index`: the tile an arrow key moves to;
  `from` -1 starts at the focused tile; no wrapping
- `grid_digit(&grid, &pending_row, digit, &index) -> t_pick`: two digits,
  row then column (`11` top-left, `23` row 2 column 3)

## Uses
`core/types.h`, the C maths library.

## Behaviours (one test each)
- **B1** When 5x5 tiles go on a 1920x1080 output with no bars and 16 px
  spacing, then each tile is 16:9, at least 16 px apart and from the edges,
  and the grid is centred.
- **B2** When a bar takes part of the output, then the grid stays inside
  `area`.
- **B3** The focused tile has delay 0, the farthest 0.45, and nearer tiles
  never wait longer than farther ones.
- **B4** `grid_step` moves one tile, stops at the edges and at the last
  tile, and starts from the focused tile when `from` is -1.
- **B5** A first digit that names a row gives `PICK_ROW` and the row's first
  tile; the second gives `PICK_TILE` and that tile, clearing the row.
- **B6** A digit past the rows, the columns, or the tile count gives
  `PICK_NONE` (a second digit also clears the row); 0 is never a pick.
- **B7** When `count` is less than `columns * rows`, the missing tiles are
  never placed or picked.
- **B8** `grid_neighbour` gives the neighbouring workspace, held at the
  edges (left of 1 is 1, up from 2 is 2 on 5x5: no wrapping); a workspace
  outside the grid counts as 1.
- **B9** `grid_slides` is true only for two different workspaces both in
  1..count.
