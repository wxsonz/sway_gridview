/* tests/lib/capfollow.c: follows one window through sys/capture for a while
** and prints "frame W H shm|gpu" for every frame it gives: the live
** frames of sys/capture B6-B9, seen from a test; "stale": the connection
** left unread first (B10). tests/lib/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/capture/capture.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* the first frame may take this long; later pumps only look */
#define CF_FIRST_MS 2000
#define CF_PUMP_MS 20
/* "later": how long it pumps, unasked, before it asks */
#define CF_LATER_MS 500

static int64_t	now_ms(void);
static int		follow_stale(t_capture *cap, const char *id, int32_t idle_ms);

int	main(int argc, char **argv)
{
	t_capture	*cap;
	const char	*ids[1];
	t_frame		frame;
	int64_t		end;
	int32_t		frames;
	int32_t		wait_ms;
	bool		is_later;
	bool		is_gpu;
	bool		is_stale;

	is_later = argc == 4 && strcmp(argv[3], "later") == 0;
	is_gpu = argc == 4 && strcmp(argv[3], "gpu") == 0;
	is_stale = argc == 4 && strcmp(argv[3], "stale") == 0;
	if (argc != 3 && !is_later && !is_gpu && !is_stale)
	{
		fputs("usage: capfollow <toplevel_id> MS [later|gpu|stale]\n",
			stderr);
		return (2);
	}
	/* 1. one window followed, asked now unless later */
	if (capture_open(&cap) != ERR_OK)
		return (3);
	if (is_stale)
		return (follow_stale(cap, argv[1], atoi(argv[2])));
	if (is_gpu)
		capture_prefer_gpu(cap);
	ids[0] = argv[1];
	frames = 0;
	capture_watch(cap, ids, 1, is_later ? 0 : 1);
	if (is_later)
	{
		/* a pump returns at once when no first frame is due: look every
		** CF_PUMP_MS for the whole time, so a frame that came anyway shows */
		end = now_ms() + CF_LATER_MS;
		while (now_ms() < end)
		{
			struct timespec	pause;

			if (capture_pump(cap, &frame, 1, 0) == ERR_OK && frame.is_ready)
			{
				printf("frame %d %d %s\n", frame.width, frame.height,
					frame.is_gpu ? "gpu" : "shm");
				capture_frame_free(&frame);
				frames++;
			}
			pause.tv_sec = 0;
			pause.tv_nsec = CF_PUMP_MS * 1000000L;
			nanosleep(&pause, NULL);
		}
		printf("asked\n");
		fflush(stdout);
		capture_ask(cap);
	}
	/* 2. pump and ask until the time is up; the first pump may wait */
	end = now_ms() + atoi(argv[2]);
	wait_ms = CF_FIRST_MS;
	while (now_ms() < end)
	{
		if (capture_pump(cap, &frame, 1, wait_ms) != ERR_OK)
			break ;
		wait_ms = CF_PUMP_MS;
		if (frame.is_ready)
		{
			printf("frame %d %d %s\n", frame.width, frame.height,
				frame.is_gpu ? "gpu" : "shm");
			fflush(stdout);
			capture_frame_free(&frame);
			frames++;
		}
		capture_ask(cap);
	}
	capture_close(cap);
	return (frames > 0 ? 0 : 1);
}

/* the connection open but nothing read for idle_ms, as the grid's is while
** closed; then the window watched and pumped once, each step printed as
** "watch ok|io" and "pump ok|io" ("frame W H" when one came; no pump
** after a watch that broke) */
static int	follow_stale(t_capture *cap, const char *id, int32_t idle_ms)
{
	struct timespec	pause;
	const char		*ids[1];
	t_frame			frame;
	t_err			err;

	/* 1. nothing read meanwhile */
	pause.tv_sec = idle_ms / 1000;
	pause.tv_nsec = (long)(idle_ms % 1000) * 1000000L;
	nanosleep(&pause, NULL);
	/* 2. watched, then pumped; a broken connection follows nothing, so
	** there is nothing to pump */
	ids[0] = id;
	err = capture_watch(cap, ids, 1, 1);
	printf("watch %s\n", err == ERR_OK ? "ok" : "io");
	fflush(stdout);
	if (err != ERR_OK)
	{
		capture_close(cap);
		return (0);
	}
	err = capture_pump(cap, &frame, 1, CF_FIRST_MS);
	printf("pump %s\n", err == ERR_OK ? "ok" : "io");
	if (frame.is_ready)
	{
		printf("frame %d %d\n", frame.width, frame.height);
		capture_frame_free(&frame);
	}
	capture_close(cap);
	return (0);
}

static int64_t	now_ms(void)
{
	struct timespec	ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ((int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}
