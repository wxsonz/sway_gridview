/* cli/cli_layout.c: gridview layout: the grid of the focused output, as
** text or JSON (the shape is in cli/CONTRACT.md). */
#include "cli/cli.h"
#include "core/grid/grid.h"
#include "core/spread/spread.h"
#include "sys/swaystate/swaystate.h"

#include <inttypes.h>
#include <stdio.h>

static void	print_json(const t_tree *tree, const t_grid *grid, int32_t focus,
				const t_tile_layout *tiles);
static void	print_rect(const char *name, t_rect r);
static void	print_string(const char *text);

int	cli_layout(const t_settings *settings, bool is_json)
{
	t_tree			tree;
	t_grid_input	in;
	t_grid			grid;
	t_tile_layout	tiles[GV_TILE_CAP];
	int32_t			focus;
	t_err			err;

	/* 1. sway's tree, and its focused output */
	err = swaystate_tree(&tree);
	if (err != ERR_OK)
		return (cli_exit_code(err));
	if (tree.focused_output < 0)
	{
		fprintf(stderr, "gridview: sway has no focused output\n");
		return (CLI_FAILED);
	}
	/* 2. the tiles on it */
	const t_output	*out = &tree.outputs[tree.focused_output];

	focus = tree.focused_workspace - 1;
	if (focus < 0 || focus >= settings->count)
		focus = -1;
	in.columns = settings->columns;
	in.rows = settings->rows;
	in.count = settings->count;
	in.focus = focus;
	in.screen_w = out->rect.w;
	in.screen_h = out->rect.h;
	in.area = (t_rect){out->area.x - out->rect.x, out->area.y - out->rect.y,
		out->area.w, out->area.h};
	in.spacing_px = GRID_SPACING_PX;
	grid_place(&in, &grid);
	/* 3. the windows in each */
	int32_t	i;

	for (i = 0; i < grid.count; i++)
	{
		t_spread_look	look;

		look.tile_w = grid.tiles[i].w;
		look.tile_h = grid.tiles[i].h;
		look.padding_px = SPREAD_PADDING_PX;
		look.icon_px = SPREAD_ICON_PX;
		look.gap_px = SPREAD_GAP_PX;
		spread_tile(&tree, i + 1, &look, NULL, &tiles[i]);
	}
	/* 4. out */
	if (is_json)
	{
		print_json(&tree, &grid, focus, tiles);
		return (CLI_OK);
	}
	for (i = 0; i < grid.count; i++)
		printf("tile %d workspace %d windows %d stacks %d\n", i + 1, i + 1,
			tiles[i].count, tiles[i].stack_count);
	return (CLI_OK);
}

static void	print_json(const t_tree *tree, const t_grid *grid, int32_t focus,
				const t_tile_layout *tiles)
{
	const t_output	*out;
	int32_t			i;

	out = &tree->outputs[tree->focused_output];
	printf("{\"output\": ");
	print_string(out->name);
	print_rect(", \"screen\"", out->rect);
	print_rect(", \"area\"", out->area);
	printf(", \"columns\": %d, \"rows\": %d, \"focus\": %d,"
		" \"windows_dropped\": %d, \"tiles\": [", grid->columns, grid->rows,
		focus, tree->windows_dropped);
	for (i = 0; i < grid->count; i++)
	{
		const t_tile_layout	*t = &tiles[i];
		int32_t				k;

		printf("%s{\"workspace\": %d", i > 0 ? ", " : "", i + 1);
		print_rect(", \"rect\"", grid->tiles[i]);
		printf(", \"delay\": %.6g, \"windows\": [", grid->delay[i]);
		for (k = 0; k < t->count; k++)
		{
			const t_window	*w = &tree->windows[t->window[k]];

			printf("%s{\"con_id\": %" PRId64 ", \"app_id\": ",
				k > 0 ? ", " : "", w->con_id);
			print_string(w->app_id);
			printf(", \"title\": ");
			print_string(w->title);
			print_rect(", \"real\"", t->real[k]);
			print_rect(", \"slot\"", t->slot[k]);
			printf("}");
		}
		printf("], \"stacks\": [");
		for (k = 0; k < t->stack_count; k++)
			print_rect(k > 0 ? ", " : "", t->stacks[k]);
		printf("]}");
	}
	printf("]}\n");
}

/* prefix then {"x": .., "y": .., "w": .., "h": ..}; a prefix ending in a
** quote is a key, so it gets ": " */
static void	print_rect(const char *prefix, t_rect r)
{
	size_t	n;

	n = 0;
	while (prefix[n] != '\0')
		n++;
	printf("%s%s{\"x\": %.6g, \"y\": %.6g, \"w\": %.6g, \"h\": %.6g}", prefix,
		n > 0 && prefix[n - 1] == '"' ? ": " : "", r.x, r.y, r.w, r.h);
}

static void	print_string(const char *text)
{
	size_t	i;

	putchar('"');
	for (i = 0; text[i] != '\0'; i++)
	{
		unsigned char	c;

		c = (unsigned char)text[i];
		if (c == '"' || c == '\\')
			printf("\\%c", c);
		else if (c < 0x20)
			printf("\\u%04x", c);
		else
			putchar(c);
	}
	putchar('"');
}
