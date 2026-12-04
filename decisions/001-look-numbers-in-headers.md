# 001 Look numbers live in two headers, not a data table

Status: accepted
Date: 2026-12-04

## Context
The grid's spacing, the miniature's padding, the gap between spread windows
and the icon size decide the layout, so the command (`layout --json`) and the
window must use the same ones.

## Choice
`GRID_SPACING_PX` in `core/grid/grid.h`; `SPREAD_PADDING_PX`,
`SPREAD_GAP_PX`, `SPREAD_ICON_PX` in `core/spread/spread.h`. The window reads
them through the bridge. Breaks FLOW-4 (tunables in data tables).

## Why
Four numbers, copied from kde_simplegrid's Kirigami sizes, that nobody tunes
per run. A CSV and its loader would be more code than the numbers. Move them
to `data/` the day a fifth appears or someone wants to tune them.
