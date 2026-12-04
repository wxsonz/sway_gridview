/* tests/sys/ctl/ctl_test.c: sys/ctl's B1-B6, in a temporary runtime dir.
** sys/ctl/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/ctl/ctl.h"
#include "gvtest.h"

#include <pthread.h>
#include <unistd.h>

static const char	*g_line;

static void	*send_line(void *arg)
{
	(void)arg;
	return ((void *)(intptr_t)ctl_send(g_line));
}

/* sends line from a thread while this one accepts */
static t_err	round_trip(int fd, const char *line, char *got, size_t cap)
{
	pthread_t	thread;
	void		*result;

	g_line = line;
	pthread_create(&thread, NULL, send_line, NULL);
	ctl_accept(fd, got, cap);
	pthread_join(thread, &result);
	return ((t_err)(intptr_t)result);
}

int	main(void)
{
	char	dir[] = "/tmp/gv-ctl-XXXXXX";
	char	got[64];
	char	small[5];
	int		fd;
	int		fd2;

	mkdtemp(dir);
	setenv("XDG_RUNTIME_DIR", dir, 1);
	setenv("WAYLAND_DISPLAY", "/run/x/wayland-test", 1);
	/* B2 */
	GV_CHECK(ctl_send("toggle") == ERR_NO_DAEMON, "B2 nobody listens");
	/* B1 */
	GV_CHECK(ctl_listen(&fd) == ERR_OK, "B1 listen");
	GV_CHECK(round_trip(fd, "toggle", got, sizeof(got)) == ERR_OK
		&& strcmp(got, "toggle") == 0, "B1 toggle arrives");
	/* B5 */
	GV_CHECK(round_trip(fd, "a-long-line", small, sizeof(small)) == ERR_OK
		&& strcmp(small, "a-lo") == 0, "B5 cut");
	/* B3, then B6: the refused listener's probe left at once */
	GV_CHECK(ctl_listen(&fd2) == ERR_REFUSED, "B3 second refused");
	GV_CHECK(ctl_accept(fd, got, sizeof(got)) == ERR_OK && got[0] == '\0',
		"B6 the probe is an empty line, and we live");
	GV_CHECK(round_trip(fd, "open", got, sizeof(got)) == ERR_OK
		&& strcmp(got, "open") == 0, "B6 still listening");
	ctl_close(fd);
	GV_CHECK(ctl_listen(&fd2) == ERR_OK, "B3 again after close");
	ctl_close(fd2);
	/* B4 */
	unsetenv("XDG_RUNTIME_DIR");
	GV_CHECK(ctl_send("open") == ERR_NOT_FOUND
		&& ctl_listen(&fd) == ERR_NOT_FOUND, "B4 no runtime dir");
	rmdir(dir);
	return (gv_done());
}
