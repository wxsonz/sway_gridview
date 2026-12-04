# CONTRACT: core/spread/

## Job
Say where each window of a workspace sits inside its tile.

## Owns
Only the `t_tile_layout` the caller passes in.

## Publishes
- `spread_tile(&tree, workspace, &look, &drag, &layout)`: the windows of one
  workspace as a miniature of the screen (`look.tile_w` x `look.tile_h`,
  inset by `padding_px`, room for an icon under it); stacked windows spread
  out. Tile-local px.
- `spread_layout(&input, &output)`: the spread on its own, for any set of
  rectangles (the drag in v1 adds the slot of the window being dragged)
- `t_tile_layout`: per window, its index in `tree.windows`, `screen` (where
  it is on the focused output, output-local px: the start of the zoom),
  `real` (where it is in the miniature) and `slot` (where it goes); `stacks`, the outline of
  each spread-out stack; `mini`, the miniature's scale and offset

## Uses
`core/types.h`, the C maths library.

## Behaviours (one test each)
- **B1** When windows don't overlap, then every slot is the window's real
  place in the miniature, and there are no stacks.
- **B2** Windows overlapping by 10 % or more of the smaller one (directly or
  through others) are one stack; touching edges are not.
- **B3** A stack's windows sit side by side in rows inside the area the
  stack covers, with `gap_px` between them and `icon_px / 2` under each row,
  in reading order of their centres (rows top to bottom, then left to
  right), each as big as its slot allows but never bigger than it was.
- **B4** A partly filled last row is centred.
- **B5** Stacks whose areas overlap by 5 % are merged into one.
- **B6** Windows of other workspaces are left out; a window on another
  output is placed by where it is on its own output.
- **B7** The column count is the one that gives the biggest windows.
- **B8** A dragged window (`drag`, or `NULL` for none) is laid out in the
  tile it is over, at its real place there, as if it were already one of
  that workspace's windows; its own tile lays out without it. Over its own
  tile, or over none, it is where it was.

## Source
The algorithm is `layout` and `spreadStack` of kde_simplegrid's
ScreenView.qml, unchanged.
