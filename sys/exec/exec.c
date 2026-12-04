/* sys/exec/exec.c: runs or spawns a program, or appends its command line
** to $GRIDVIEW_RECORD instead. sys/exec/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/exec/exec.h"

#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define EXEC_LINE_CAP 1024
#define EXEC_SIGNAL_BASE 128

extern char	**environ;

static bool	record_argv(const char *kind, const char *const *argv);

t_err	exec_run(const char *const *argv, int *status)
{
	pid_t	pid;
	int		raw;

	*status = 0;
	if (record_argv("run", argv))
		return (ERR_OK);
	if (posix_spawnp(&pid, argv[0], NULL, NULL, (char *const *)argv,
			environ) != 0)
		return (ERR_NOT_FOUND);
	while (waitpid(pid, &raw, 0) < 0)
	{
		if (errno != EINTR)
			return (ERR_IO);
	}
	if (WIFEXITED(raw))
		*status = WEXITSTATUS(raw);
	else
		*status = EXEC_SIGNAL_BASE + WTERMSIG(raw);
	if (*status == 127)
		return (ERR_NOT_FOUND);
	return (ERR_OK);
}

/* a new session, so the daemon outlives the command that started it */
t_err	exec_spawn(const char *const *argv)
{
	posix_spawnattr_t	attr;
	pid_t				pid;
	int					rc;

	if (record_argv("spawn", argv))
		return (ERR_OK);
	posix_spawnattr_init(&attr);
	posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID);
	rc = posix_spawnp(&pid, argv[0], NULL, &attr, (char *const *)argv,
			environ);
	posix_spawnattr_destroy(&attr);
	if (rc != 0)
		return (ERR_NOT_FOUND);
	return (ERR_OK);
}

bool	exec_record(const char *line)
{
	const char	*path;
	int			fd;
	size_t		n;
	bool		ok;

	path = getenv("GRIDVIEW_RECORD");
	if (path == NULL || path[0] == '\0')
		return (false);
	fd = open(path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644);
	if (fd < 0)
		return (true);
	n = strlen(line);
	ok = write(fd, line, n) == (ssize_t)n && write(fd, "\n", 1) == 1;
	(void)ok;
	close(fd);
	return (true);
}

/* "<kind>: argv joined by spaces" into the record, when recording */
static bool	record_argv(const char *kind, const char *const *argv)
{
	char	line[EXEC_LINE_CAP];
	size_t	used;
	size_t	i;

	used = (size_t)snprintf(line, sizeof(line), "%s:", kind);
	for (i = 0; argv[i] != NULL && used < sizeof(line); i++)
		used += (size_t)snprintf(line + used, sizeof(line) - used, " %s",
				argv[i]);
	return (exec_record(line));
}
