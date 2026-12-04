/* core/spread/spread.h: windows inside a tile, stacks spread out.
** core/spread/CONTRACT.md */
#ifndef SPREAD_H
# define SPREAD_H

# include "core/types.h"

/* kde_simplegrid's Kirigami sizes: largeSpacing around the miniature and
** between spread windows, a medium icon under each (decisions/001) */
# define SPREAD_PADDING_PX 8.0
# define SPREAD_GAP_PX 8.0
# define SPREAD_ICON_PX 32.0

typedef struct s_spread_look
{
	double	tile_w;
	double	tile_h;
	double	padding_px;
	double	icon_px;
	double	gap_px;
}	t_spread_look;

typedef struct s_spread_input
{
	t_rect	rects[GV_WINDOW_CAP];
	int32_t	count;
	double	gap_px;
	double	icon_px;
}	t_spread_input;

typedef struct s_spread_output
{
	t_rect	rects[GV_WINDOW_CAP];
	t_rect	stacks[GV_WINDOW_CAP];
	int32_t	stack_count;
}	t_spread_output;

/* the screen in miniature: tile = screen * scale + (x, y) */
typedef struct s_mini
{
	double	scale;
	double	x;
	double	y;
}	t_mini;

typedef struct s_tile_layout
{
	t_mini	mini;
	int32_t	window[GV_WINDOW_CAP];
	t_rect	screen[GV_WINDOW_CAP];
	t_rect	real[GV_WINDOW_CAP];
	t_rect	slot[GV_WINDOW_CAP];
	int32_t	count;
	t_rect	stacks[GV_WINDOW_CAP];
	int32_t	stack_count;
}	t_tile_layout;

/* a window held over a tile: window is its index in tree.windows (-1:
** none), to the workspace it is over (0: none) */
typedef struct s_drag
{
	int32_t	window;
	int32_t	to;
}	t_drag;

void	spread_tile(const t_tree *tree, int32_t workspace,
			const t_spread_look *look, const t_drag *drag,
			t_tile_layout *layout);
void	spread_layout(const t_spread_input *input, t_spread_output *output);

#endif
