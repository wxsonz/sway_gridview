/* cli/cli_action.c: switch, focus, move, move-tile and capture, and the
** exit code of each error. cli/CONTRACT.md */
#include "cli/cli.h"
#include "core/grid/grid.h"
#include "core/swaytext/swaytext.h"
#include "sys/capture/capture.h"
#include "sys/notify/notify.h"
#include "sys/swaystate/swaystate.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CLI_COMMAND_CAP 128
/* a whole tile: up to GV_WINDOW_CAP moves of about 60 bytes */
#define CLI_TILE_COMMAND_CAP 16384
#define CLI_CAPTURE_MS 2000

static bool	read_number(const char *text, int64_t max, int64_t *out);
static int	run(const char *command);
static int	write_ppm(const t_frame *frame, const char *path);

int	cli_switch(const char *workspace)
{
	char	command[CLI_COMMAND_CAP];
	int64_t	number;

	if (!read_number(workspace, GV_TILE_CAP, &number))
		return (CLI_USAGE);
	swaytext_switch((int32_t)number, command, sizeof(command));
	return (run(command));
}

int	cli_focus(const char *con_id)
{
	char	command[CLI_COMMAND_CAP];
	int64_t	id;

	if (!read_number(con_id, INT32_MAX, &id))
		return (CLI_USAGE);
	swaytext_focus(id, command, sizeof(command));
	return (run(command));
}

int	cli_move(const char *con_id, const char *workspace)
{
	char	command[CLI_COMMAND_CAP];
	int64_t	id;
	int64_t	number;

	if (!read_number(con_id, INT32_MAX, &id)
		|| !read_number(workspace, GV_TILE_CAP, &number))
		return (CLI_USAGE);
	swaytext_move(id, (int32_t)number, command, sizeof(command));
	return (run(command));
}

/* every window of one workspace to another (the grid's tile drag) */
int	cli_move_tile(const char *from, const char *to)
{
	static char	command[CLI_TILE_COMMAND_CAP];
	t_tree		*tree;
	int64_t		a;
	int64_t		b;
	t_err		err;

	if (!read_number(from, GV_TILE_CAP, &a)
		|| !read_number(to, GV_TILE_CAP, &b))
		return (CLI_USAGE);
	tree = malloc(sizeof(*tree));
	if (tree == NULL)
		return (cli_exit_code(ERR_NO_SPACE));
	err = swaystate_tree(tree);
	if (err == ERR_OK)
		err = swaytext_move_tile(tree, (int32_t)a, (int32_t)b, command,
				sizeof(command));
	free(tree);
	if (err == ERR_NOT_FOUND)
	{
		fprintf(stderr, "gridview: nothing to move on %s\n", from);
		return (CLI_FAILED);
	}
	if (err != ERR_OK)
		return (cli_exit_code(err));
	return (run(command));
}

/* sway-grid's verbs on the grid of settings: go and move (the focused
** window, followed) to the neighbouring workspace, edges wrapping; where
** prints "row R col C" of the current one, for the bar */
int	cli_grid(const t_settings *settings, const char *verb, const char *way)
{
	static const struct { const char *name; int32_t dx; int32_t dy; }	ways[]
		= {{"left", -1, 0}, {"right", 1, 0}, {"up", 0, -1}, {"down", 0, 1}};
	char	command[CLI_COMMAND_CAP];
	t_tree	*tree;
	int32_t	current;
	int32_t	to;
	size_t	i;
	t_err	err;

	/* 1. where we are (a named workspace counts as 1, as in sway-grid) */
	tree = malloc(sizeof(*tree));
	if (tree == NULL)
		return (cli_exit_code(ERR_NO_SPACE));
	err = swaystate_tree(tree);
	current = tree->focused_workspace;
	free(tree);
	if (err != ERR_OK)
		return (cli_exit_code(err));
	current = grid_wrap(settings->columns, settings->rows, current, 0, 0);
	if (strcmp(verb, "where") == 0)
	{
		printf("row %d col %d\n", (current - 1) / settings->columns + 1,
			(current - 1) % settings->columns + 1);
		return (CLI_OK);
	}
	/* 2. the neighbour, and the command */
	to = 0;
	for (i = 0; i < sizeof(ways) / sizeof(ways[0]); i++)
	{
		if (way != NULL && strcmp(way, ways[i].name) == 0)
			to = grid_wrap(settings->columns, settings->rows, current,
					ways[i].dx, ways[i].dy);
	}
	if (to == 0)
		return (CLI_USAGE);
	if (strcmp(verb, "go") == 0)
		swaytext_switch(to, command, sizeof(command));
	else
		swaytext_take(to, command, sizeof(command));
	return (run(command));
}

int	cli_capture(const char *con_id, const char *path)
{
	t_tree		tree;
	t_capture	*cap;
	t_frame		frame;
	int64_t		id;
	t_err		err;
	int			code;

	if (!read_number(con_id, INT32_MAX, &id))
		return (CLI_USAGE);
	/* 1. the window's toplevel identifier */
	err = swaystate_tree(&tree);
	if (err != ERR_OK)
		return (cli_exit_code(err));
	memset(&frame, 0, sizeof(frame));
	int32_t	i;

	for (i = 0; i < tree.window_count; i++)
	{
		if (tree.windows[i].con_id == id)
			strcpy(frame.toplevel_id, tree.windows[i].toplevel_id);
	}
	if (frame.toplevel_id[0] == '\0')
	{
		fprintf(stderr, "gridview: no window %s\n", con_id);
		return (CLI_FAILED);
	}
	/* 2. one frame of it, into the file */
	err = capture_open(&cap);
	if (err != ERR_OK)
		return (cli_exit_code(err));
	err = capture_grab(cap, &frame, 1, CLI_CAPTURE_MS);
	code = cli_exit_code(err);
	if (err == ERR_OK && !frame.is_ready)
	{
		fprintf(stderr, "gridview: window %s gave no frame\n", con_id);
		code = CLI_FAILED;
	}
	if (frame.is_ready)
		code = write_ppm(&frame, path);
	capture_frame_free(&frame);
	capture_close(cap);
	return (code);
}

int	cli_exit_code(t_err err)
{
	const char	*text;

	text = NULL;
	switch (err)
	{
		case ERR_OK:
			return (CLI_OK);
		case ERR_NO_SWAY:
			fprintf(stderr, "gridview: no sway here (SWAYSOCK, "
				"WAYLAND_DISPLAY)\n");
			return (CLI_NO_SWAY);
		case ERR_NO_DAEMON:
			fprintf(stderr, "gridview: the window isn't running\n");
			return (CLI_NO_SWAY);
		case ERR_REFUSED:
			text = "sway said no";
			break ;
		case ERR_NOT_FOUND:
			text = "not found (does sway offer window capture?)";
			break ;
		case ERR_NO_SPACE:
			text = "too big for a buffer";
			break ;
		case ERR_BAD_INPUT:
			text = "sway's answer made no sense";
			break ;
		case ERR_IO:
			text = "input/output failed";
			break ;
		case ERR_NOT_BUILT:
			text = "not built yet";
			break ;
		case ERR_COUNT:
			text = "?";
			break ;
	}
	assert(text != NULL && "every t_err has a text");
	fprintf(stderr, "gridview: %s\n", text);
	return (CLI_FAILED);
}

/* a whole number 1..max */
static bool	read_number(const char *text, int64_t max, int64_t *out)
{
	size_t	i;

	*out = 0;
	if (text[0] == '\0' || strlen(text) > 10)
		return (false);
	for (i = 0; text[i] != '\0'; i++)
	{
		if (text[i] < '0' || text[i] > '9')
			return (false);
		*out = *out * 10 + (text[i] - '0');
	}
	return (*out >= 1 && *out <= max);
}

/* one command to sway, then the bar's ping */
static int	run(const char *command)
{
	t_err	err;

	err = swaystate_run(command);
	if (err == ERR_OK)
		notify_bar();
	return (cli_exit_code(err));
}

/* the frame as a binary PPM: R, G, B, whichever order it is in memory */
static int	write_ppm(const t_frame *frame, const char *path)
{
	FILE	*f;
	int32_t	y;
	int32_t	x;
	int32_t	red;

	f = fopen(path, "wb");
	if (f == NULL)
	{
		perror(path);
		return (CLI_FAILED);
	}
	fprintf(f, "P6\n%d %d\n255\n", frame->width, frame->height);
	red = frame->is_red_first ? 0 : 2;
	for (y = 0; y < frame->height; y++)
	{
		const uint8_t	*row;

		row = frame->pixels + (size_t)y * (size_t)frame->stride;

		for (x = 0; x < frame->width; x++)
		{
			fputc(row[x * 4 + red], f);
			fputc(row[x * 4 + 1], f);
			fputc(row[x * 4 + 2 - red], f);
		}
	}
	if (fclose(f) != 0)
		return (CLI_FAILED);
	return (CLI_OK);
}
