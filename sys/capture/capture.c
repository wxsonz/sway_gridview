/* sys/capture/capture.c: a Wayland connection of its own that lists
** toplevels (ext-foreign-toplevel-list) and copies one frame of each asked
** window into a memfd (ext-image-copy-capture). sys/capture/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/capture/capture.h"

#include "ext-foreign-toplevel-list-v1-client-protocol.h"
#include "ext-image-capture-source-v1-client-protocol.h"
#include "ext-image-copy-capture-v1-client-protocol.h"

#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>

#define CAPTURE_JOB_CAP GV_WINDOW_CAP

typedef struct s_toplevel
{
	struct ext_foreign_toplevel_handle_v1	*handle;
	char									id[GV_TOPLEVEL_ID_CAP];
	bool									is_closed;
}	t_toplevel;

struct s_capture
{
	struct wl_display							*display;
	struct wl_registry							*registry;
	struct wl_shm								*shm;
	struct ext_foreign_toplevel_list_v1			*list;
	struct ext_foreign_toplevel_image_capture_source_manager_v1
												*sources;
	struct ext_image_copy_capture_manager_v1	*copies;
	t_toplevel									toplevels[GV_WINDOW_CAP];
	int32_t										toplevel_count;
	int32_t										toplevels_dropped;
};

typedef enum e_job_state
{
	JOB_WAIT_SIZE,
	JOB_WAIT_FRAME,
	JOB_READY,
	JOB_FAILED,
	JOB_STATE_COUNT
}	t_job_state;

/* one window being copied */
typedef struct s_job
{
	t_capture									*cap;
	t_frame										*frame;
	t_job_state									state;
	struct ext_image_capture_source_v1			*source;
	struct ext_image_copy_capture_session_v1	*session;
	struct ext_image_copy_capture_frame_v1		*copy;
	struct wl_buffer							*buffer;
	uint32_t									width;
	uint32_t									height;
	uint32_t									format;
	bool										has_format;
}	t_job;

static void	job_start(t_job *job);
static void	job_end(t_job *job);
static int	jobs_open(const t_job *jobs, int32_t count);
static int	wait_events(struct wl_display *display, int64_t deadline_ms);
static int64_t	now_ms(void);
static struct ext_image_capture_source_v1	*source_create(
	struct ext_foreign_toplevel_image_capture_source_manager_v1 *manager,
	struct ext_foreign_toplevel_handle_v1 *handle);

static const struct wl_registry_listener					g_registry;
static const struct ext_foreign_toplevel_list_v1_listener	g_list;
static const struct ext_foreign_toplevel_handle_v1_listener	g_handle;
static const struct ext_image_copy_capture_session_v1_listener	g_session;
static const struct ext_image_copy_capture_frame_v1_listener	g_copy;

/* connects to WAYLAND_DISPLAY and learns every toplevel; ERR_NO_SWAY when
** there is no compositor, ERR_NOT_FOUND when it can't capture windows */
t_err	capture_open(t_capture **out)
{
	t_capture	*cap;

	/* 1. connect */
	cap = calloc(1, sizeof(*cap));
	if (cap == NULL)
		return (ERR_NO_SPACE);
	cap->display = wl_display_connect(NULL);
	if (cap->display == NULL)
	{
		free(cap);
		return (ERR_NO_SWAY);
	}
	/* 2. the globals, then the toplevels the list announces */
	cap->registry = wl_display_get_registry(cap->display);
	wl_registry_add_listener(cap->registry, &g_registry, cap);
	if (wl_display_roundtrip(cap->display) < 0)
	{
		capture_close(cap);
		return (ERR_IO);
	}
	if (cap->shm == NULL || cap->list == NULL || cap->sources == NULL
		|| cap->copies == NULL)
	{
		capture_close(cap);
		return (ERR_NOT_FOUND);
	}
	if (wl_display_roundtrip(cap->display) < 0)
	{
		capture_close(cap);
		return (ERR_IO);
	}
	*out = cap;
	return (ERR_OK);
}

/* one frame of each window in frames, all at once, waiting at most
** timeout_ms; a window that is gone, fails or is late is left not ready */
t_err	capture_grab(t_capture *cap, t_frame *frames, int32_t count,
			int32_t timeout_ms)
{
	t_job	jobs[CAPTURE_JOB_CAP];
	int64_t	deadline;
	int32_t	i;
	int		alive;

	if (count > CAPTURE_JOB_CAP)
		count = CAPTURE_JOB_CAP;
	/* 1. catch up on toplevels opened or closed since the last call */
	if (wl_display_roundtrip(cap->display) < 0)
		return (ERR_IO);
	/* 2. start a copy of each window that is still there */
	for (i = 0; i < count; i++)
	{
		memset(&jobs[i], 0, sizeof(jobs[i]));
		jobs[i].cap = cap;
		jobs[i].frame = &frames[i];
		frames[i].is_ready = false;
		frames[i].pixels = NULL;
		job_start(&jobs[i]);
	}
	/* 3. dispatch until every copy has ended, or the time is up */
	deadline = now_ms() + timeout_ms;
	alive = 1;
	while (alive && jobs_open(jobs, count))
		alive = wait_events(cap->display, deadline);
	/* 4. let go of the protocol objects; ready pixels stay */
	for (i = 0; i < count; i++)
		job_end(&jobs[i]);
	wl_display_flush(cap->display);
	if (!alive && wl_display_get_error(cap->display) != 0)
		return (ERR_IO);
	return (ERR_OK);
}

void	capture_frame_free(t_frame *frame)
{
	if (frame->pixels != NULL)
		munmap(frame->pixels, frame->size);
	frame->pixels = NULL;
	frame->is_ready = false;
}

void	capture_close(t_capture *cap)
{
	int32_t	i;

	for (i = 0; i < cap->toplevel_count; i++)
		ext_foreign_toplevel_handle_v1_destroy(cap->toplevels[i].handle);
	if (cap->list != NULL)
		ext_foreign_toplevel_list_v1_destroy(cap->list);
	if (cap->sources != NULL)
		ext_foreign_toplevel_image_capture_source_manager_v1_destroy(
			cap->sources);
	if (cap->copies != NULL)
		ext_image_copy_capture_manager_v1_destroy(cap->copies);
	if (cap->shm != NULL)
		wl_shm_destroy(cap->shm);
	wl_registry_destroy(cap->registry);
	wl_display_disconnect(cap->display);
	free(cap);
}

/* asks for a session on the window; the copy starts once the session
** says which buffer it wants (on_session_done) */
static void	job_start(t_job *job)
{
	t_capture	*cap;
	int32_t		i;

	cap = job->cap;
	job->state = JOB_FAILED;
	for (i = 0; i < cap->toplevel_count; i++)
	{
		if (cap->toplevels[i].is_closed
			|| strcmp(cap->toplevels[i].id, job->frame->toplevel_id) != 0)
			continue ;
		job->source = source_create(cap->sources, cap->toplevels[i].handle);
		job->session = ext_image_copy_capture_manager_v1_create_session(
			cap->copies, job->source, 0);
		ext_image_copy_capture_session_v1_add_listener(job->session,
			&g_session, job);
		job->state = JOB_WAIT_SIZE;
		return ;
	}
}

static void	job_end(t_job *job)
{
	if (job->copy != NULL)
		ext_image_copy_capture_frame_v1_destroy(job->copy);
	if (job->session != NULL)
		ext_image_copy_capture_session_v1_destroy(job->session);
	if (job->source != NULL)
		ext_image_capture_source_v1_destroy(job->source);
	if (job->buffer != NULL)
		wl_buffer_destroy(job->buffer);
	if (job->state != JOB_READY)
		capture_frame_free(job->frame);
	job->copy = NULL;
	job->session = NULL;
	job->source = NULL;
	job->buffer = NULL;
}

static int	jobs_open(const t_job *jobs, int32_t count)
{
	int32_t	i;

	for (i = 0; i < count; i++)
	{
		if (jobs[i].state == JOB_WAIT_SIZE || jobs[i].state == JOB_WAIT_FRAME)
			return (1);
	}
	return (0);
}

/* reads and dispatches what arrives before the deadline; 0 when the time
** is up or the connection broke */
static int	wait_events(struct wl_display *display, int64_t deadline_ms)
{
	struct pollfd	pfd;
	int64_t			left;
	int				n;

	if (wl_display_dispatch_pending(display) < 0)
		return (0);
	while (wl_display_prepare_read(display) != 0)
	{
		if (wl_display_dispatch_pending(display) < 0)
			return (0);
	}
	if (wl_display_flush(display) < 0 && errno != EAGAIN)
	{
		wl_display_cancel_read(display);
		return (0);
	}
	left = deadline_ms - now_ms();
	if (left <= 0)
	{
		wl_display_cancel_read(display);
		return (0);
	}
	pfd.fd = wl_display_get_fd(display);
	pfd.events = POLLIN;
	n = poll(&pfd, 1, (int)left);
	if (n <= 0)
	{
		wl_display_cancel_read(display);
		return (n == 0 || errno == EINTR);
	}
	if (wl_display_read_events(display) < 0)
		return (0);
	return (wl_display_dispatch_pending(display) >= 0);
}

/* the long protocol name, once */
static struct ext_image_capture_source_v1	*source_create(
	struct ext_foreign_toplevel_image_capture_source_manager_v1 *manager,
	struct ext_foreign_toplevel_handle_v1 *handle)
{
	return (ext_foreign_toplevel_image_capture_source_manager_v1_create_source(
			manager, handle));
}

static int64_t	now_ms(void)
{
	struct timespec	ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ((int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

/* ---- the registry ---- */

static void	on_global(void *data, struct wl_registry *registry,
				uint32_t name, const char *interface, uint32_t version)
{
	t_capture	*cap;

	(void)version;
	cap = data;
	if (strcmp(interface, wl_shm_interface.name) == 0)
		cap->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
	else if (strcmp(interface,
			ext_foreign_toplevel_list_v1_interface.name) == 0)
	{
		cap->list = wl_registry_bind(registry, name,
				&ext_foreign_toplevel_list_v1_interface, 1);
		ext_foreign_toplevel_list_v1_add_listener(cap->list, &g_list, cap);
	}
	else if (strcmp(interface,
		ext_foreign_toplevel_image_capture_source_manager_v1_interface.name)
		== 0)
		cap->sources = wl_registry_bind(registry, name,
		&ext_foreign_toplevel_image_capture_source_manager_v1_interface, 1);
	else if (strcmp(interface,
			ext_image_copy_capture_manager_v1_interface.name) == 0)
		cap->copies = wl_registry_bind(registry, name,
				&ext_image_copy_capture_manager_v1_interface, 1);
}

static void	on_global_remove(void *data, struct wl_registry *registry,
				uint32_t name)
{
	(void)data;
	(void)registry;
	(void)name;
}

static const struct wl_registry_listener	g_registry = {
	.global = on_global,
	.global_remove = on_global_remove,
};

/* ---- the toplevel list ---- */

static void	on_toplevel(void *data, struct ext_foreign_toplevel_list_v1 *list,
				struct ext_foreign_toplevel_handle_v1 *handle)
{
	t_capture	*cap;
	t_toplevel	*top;
	int32_t		i;

	(void)list;
	cap = data;
	/* 1. reuse the slot of a closed one before taking a new one */
	top = NULL;
	for (i = 0; i < cap->toplevel_count && top == NULL; i++)
	{
		if (cap->toplevels[i].is_closed)
		{
			ext_foreign_toplevel_handle_v1_destroy(cap->toplevels[i].handle);
			top = &cap->toplevels[i];
		}
	}
	if (top == NULL && cap->toplevel_count < GV_WINDOW_CAP)
		top = &cap->toplevels[cap->toplevel_count++];
	/* 2. full: refuse the handle and count it (FLOW-3) */
	if (top == NULL)
	{
		cap->toplevels_dropped++;
		ext_foreign_toplevel_handle_v1_destroy(handle);
		return ;
	}
	memset(top, 0, sizeof(*top));
	top->handle = handle;
	ext_foreign_toplevel_handle_v1_add_listener(handle, &g_handle, top);
}

static void	on_list_finished(void *data,
				struct ext_foreign_toplevel_list_v1 *list)
{
	(void)data;
	(void)list;
}

static const struct ext_foreign_toplevel_list_v1_listener	g_list = {
	.toplevel = on_toplevel,
	.finished = on_list_finished,
};

static void	on_handle_closed(void *data,
				struct ext_foreign_toplevel_handle_v1 *handle)
{
	t_toplevel	*top;

	(void)handle;
	top = data;
	top->is_closed = true;
}

static void	on_handle_done(void *data,
				struct ext_foreign_toplevel_handle_v1 *handle)
{
	(void)data;
	(void)handle;
}

static void	on_handle_text(void *data,
				struct ext_foreign_toplevel_handle_v1 *handle,
				const char *text)
{
	(void)data;
	(void)handle;
	(void)text;
}

static void	on_handle_identifier(void *data,
				struct ext_foreign_toplevel_handle_v1 *handle,
				const char *identifier)
{
	t_toplevel	*top;

	(void)handle;
	top = data;
	strncpy(top->id, identifier, GV_TOPLEVEL_ID_CAP - 1);
	top->id[GV_TOPLEVEL_ID_CAP - 1] = '\0';
}

static const struct ext_foreign_toplevel_handle_v1_listener	g_handle = {
	.closed = on_handle_closed,
	.done = on_handle_done,
	.title = on_handle_text,
	.app_id = on_handle_text,
	.identifier = on_handle_identifier,
};

/* ---- one copy: the session says what it wants, then the frame ---- */

static void	on_buffer_size(void *data,
				struct ext_image_copy_capture_session_v1 *session,
				uint32_t width, uint32_t height)
{
	t_job	*job;

	(void)session;
	job = data;
	job->width = width;
	job->height = height;
}

/* the formats we read, best first: no alpha is preferred (the window's
** alpha only matters at its corners), then blue-first, the order QImage
** and the PPM writer started with. sway's pixman renderer offers XRGB;
** its GPU renderer only XBGR (seen 2026-12-04, gles2) */
static int32_t	format_rank(uint32_t format)
{
	if (format == WL_SHM_FORMAT_XRGB8888)
		return (4);
	if (format == WL_SHM_FORMAT_ARGB8888)
		return (3);
	if (format == WL_SHM_FORMAT_XBGR8888)
		return (2);
	if (format == WL_SHM_FORMAT_ABGR8888)
		return (1);
	return (0);
}

static void	on_shm_format(void *data,
				struct ext_image_copy_capture_session_v1 *session,
				uint32_t format)
{
	t_job	*job;

	(void)session;
	job = data;
	if (format_rank(format) > (job->has_format ? format_rank(job->format)
			: 0))
	{
		job->format = format;
		job->has_format = true;
	}
}

static void	on_dmabuf_device(void *data,
				struct ext_image_copy_capture_session_v1 *session,
				struct wl_array *device)
{
	(void)data;
	(void)session;
	(void)device;
}

static void	on_dmabuf_format(void *data,
				struct ext_image_copy_capture_session_v1 *session,
				uint32_t format, struct wl_array *modifiers)
{
	(void)data;
	(void)session;
	(void)format;
	(void)modifiers;
}

/* the constraints are complete: make the buffer and ask for the frame */
static void	on_session_done(void *data,
				struct ext_image_copy_capture_session_v1 *session)
{
	t_job				*job;
	t_frame				*frame;
	int					fd;
	struct wl_shm_pool	*pool;

	job = data;
	if (job->state != JOB_WAIT_SIZE)
		return ;
	frame = job->frame;
	job->state = JOB_FAILED;
	if (!job->has_format || job->width == 0 || job->height == 0
		|| job->width > 16384 || job->height > 16384)
		return ;
	/* 1. shared memory the size of the picture */
	frame->width = (int32_t)job->width;
	frame->height = (int32_t)job->height;
	frame->stride = frame->width * 4;
	frame->format = job->format;
	frame->has_alpha = job->format == WL_SHM_FORMAT_ARGB8888
		|| job->format == WL_SHM_FORMAT_ABGR8888;
	frame->is_red_first = job->format == WL_SHM_FORMAT_XBGR8888
		|| job->format == WL_SHM_FORMAT_ABGR8888;
	frame->size = (size_t)frame->stride * (size_t)frame->height;
	fd = memfd_create("gridview-frame", MFD_CLOEXEC);
	if (fd < 0)
		return ;
	if (ftruncate(fd, (off_t)frame->size) != 0)
	{
		close(fd);
		return ;
	}
	frame->pixels = mmap(NULL, frame->size, PROT_READ | PROT_WRITE,
			MAP_SHARED, fd, 0);
	if (frame->pixels == MAP_FAILED)
	{
		frame->pixels = NULL;
		close(fd);
		return ;
	}
	/* 2. a wl_buffer on it, and the frame request */
	pool = wl_shm_create_pool(job->cap->shm, fd, (int32_t)frame->size);
	job->buffer = wl_shm_pool_create_buffer(pool, 0, frame->width,
			frame->height, frame->stride, job->format);
	wl_shm_pool_destroy(pool);
	close(fd);
	job->copy = ext_image_copy_capture_session_v1_create_frame(session);
	ext_image_copy_capture_frame_v1_add_listener(job->copy, &g_copy, job);
	ext_image_copy_capture_frame_v1_attach_buffer(job->copy, job->buffer);
	ext_image_copy_capture_frame_v1_damage_buffer(job->copy, 0, 0,
		frame->width, frame->height);
	ext_image_copy_capture_frame_v1_capture(job->copy);
	job->state = JOB_WAIT_FRAME;
}

static void	on_session_stopped(void *data,
				struct ext_image_copy_capture_session_v1 *session)
{
	t_job	*job;

	(void)session;
	job = data;
	if (job->state != JOB_READY)
		job->state = JOB_FAILED;
}

static const struct ext_image_copy_capture_session_v1_listener	g_session = {
	.buffer_size = on_buffer_size,
	.shm_format = on_shm_format,
	.dmabuf_device = on_dmabuf_device,
	.dmabuf_format = on_dmabuf_format,
	.done = on_session_done,
	.stopped = on_session_stopped,
};

static void	on_transform(void *data,
				struct ext_image_copy_capture_frame_v1 *copy,
				uint32_t transform)
{
	(void)data;
	(void)copy;
	(void)transform;
}

static void	on_damage(void *data, struct ext_image_copy_capture_frame_v1 *copy,
				int32_t x, int32_t y, int32_t width, int32_t height)
{
	(void)data;
	(void)copy;
	(void)x;
	(void)y;
	(void)width;
	(void)height;
}

static void	on_presentation(void *data,
				struct ext_image_copy_capture_frame_v1 *copy,
				uint32_t sec_hi, uint32_t sec_lo, uint32_t nsec)
{
	(void)data;
	(void)copy;
	(void)sec_hi;
	(void)sec_lo;
	(void)nsec;
}

static void	on_ready(void *data, struct ext_image_copy_capture_frame_v1 *copy)
{
	t_job	*job;

	(void)copy;
	job = data;
	job->state = JOB_READY;
	job->frame->is_ready = true;
}

static void	on_failed(void *data, struct ext_image_copy_capture_frame_v1 *copy,
				uint32_t reason)
{
	t_job	*job;

	(void)copy;
	(void)reason;
	job = data;
	job->state = JOB_FAILED;
}

static const struct ext_image_copy_capture_frame_v1_listener	g_copy = {
	.transform = on_transform,
	.damage = on_damage,
	.presentation_time = on_presentation,
	.ready = on_ready,
	.failed = on_failed,
};
