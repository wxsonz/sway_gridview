/* tests/sys/ctl/ctl_test.c: sys/ctl's B1-B8, in a temporary runtime dir.
** sys/ctl/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/ctl/ctl.h"
#include "gvtest.h"

#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

/* B7: windows started at once, and how many rounds of them */
#define TEST_RACERS 6
#define TEST_ROUNDS 20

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

/* one racer: waits for the start (go closed), listens, says how it went;
** the one that listens keeps listening until hold is closed */
static void	race_one(int go, int told, int hold)
{
	char	byte;
	int		fd;
	t_err	err;

	(void)!read(go, &byte, 1);
	err = ctl_listen(&fd);
	byte = (char)err;
	(void)!write(told, &byte, 1);
	if (err == ERR_OK)
	{
		(void)!read(hold, &byte, 1);
		ctl_close(fd);
	}
	_exit(0);
}

/* TEST_RACERS windows call ctl_listen at the same moment; how many listen */
static int	race_round(void)
{
	int		go[2];
	int		told[2];
	int		hold[2];
	int		listening;
	int		i;
	char	byte;

	listening = 0;
	/* 1. the racers, all waiting on go */
	if (pipe(go) != 0 || pipe(told) != 0 || pipe(hold) != 0)
		return (-1);
	for (i = 0; i < TEST_RACERS; i++)
	{
		if (fork() == 0)
		{
			close(go[1]);
			close(told[0]);
			close(hold[1]);
			race_one(go[0], told[1], hold[0]);
		}
	}
	close(go[0]);
	close(told[1]);
	close(hold[0]);
	/* 2. start them, and count who listens */
	close(go[1]);
	for (i = 0; i < TEST_RACERS; i++)
	{
		if (read(told[0], &byte, 1) == 1 && byte == ERR_OK)
			listening++;
	}
	/* 3. let the listeners go */
	close(hold[1]);
	close(told[0]);
	while (wait(NULL) > 0)
		continue ;
	return (listening);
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
	/* B2, B8 */
	GV_CHECK(ctl_send("toggle") == ERR_NO_DAEMON, "B2 nobody listens");
	GV_CHECK(!ctl_is_listening(), "B8 nobody listens yet");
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
	/* B8: its probe is an empty line */
	GV_CHECK(ctl_is_listening() && ctl_accept(fd, got, sizeof(got)) == ERR_OK
		&& got[0] == '\0', "B8 listening");
	ctl_close(fd);
	GV_CHECK(!ctl_is_listening(), "B8 not after close");
	GV_CHECK(ctl_listen(&fd2) == ERR_OK, "B3 again after close");
	ctl_close(fd2);
	/* B7 */
	int	round;
	int	bad;

	bad = 0;
	for (round = 0; round < TEST_ROUNDS; round++)
	{
		if (race_round() != 1)
			bad++;
	}
	GV_CHECK(bad == 0, "B7 exactly one of the racers listens");
	if (bad != 0)
		fprintf(stderr, "B7: %d of %d rounds went wrong\n", bad, TEST_ROUNDS);
	/* B4 */
	unsetenv("XDG_RUNTIME_DIR");
	GV_CHECK(ctl_send("open") == ERR_NOT_FOUND
		&& ctl_listen(&fd) == ERR_NOT_FOUND, "B4 no runtime dir");
	/* the lock file stays by design (sys/ctl Owns); the test's dir goes */
	char	lock[sizeof(dir) + 64];

	snprintf(lock, sizeof(lock), "%s/gridview-wayland-test.sock.lock", dir);
	GV_CHECK(unlink(lock) == 0 && rmdir(dir) == 0, "temp dir removed");
	return (gv_done());
}
