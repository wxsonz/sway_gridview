/* cli/cli_daemon.c: toggle, open, close and quit: a line to the window,
** starting it first for toggle and open. cli/CONTRACT.md */
#define _GNU_SOURCE
#include "cli/cli.h"
#include "sys/ctl/ctl.h"
#include "sys/exec/exec.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define CLI_START_TRIES 150
#define CLI_START_WAIT_NS 20000000L
/* quit: 3 s for the window to stop listening */
#define CLI_QUIT_TRIES 150
#define CLI_ARG_CAP 16

static void	window_path(char *out, size_t cap);
static int	wait_gone(void);

int	cli_daemon(const char *command, int argc, const char *const *argv)
{
	char		path[PATH_MAX];
	const char	*spawn_argv[CLI_ARG_CAP + 2];
	t_err		err;
	int			i;

	/* 1. a running window gets the line; quit waits for it to go (B11) */
	err = ctl_send(command);
	if (err == ERR_OK && strcmp(command, "quit") == 0)
		return (wait_gone());
	if (err != ERR_NO_DAEMON || strcmp(command, "close") == 0
		|| strcmp(command, "quit") == 0)
		return (err == ERR_NO_DAEMON ? CLI_OK : cli_exit_code(err));
	/* 2. else start it with our flags, and wait until it listens */
	window_path(path, sizeof(path));
	spawn_argv[0] = path;
	for (i = 0; i < argc && i < CLI_ARG_CAP; i++)
		spawn_argv[i + 1] = argv[i];
	spawn_argv[i + 1] = NULL;
	err = exec_spawn(spawn_argv);
	if (err != ERR_OK)
	{
		fprintf(stderr, "gridview: can't start %s\n", path);
		return (CLI_NO_SWAY);
	}
	if (getenv("GRIDVIEW_RECORD") != NULL)
		return (CLI_OK);
	for (i = 0; i < CLI_START_TRIES; i++)
	{
		struct timespec	wait;

		wait.tv_sec = 0;
		wait.tv_nsec = CLI_START_WAIT_NS;
		nanosleep(&wait, NULL);
		err = ctl_send(command);
		if (err != ERR_NO_DAEMON)
			return (cli_exit_code(err));
	}
	fprintf(stderr, "gridview: %s started but never listened\n", path);
	return (CLI_NO_SWAY);
}

/* $GRIDVIEW_WINDOW, else gridview-window next to this program if it is
** there, else the name alone (found on PATH) */
static void	window_path(char *out, size_t cap)
{
	const char	*env;
	char		self[PATH_MAX];
	char		*slash;
	ssize_t		n;

	env = getenv("GRIDVIEW_WINDOW");
	if (env != NULL && env[0] != '\0')
	{
		snprintf(out, cap, "%s", env);
		return ;
	}
	snprintf(out, cap, "gridview-window");
	n = readlink("/proc/self/exe", self, sizeof(self) - 1);
	if (n <= 0)
		return ;
	self[n] = '\0';
	slash = strrchr(self, '/');
	if (slash == NULL)
		return ;
	*slash = '\0';
	if ((size_t)snprintf(out, cap, "%s/gridview-window", self) >= cap
		|| access(out, X_OK) != 0)
		snprintf(out, cap, "gridview-window");
}

/* the window told to quit ends a moment later (it sends sway back off
** its hidden workspace first): until then a new line would reach it as
** it goes, and be lost */
static int	wait_gone(void)
{
	int	i;

	for (i = 0; i < CLI_QUIT_TRIES; i++)
	{
		struct timespec	wait;

		if (!ctl_is_listening())
			return (CLI_OK);
		wait.tv_sec = 0;
		wait.tv_nsec = CLI_START_WAIT_NS;
		nanosleep(&wait, NULL);
	}
	fprintf(stderr, "gridview: the window was told to quit but still "
		"listens\n");
	return (CLI_FAILED);
}
