/* cli/main.c: gridview, the command; picks the command and hands it its
** arguments. The wiring file: the list of commands. cli/CONTRACT.md */
#include "cli/cli.h"
#include "core/settings/settings.h"

#include <stdio.h>
#include <ctype.h>
#include <string.h>

static int	usage(void);
static int	read_flags(int argc, const char *const *argv, t_settings *s,
				bool *is_json);

int	main(int argc, char **argv)
{
	const char *const	*args;
	const char			*command;
	t_settings			settings;
	bool				is_json;

	args = (const char *const *)argv;
	if (argc < 2)
		return (usage());
	command = args[1];
	/* 1. the window's commands; their flags go to the window */
	if (strcmp(command, "toggle") == 0 || strcmp(command, "open") == 0
		|| strcmp(command, "close") == 0 || strcmp(command, "quit") == 0)
	{
		if (read_flags(argc, args, &settings, NULL) != CLI_OK)
			return (usage());
		return (cli_daemon(command, argc - 2, args + 2));
	}
	/* 2. the rest */
	if (strcmp(command, "layout") == 0)
	{
		if (read_flags(argc, args, &settings, &is_json) != CLI_OK)
			return (usage());
		return (cli_layout(&settings, is_json));
	}
	/* sway-grid's verbs: go|move <dir> [flags], where [flags]; a move whose
	** first word is a direction, not a con_id */
	if (strcmp(command, "where") == 0)
	{
		if (read_flags(argc, args, &settings, NULL) != CLI_OK)
			return (usage());
		return (cli_grid(&settings, command, NULL));
	}
	if ((strcmp(command, "go") == 0 || strcmp(command, "move") == 0)
		&& argc >= 3 && isalpha((unsigned char)args[2][0]))
	{
		if (read_flags(argc - 1, args + 1, &settings, NULL) != CLI_OK)
			return (usage());
		return (cli_grid(&settings, command, args[2]));
	}
	if (strcmp(command, "switch") == 0 && argc == 3)
		return (cli_switch(args[2]));
	if (strcmp(command, "focus") == 0 && argc == 3)
		return (cli_focus(args[2]));
	if (strcmp(command, "move") == 0 && argc == 4)
		return (cli_move(args[2], args[3]));
	if (strcmp(command, "move-tile") == 0 && argc == 4)
		return (cli_move_tile(args[2], args[3]));
	if (strcmp(command, "capture") == 0 && argc == 4)
		return (cli_capture(args[2], args[3]));
	return (usage());
}

/* settings flags from argv[2] on; --json only where is_json is asked for */
static int	read_flags(int argc, const char *const *argv, t_settings *s,
				bool *is_json)
{
	int	at;

	settings_default(s);
	if (is_json != NULL)
		*is_json = false;
	at = 2;
	while (at < argc)
	{
		int	used;

		used = settings_take(s, argc, argv, at);
		if (used == 0 && is_json != NULL && strcmp(argv[at], "--json") == 0)
		{
			*is_json = true;
			used = 1;
		}
		if (used <= 0)
			return (CLI_USAGE);
		at += used;
	}
	if (settings_finish(s) != ERR_OK)
		return (CLI_USAGE);
	return (CLI_OK);
}

static int	usage(void)
{
	fprintf(stderr,
		"usage: gridview toggle|open|close|quit [flags]\n"
		"       gridview layout [--json] [flags]\n"
		"       gridview switch <workspace>\n"
		"       gridview focus <con_id>\n"
		"       gridview move <con_id> <workspace>\n"
		"       gridview move-tile <workspace> <workspace>\n"
		"       gridview go|move left|right|up|down [flags]\n"
		"       gridview where [flags]\n"
		"       gridview capture <con_id> <file.ppm>\n"
		"flags: --columns N --rows N --count N --animation-ms N"
		" --allowed-output NAME\n"
		"       --window-opacity APP=PERCENT (again for each app)\n");
	return (CLI_USAGE);
}
