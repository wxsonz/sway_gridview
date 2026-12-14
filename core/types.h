/* core/types.h: the types and limits more than one folder uses (SHAPE-4).
** Change it first and on purpose. Field meanings: FIELDS.md. */
#ifndef TYPES_H
# define TYPES_H

# include <stdbool.h>
# include <stddef.h>
# include <stdint.h>

/* every error a published function returns */
typedef enum e_err
{
	ERR_OK,
	ERR_NOT_BUILT,
	ERR_BAD_INPUT,
	ERR_NOT_FOUND,
	ERR_NO_SPACE,
	ERR_IO,
	ERR_NO_SWAY,
	ERR_NO_DAEMON,
	ERR_REFUSED,
	ERR_COUNT
}	t_err;

# define GV_OUTPUT_CAP 8
/* 9 x 9: two digits, row then column, still pick any tile */
# define GV_TILE_CAP 81
# define GV_WINDOW_CAP 256
# define GV_NAME_CAP 64
# define GV_TITLE_CAP 128
# define GV_TOPLEVEL_ID_CAP 64
# define GV_PATH_CAP 1024
/* apps given a --window-opacity */
# define GV_OPACITY_CAP 16

/* a rectangle in layout pixels (sway's logical coordinates) */
typedef struct s_rect
{
	double	x;
	double	y;
	double	w;
	double	h;
}	t_rect;

typedef struct s_output
{
	char	name[GV_NAME_CAP];
	t_rect	rect;
	t_rect	area;
	bool	is_focused;
	int32_t	current_workspace;
	char	current_name[GV_NAME_CAP];
}	t_output;

typedef struct s_window
{
	int64_t	con_id;
	int32_t	workspace;
	int32_t	output;
	t_rect	rect;
	int32_t	order;
	bool	is_floating;
	bool	is_focused;
	bool	is_visible;
	bool	is_sticky;
	char	app_id[GV_NAME_CAP];
	char	title[GV_TITLE_CAP];
	char	toplevel_id[GV_TOPLEVEL_ID_CAP];
}	t_window;

/* what sway's get_tree says, cut down to what the grid draws */
typedef struct s_tree
{
	t_output	outputs[GV_OUTPUT_CAP];
	int32_t		output_count;
	int32_t		outputs_dropped;
	t_window	windows[GV_WINDOW_CAP];
	int32_t		window_count;
	int32_t		windows_dropped;
	int32_t		focused_output;
	int32_t		focused_workspace;
}	t_tree;

/* how opaque an app draws itself (a terminal's translucent background):
** sway's copies of its windows are always opaque, over black */
typedef struct s_app_opacity
{
	char	app_id[GV_NAME_CAP];
	int32_t	percent;
}	t_app_opacity;

/* how the grid is set up: the window's and the command's flags */
typedef struct s_settings
{
	int32_t			columns;
	int32_t			rows;
	int32_t			count;
	int32_t			animation_ms;
	char			allowed_output[GV_NAME_CAP];
	t_app_opacity	opacities[GV_OPACITY_CAP];
	int32_t			opacity_count;
}	t_settings;

#endif
