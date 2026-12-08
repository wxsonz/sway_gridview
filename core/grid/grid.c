/* core/grid/grid.c: where each workspace's tile goes, how long it waits in
** the ripple, and which tile arrows and digits pick. Ported from
** kde_simplegrid's ScreenView.qml. core/grid/CONTRACT.md */
#include "core/grid/grid.h"

#include <assert.h>
#include <math.h>

#define GRID_RIPPLE_SHARE 0.45

void	grid_place(const t_grid_input *in, t_grid *grid)
{
	double	cell_w;
	double	cell_h;
	double	gap;

	assert(in->count <= in->columns * in->rows && in->count <= GV_TILE_CAP
		&& "settings_finish checks the count");
	grid->columns = in->columns;
	grid->rows = in->rows;
	grid->count = in->count;
	grid->focus = in->focus >= 0 && in->focus < in->count ? in->focus : 0;
	gap = in->spacing_px;
	/* 1. the biggest uniform scale of the output that fits, gap around */
	grid->scale = fmin((in->area.w - gap * (in->columns + 1))
			/ (in->columns * in->screen_w),
			(in->area.h - gap * (in->rows + 1)) / (in->rows * in->screen_h));
	if (grid->scale < 0.01)
		grid->scale = 0.01;
	cell_w = in->screen_w * grid->scale;
	cell_h = in->screen_h * grid->scale;
	/* 2. each tile, the grid centred in the free area */
	double	x0;
	double	y0;
	int32_t	i;

	x0 = in->area.x
		+ (in->area.w - cell_w * in->columns - gap * (in->columns - 1)) / 2;
	y0 = in->area.y
		+ (in->area.h - cell_h * in->rows - gap * (in->rows - 1)) / 2;
	for (i = 0; i < grid->count; i++)
	{
		grid->tiles[i].x = x0 + (i % in->columns) * (cell_w + gap);
		grid->tiles[i].y = y0 + (i / in->columns) * (cell_h + gap);
		grid->tiles[i].w = cell_w;
		grid->tiles[i].h = cell_h;
	}
	/* 3. the ripple: later the farther from the focused tile */
	int32_t	fc;
	int32_t	fr;
	double	farthest;

	fc = grid->focus % in->columns;
	fr = grid->focus / in->columns;
	farthest = fmax(1, hypot(fmax(fc, in->columns - 1 - fc),
				fmax(fr, in->rows - 1 - fr)));
	for (i = 0; i < grid->count; i++)
	{
		grid->delay[i] = GRID_RIPPLE_SHARE
			* hypot(i % in->columns - fc, i / in->columns - fr) / farthest;
	}
}

int32_t	grid_step(const t_grid *grid, int32_t from, int32_t dx, int32_t dy)
{
	int32_t	column;
	int32_t	row;
	int32_t	next;

	if (from < 0)
		from = grid->focus;
	column = from % grid->columns + dx;
	row = from / grid->columns + dy;
	next = row * grid->columns + column;
	if (column < 0 || column >= grid->columns || row < 0
		|| row >= grid->rows || next >= grid->count)
		return (from);
	return (next);
}

t_pick	grid_digit(const t_grid *grid, int32_t *pending_row, int32_t digit,
			int32_t *index)
{
	int32_t	tile;

	if (digit < 1 || digit > 9)
		return (PICK_NONE);
	/* 1. the first digit: a row that has a tile */
	if (*pending_row < 1)
	{
		if (digit > grid->rows || (digit - 1) * grid->columns >= grid->count)
			return (PICK_NONE);
		*pending_row = digit;
		*index = (digit - 1) * grid->columns;
		return (PICK_ROW);
	}
	/* 2. the second: a column in that row */
	tile = (*pending_row - 1) * grid->columns + digit - 1;
	*pending_row = 0;
	if (digit > grid->columns || tile >= grid->count)
		return (PICK_NONE);
	*index = tile;
	return (PICK_TILE);
}

/* the workspace next to workspace (1-based) in direction dx, dy, held at
** the grid's edges (the owner's choice: no 1 <-> 5); a workspace outside
** the grid counts as 1 (sway-grid's rule, which this replaces) */
int32_t	grid_neighbour(int32_t columns, int32_t rows, int32_t workspace,
			int32_t dx, int32_t dy)
{
	int32_t	row;
	int32_t	column;

	assert(columns > 0 && rows > 0);
	if (workspace < 1 || workspace > columns * rows)
		workspace = 1;
	row = (workspace - 1) / columns;
	column = (workspace - 1) % columns;
	column += dx;
	row += dy;
	if (column < 0)
		column = 0;
	if (column > columns - 1)
		column = columns - 1;
	if (row < 0)
		row = 0;
	if (row > rows - 1)
		row = rows - 1;
	return (row * columns + column + 1);
}

/* a switch from workspace from to to slides (decisions/006) when both are
** tiles of the grid and they differ */
bool	grid_slides(int32_t count, int32_t from, int32_t to)
{
	return (from >= 1 && from <= count && to >= 1 && to <= count
		&& from != to);
}
