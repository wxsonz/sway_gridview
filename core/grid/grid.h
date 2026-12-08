/* core/grid/grid.h: tiles on the output, the ripple, and the keys.
** core/grid/CONTRACT.md */
#ifndef GRID_H
# define GRID_H

# include "core/types.h"

/* space between tiles and around the grid: Kirigami's largeSpacing, as
** kde_simplegrid has it (decisions/001) */
# define GRID_SPACING_PX 8.0

typedef struct s_grid_input
{
	int32_t	columns;
	int32_t	rows;
	int32_t	count;
	int32_t	focus;
	double	screen_w;
	double	screen_h;
	t_rect	area;
	double	spacing_px;
}	t_grid_input;

typedef struct s_grid
{
	int32_t	columns;
	int32_t	rows;
	int32_t	count;
	int32_t	focus;
	double	scale;
	t_rect	tiles[GV_TILE_CAP];
	double	delay[GV_TILE_CAP];
}	t_grid;

typedef enum e_pick
{
	PICK_NONE,
	PICK_ROW,
	PICK_TILE,
	PICK_COUNT
}	t_pick;

void	grid_place(const t_grid_input *input, t_grid *grid);
int32_t	grid_step(const t_grid *grid, int32_t from, int32_t dx, int32_t dy);
int32_t	grid_neighbour(int32_t columns, int32_t rows, int32_t workspace,
			int32_t dx, int32_t dy);
bool	grid_slides(int32_t count, int32_t from, int32_t to);
t_pick	grid_digit(const t_grid *grid, int32_t *pending_row, int32_t digit,
			int32_t *index);

#endif
