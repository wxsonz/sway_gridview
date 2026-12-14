/* sys/ctl/ctl.c: a Unix socket in XDG_RUNTIME_DIR, one line per
** connection, answered with "ok". sys/ctl/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/ctl/ctl.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define CTL_WAIT_MS 1000
/* the most of a cut line read and thrown away (B5) */
#define CTL_DRAIN_CAP 4096

static t_err	ctl_address(struct sockaddr_un *addr);
static int		ctl_lock(const struct sockaddr_un *addr);
static int		ctl_connect(const struct sockaddr_un *addr);
static bool		ctl_wait(int fd, short events);
static void		ctl_drain(int client);

t_err	ctl_listen(int *fd)
{
	struct sockaddr_un	addr;
	int					lock;
	int					other;
	t_err				err;

	err = ctl_address(&addr);
	if (err != ERR_OK)
		return (err);
	/* 1. one window at a time from the probe to listen (B7): without the
	** lock, two could both find the socket dead, and the second's unlink
	** would take the first's new socket away */
	lock = ctl_lock(&addr);
	if (lock < 0)
		return (ERR_IO);
	/* 2. someone already answers: refuse; a dead socket: remove it */
	other = ctl_connect(&addr);
	if (other >= 0)
	{
		close(other);
		close(lock);
		return (ERR_REFUSED);
	}
	unlink(addr.sun_path);
	/* 3. listen */
	err = ERR_IO;
	*fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (*fd >= 0 && bind(*fd, (struct sockaddr *)&addr, sizeof(addr)) == 0
		&& listen(*fd, 8) == 0)
		err = ERR_OK;
	else if (*fd >= 0)
		close(*fd);
	close(lock);
	return (err);
}

t_err	ctl_accept(int fd, char *line, size_t cap)
{
	size_t	used;
	int		client;

	client = accept4(fd, NULL, NULL, SOCK_CLOEXEC);
	if (client < 0)
		return (ERR_IO);
	/* 1. one line, waiting a little for a slow writer */
	used = 0;
	while (used + 1 < cap && ctl_wait(client, POLLIN))
	{
		ssize_t	n;

		n = read(client, line + used, cap - 1 - used);
		if (n <= 0)
			break ;
		used += (size_t)n;
		if (memchr(line, '\n', used) != NULL)
			break ;
	}
	line[used] = '\0';
	/* 2. a cut line: the rest is read and dropped, since a socket closed
	** with bytes unread resets, and the client would lose its answer */
	if (memchr(line, '\n', used) == NULL)
		ctl_drain(client);
	line[strcspn(line, "\n")] = '\0';
	/* 3. the answer; a client that already left (ctl_listen's probe) must
	** not kill us with SIGPIPE, and has nothing to be told */
	(void)send(client, "ok\n", 3, MSG_NOSIGNAL);
	close(client);
	return (ERR_OK);
}

t_err	ctl_send(const char *line)
{
	struct sockaddr_un	addr;
	char				answer[4];
	ssize_t				n;
	int					fd;
	t_err				err;

	err = ctl_address(&addr);
	if (err != ERR_OK)
		return (err);
	fd = ctl_connect(&addr);
	if (fd < 0)
		return (ERR_NO_DAEMON);
	err = ERR_IO;
	if (send(fd, line, strlen(line), MSG_NOSIGNAL) == (ssize_t)strlen(line)
		&& send(fd, "\n", 1, MSG_NOSIGNAL) == 1 && ctl_wait(fd, POLLIN))
	{
		n = read(fd, answer, 3);
		if (n == 3 && memcmp(answer, "ok\n", 3) == 0)
			err = ERR_OK;
	}
	close(fd);
	return (err);
}

/* under the lock, so a window starting now can't bind between our close
** and our unlink and lose its socket to that unlink */
void	ctl_close(int fd)
{
	struct sockaddr_un	addr;
	int					lock;

	if (ctl_address(&addr) != ERR_OK)
	{
		close(fd);
		return ;
	}
	lock = ctl_lock(&addr);
	unlink(addr.sun_path);
	close(fd);
	if (lock >= 0)
		close(lock);
}

/* a connection made and dropped: the window reads an empty line (B6) */
bool	ctl_is_listening(void)
{
	struct sockaddr_un	addr;
	int					fd;

	if (ctl_address(&addr) != ERR_OK)
		return (false);
	fd = ctl_connect(&addr);
	if (fd < 0)
		return (false);
	close(fd);
	return (true);
}

/* $XDG_RUNTIME_DIR/gridview-<display>.sock; the display's last path part,
** since WAYLAND_DISPLAY may be a full path */
static t_err	ctl_address(struct sockaddr_un *addr)
{
	const char	*dir;
	const char	*display;
	const char	*slash;
	int			n;

	dir = getenv("XDG_RUNTIME_DIR");
	display = getenv("WAYLAND_DISPLAY");
	if (dir == NULL || dir[0] == '\0')
		return (ERR_NOT_FOUND);
	if (display == NULL || display[0] == '\0')
		display = "wayland-0";
	slash = strrchr(display, '/');
	if (slash != NULL)
		display = slash + 1;
	memset(addr, 0, sizeof(*addr));
	addr->sun_family = AF_UNIX;
	n = snprintf(addr->sun_path, sizeof(addr->sun_path),
			"%s/gridview-%s.sock", dir, display);
	if (n < 0 || (size_t)n >= sizeof(addr->sun_path))
		return (ERR_NO_SPACE);
	return (ERR_OK);
}

/* an exclusive flock on <socket>.lock, waited for; closing the fd lets it
** go. The file stays: removing a lock file while others wait on it would
** split them over two files. -1 when it can't be had */
static int	ctl_lock(const struct sockaddr_un *addr)
{
	char	path[sizeof(addr->sun_path) + 8];
	int		fd;

	snprintf(path, sizeof(path), "%s.lock", addr->sun_path);
	fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	if (fd < 0)
		return (-1);
	while (flock(fd, LOCK_EX) != 0)
	{
		if (errno != EINTR)
		{
			close(fd);
			return (-1);
		}
	}
	return (fd);
}

static int	ctl_connect(const struct sockaddr_un *addr)
{
	int	fd;

	fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return (-1);
	if (connect(fd, (const struct sockaddr *)addr, sizeof(*addr)) != 0)
	{
		close(fd);
		return (-1);
	}
	return (fd);
}

static bool	ctl_wait(int fd, short events)
{
	struct pollfd	pfd;
	int				n;

	pfd.fd = fd;
	pfd.events = events;
	n = poll(&pfd, 1, CTL_WAIT_MS);
	while (n < 0 && errno == EINTR)
		n = poll(&pfd, 1, CTL_WAIT_MS);
	return (n > 0);
}

/* reads until the end of the line, the client leaving, a second of quiet
** or CTL_DRAIN_CAP bytes, whichever comes first */
static void	ctl_drain(int client)
{
	char	scrap[256];
	size_t	total;
	ssize_t	n;

	total = 0;
	while (total < CTL_DRAIN_CAP && ctl_wait(client, POLLIN))
	{
		n = read(client, scrap, sizeof(scrap));
		if (n <= 0 || memchr(scrap, '\n', (size_t)n) != NULL)
			return ;
		total += (size_t)n;
	}
}
