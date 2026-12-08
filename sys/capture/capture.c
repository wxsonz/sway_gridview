/* sys/capture/capture.c: a Wayland connection of its own that lists
** toplevels (ext-foreign-toplevel-list) and keeps a capture session on each
** followed window, copying every new picture of it into a memfd or, the
** GPU preferred, a GBM buffer shared as a dmabuf (ext-image-copy-capture,
** linux-dmabuf). sys/capture/CONTRACT.md, decisions/004 and 005 */
#define _GNU_SOURCE
#include "sys/capture/capture.h"

#include "ext-foreign-toplevel-list-v1-client-protocol.h"
#include "ext-image-capture-source-v1-client-protocol.h"
#include "ext-image-copy-capture-v1-client-protocol.h"
#include "linux-dmabuf-v1-client-protocol.h"

#include <assert.h>
#include <dirent.h>
#include <drm_fourcc.h>
#include <errno.h>
#include <fcntl.h>
#include <gbm.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>

#define CAPTURE_WATCH_CAP GV_WINDOW_CAP
/* a bigger buffer than this is a broken compositor, not a window */
#define CAPTURE_SIDE_CAP 16384
/* the modifiers kept of one dmabuf format; the rest are dropped */
#define CAPTURE_MODIFIER_CAP 32
/* GPU copies that may fail for their buffer before a window goes to shm */
#define CAPTURE_GPU_TRIES 2
/* sway answers a round trip in a millisecond; one that takes this long is
** a connection given up on (B10) */
#define CAPTURE_ROUNDTRIP_MS 1000

typedef struct s_toplevel
{
	struct ext_foreign_toplevel_handle_v1	*handle;
	char									id[GV_TOPLEVEL_ID_CAP];
	bool									is_closed;
}	t_toplevel;

typedef enum e_watch_state
{
	WATCH_WAIT_SIZE,
	WATCH_COPYING,
	WATCH_READY,
	WATCH_IDLE,
	WATCH_ENDED,
	WATCH_STATE_COUNT
}	t_watch_state;

/* one followed window. WAIT_SIZE: its session doesn't know the buffer yet;
** COPYING: a picture asked for; READY: copied, not handed over; IDLE:
** handed over (or failed, or not asked yet), capture_ask asks; ENDED: no
** such window, or its session stopped. is_wanted: ask once the buffer is
** known (else it waits, IDLE, for capture_ask). is_gpu: copies go into
** GBM buffers (drm_format, modifiers) on the capture's device; the next_*
** fields are the session's offer until its batch is done */
typedef struct s_watch
{
	struct s_capture							*cap;
	t_watch_state								state;
	bool										is_wanted;
	bool										has_framed;
	bool										is_stopped;
	bool										is_usable;
	bool										has_shm;
	char										id[GV_TOPLEVEL_ID_CAP];
	struct ext_image_capture_source_v1			*source;
	struct ext_image_copy_capture_session_v1	*session;
	struct ext_image_copy_capture_frame_v1		*copy;
	struct wl_buffer							*buffer;
	uint32_t									width;
	uint32_t									height;
	uint32_t									format;
	uint32_t									next_width;
	uint32_t									next_height;
	uint32_t									next_format;
	bool										has_next_format;
	bool										is_gpu;
	int32_t										gpu_failures;
	uint32_t									drm_format;
	uint64_t									modifiers[CAPTURE_MODIFIER_CAP];
	int32_t										modifier_count;
	dev_t										next_device;
	bool										has_next_device;
	uint32_t									next_drm_format;
	uint64_t									next_modifiers[
		CAPTURE_MODIFIER_CAP];
	int32_t										next_modifier_count;
	t_frame										frame;
}	t_watch;

struct s_capture
{
	struct wl_display							*display;
	struct wl_registry							*registry;
	struct wl_shm								*shm;
	struct ext_foreign_toplevel_list_v1			*list;
	struct ext_foreign_toplevel_image_capture_source_manager_v1
												*sources;
	struct ext_image_copy_capture_manager_v1	*copies;
	struct zwp_linux_dmabuf_v1					*dmabuf;
	bool										is_gpu_preferred;
	struct gbm_device							*gbm;
	int											gbm_fd;
	dev_t										gbm_device;
	t_toplevel									toplevels[GV_WINDOW_CAP];
	int32_t										toplevel_count;
	int32_t										toplevels_dropped;
	t_watch										watches[CAPTURE_WATCH_CAP];
	int32_t										watch_count;
};

static void	watch_start(t_watch *watch, t_capture *cap, const char *id,
				bool is_wanted);
static void	watch_ask(t_watch *watch);
static bool	buffer_shm(t_watch *watch);
static bool	buffer_gpu(t_watch *watch);
static bool	gbm_on(t_capture *cap, dev_t device);
static void	watch_end(t_watch *watch);
static bool	watches_wait_first(const t_capture *cap);
static int	wait_events(struct wl_display *display, int64_t deadline_ms);
static t_err	roundtrip(struct wl_display *display);
static int64_t	now_ms(void);
static struct ext_image_capture_source_v1	*source_create(
	struct ext_foreign_toplevel_image_capture_source_manager_v1 *manager,
	struct ext_foreign_toplevel_handle_v1 *handle);

static const struct wl_registry_listener					g_registry;
static const struct ext_foreign_toplevel_list_v1_listener	g_list;
static const struct ext_foreign_toplevel_handle_v1_listener	g_handle;
static const struct ext_image_copy_capture_session_v1_listener	g_session;
static const struct ext_image_copy_capture_frame_v1_listener	g_copy;
static const struct wl_callback_listener					g_sync;

/* connects to WAYLAND_DISPLAY and learns every toplevel; ERR_NO_SWAY when
** there is no compositor, ERR_NOT_FOUND when it can't capture windows */
t_err	capture_open(t_capture **out)
{
	t_capture	*cap;

	/* 1. connect */
	cap = calloc(1, sizeof(*cap));
	if (cap == NULL)
		return (ERR_NO_SPACE);
	cap->gbm_fd = -1;
	cap->display = wl_display_connect(NULL);
	if (cap->display == NULL)
	{
		free(cap);
		return (ERR_NO_SWAY);
	}
	/* 2. the globals, then the toplevels the list announces */
	cap->registry = wl_display_get_registry(cap->display);
	wl_registry_add_listener(cap->registry, &g_registry, cap);
	if (roundtrip(cap->display) != ERR_OK)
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
	if (roundtrip(cap->display) != ERR_OK)
	{
		capture_close(cap);
		return (ERR_IO);
	}
	*out = cap;
	return (ERR_OK);
}

/* windows followed from now on copy into GPU buffers where they can */
void	capture_prefer_gpu(t_capture *cap)
{
	cap->is_gpu_preferred = true;
}

/* follows the windows named by ids (window i is ids[i] from now on); the
** first now_count are asked for their first frame at once, the rest at the
** next capture_ask. The windows followed before end */
t_err	capture_watch(t_capture *cap, const char *const *ids, int32_t count,
			int32_t now_count)
{
	int32_t	i;

	assert(count >= 0 && count <= CAPTURE_WATCH_CAP && now_count >= 0
		&& "the callers follow at most GV_WINDOW_CAP windows");
	/* 1. the old sessions end, and their unread pictures with them */
	for (i = 0; i < cap->watch_count; i++)
		watch_end(&cap->watches[i]);
	cap->watch_count = 0;
	if (count == 0)
		return (wl_display_flush(cap->display) < 0 && errno != EAGAIN
			? ERR_IO : ERR_OK);
	/* 2. catch up on toplevels opened or closed since the last call */
	if (roundtrip(cap->display) != ERR_OK)
		return (ERR_IO);
	/* 3. a session on each; a wanted one asks for its first frame once it
	** knows the buffer (on_session_done) */
	for (i = 0; i < count; i++)
		watch_start(&cap->watches[i], cap, ids[i], i < now_count);
	cap->watch_count = count;
	if (wl_display_flush(cap->display) < 0 && errno != EAGAIN)
		return (ERR_IO);
	return (ERR_OK);
}

/* reads what came, waiting while a first frame is still on its way (at most
** timeout_ms), then hands every finished picture over: frames[i] is window
** i's, or not ready */
t_err	capture_pump(t_capture *cap, t_frame *frames, int32_t count,
			int32_t timeout_ms)
{
	int64_t	deadline;
	int		got;
	int32_t	i;

	assert(count == cap->watch_count && "one frame per followed window");
	/* 1. read; go on waiting only for first frames, and not past the
	** deadline while other events keep coming (B3) */
	deadline = now_ms() + timeout_ms;
	got = wait_events(cap->display, deadline);
	while (got > 0 && watches_wait_first(cap) && now_ms() < deadline)
		got = wait_events(cap->display, deadline);
	/* 2. the finished pictures change hands */
	for (i = 0; i < count; i++)
	{
		t_watch	*w;

		w = &cap->watches[i];
		memset(&frames[i], 0, sizeof(frames[i]));
		if (w->state != WATCH_READY)
			continue ;
		frames[i] = w->frame;
		memcpy(frames[i].toplevel_id, w->id, sizeof(w->id));
		frames[i].is_ready = true;
		memset(&w->frame, 0, sizeof(w->frame));
		w->state = w->is_stopped ? WATCH_ENDED : WATCH_IDLE;
	}
	if (got < 0)
		return (ERR_IO);
	return (ERR_OK);
}

/* every window whose last picture was handed over (or failed), or that
** wasn't asked yet, is asked for the next; the compositor sends a first
** one at once, later ones once the window changes */
void	capture_ask(t_capture *cap)
{
	int32_t	i;

	for (i = 0; i < cap->watch_count; i++)
	{
		t_watch	*w;

		w = &cap->watches[i];
		w->is_wanted = true;
		if (w->state == WATCH_IDLE && !w->is_stopped && w->is_usable)
			watch_ask(w);
	}
	wl_display_flush(cap->display);
}

void	capture_frame_free(t_frame *frame)
{
	if (frame->pixels != NULL)
		munmap(frame->pixels, frame->size);
	if (frame->is_gpu && frame->fd >= 0)
		close(frame->fd);
	frame->pixels = NULL;
	frame->fd = -1;
	frame->is_gpu = false;
	frame->is_ready = false;
}

void	capture_close(t_capture *cap)
{
	int32_t	i;

	for (i = 0; i < cap->watch_count; i++)
		watch_end(&cap->watches[i]);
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
	if (cap->dmabuf != NULL)
		zwp_linux_dmabuf_v1_destroy(cap->dmabuf);
	if (cap->gbm != NULL)
		gbm_device_destroy(cap->gbm);
	if (cap->gbm_fd >= 0)
		close(cap->gbm_fd);
	wl_registry_destroy(cap->registry);
	wl_display_disconnect(cap->display);
	free(cap);
}

/* a session on the toplevel named id; ENDED when there is none */
static void	watch_start(t_watch *watch, t_capture *cap, const char *id,
				bool is_wanted)
{
	int32_t	i;

	memset(watch, 0, sizeof(*watch));
	watch->cap = cap;
	watch->state = WATCH_ENDED;
	watch->is_wanted = is_wanted;
	strncpy(watch->id, id, sizeof(watch->id) - 1);
	for (i = 0; i < cap->toplevel_count; i++)
	{
		if (cap->toplevels[i].is_closed
			|| strcmp(cap->toplevels[i].id, watch->id) != 0)
			continue ;
		watch->source = source_create(cap->sources,
				cap->toplevels[i].handle);
		watch->session = ext_image_copy_capture_manager_v1_create_session(
			cap->copies, watch->source, 0);
		ext_image_copy_capture_session_v1_add_listener(watch->session,
			&g_session, watch);
		watch->state = WATCH_WAIT_SIZE;
		return ;
	}
}

/* a new buffer the size the session asked for (on the GPU where it can,
** else in shm), and a copy into it; stays IDLE (asked again next time)
** when neither can be had */
static void	watch_ask(t_watch *watch)
{
	t_frame	*frame;

	assert(watch->copy == NULL && watch->frame.pixels == NULL
		&& !watch->frame.is_gpu
		&& "one copy at a time, and the last one handed over");
	frame = &watch->frame;
	watch->state = WATCH_IDLE;
	/* 1. the buffer; a GPU one that can't be made sends it to shm */
	if (watch->is_gpu && !buffer_gpu(watch))
		watch->is_gpu = false;
	if (!watch->is_gpu && (!watch->has_shm || !buffer_shm(watch)))
		return ;
	/* 2. the copy into it */
	watch->copy = ext_image_copy_capture_session_v1_create_frame(
		watch->session);
	ext_image_copy_capture_frame_v1_add_listener(watch->copy, &g_copy, watch);
	ext_image_copy_capture_frame_v1_attach_buffer(watch->copy, watch->buffer);
	ext_image_copy_capture_frame_v1_damage_buffer(watch->copy, 0, 0,
		frame->width, frame->height);
	ext_image_copy_capture_frame_v1_capture(watch->copy);
	watch->state = WATCH_COPYING;
}

/* a memfd the size of the picture, mapped, as a wl_buffer */
static bool	buffer_shm(t_watch *watch)
{
	t_frame				*frame;
	int					fd;
	struct wl_shm_pool	*pool;

	frame = &watch->frame;
	frame->width = (int32_t)watch->width;
	frame->height = (int32_t)watch->height;
	frame->stride = frame->width * 4;
	frame->format = watch->format;
	frame->has_alpha = watch->format == WL_SHM_FORMAT_ARGB8888
		|| watch->format == WL_SHM_FORMAT_ABGR8888;
	frame->is_red_first = watch->format == WL_SHM_FORMAT_XBGR8888
		|| watch->format == WL_SHM_FORMAT_ABGR8888;
	frame->size = (size_t)frame->stride * (size_t)frame->height;
	fd = memfd_create("gridview-frame", MFD_CLOEXEC);
	if (fd < 0)
		return (false);
	if (ftruncate(fd, (off_t)frame->size) != 0)
	{
		close(fd);
		return (false);
	}
	frame->pixels = mmap(NULL, frame->size, PROT_READ | PROT_WRITE,
			MAP_SHARED, fd, 0);
	if (frame->pixels == MAP_FAILED)
	{
		frame->pixels = NULL;
		close(fd);
		return (false);
	}
	pool = wl_shm_create_pool(watch->cap->shm, fd, (int32_t)frame->size);
	watch->buffer = wl_shm_pool_create_buffer(pool, 0, frame->width,
			frame->height, frame->stride, watch->format);
	wl_shm_pool_destroy(pool);
	close(fd);
	return (true);
}

/* a one-plane GBM buffer in the offered format and modifiers, shared with
** the compositor as a dmabuf; the frame keeps its fd, which keeps the
** memory once the GBM handle is let go (decisions/005) */
static bool	buffer_gpu(t_watch *watch)
{
	t_frame							*frame;
	struct gbm_bo					*bo;
	struct zwp_linux_buffer_params_v1	*params;

	/* 1. the buffer */
	frame = &watch->frame;
	if (watch->modifier_count > 0)
		bo = gbm_bo_create_with_modifiers2(watch->cap->gbm, watch->width,
				watch->height, watch->drm_format, watch->modifiers,
				(unsigned int)watch->modifier_count, GBM_BO_USE_RENDERING);
	else
		bo = gbm_bo_create(watch->cap->gbm, watch->width, watch->height,
				watch->drm_format, GBM_BO_USE_RENDERING);
	if (bo == NULL)
		return (false);
	if (gbm_bo_get_plane_count(bo) != 1)
	{
		gbm_bo_destroy(bo);
		return (false);
	}
	/* 2. what the caller needs to import it */
	frame->fd = gbm_bo_get_fd(bo);
	if (frame->fd < 0)
	{
		gbm_bo_destroy(bo);
		return (false);
	}
	frame->is_gpu = true;
	frame->width = (int32_t)watch->width;
	frame->height = (int32_t)watch->height;
	frame->stride = (int32_t)gbm_bo_get_stride_for_plane(bo, 0);
	frame->offset = gbm_bo_get_offset(bo, 0);
	frame->modifier = watch->modifier_count > 0 ? gbm_bo_get_modifier(bo)
		: DRM_FORMAT_MOD_INVALID;
	frame->drm_format = watch->drm_format;
	frame->has_alpha = watch->drm_format == DRM_FORMAT_ARGB8888;
	gbm_bo_destroy(bo);
	/* 3. a wl_buffer on it (the fd is sent as a copy) */
	params = zwp_linux_dmabuf_v1_create_params(watch->cap->dmabuf);
	zwp_linux_buffer_params_v1_add(params, frame->fd, 0, frame->offset,
		(uint32_t)frame->stride, (uint32_t)(frame->modifier >> 32),
		(uint32_t)(frame->modifier & 0xffffffffu));
	watch->buffer = zwp_linux_buffer_params_v1_create_immed(params,
			frame->width, frame->height, frame->drm_format, 0);
	zwp_linux_buffer_params_v1_destroy(params);
	return (true);
}

/* the GBM device on the render node named device, opened once; false when
** it won't open or the capture already uses another */
static bool	gbm_on(t_capture *cap, dev_t device)
{
	DIR				*dir;
	struct dirent	*entry;
	struct stat		st;
	char			path[sizeof("/dev/dri/") + sizeof(entry->d_name)];

	if (cap->gbm != NULL)
		return (cap->gbm_device == device);
	/* 1. the node under /dev/dri whose device number it is */
	dir = opendir("/dev/dri");
	if (dir == NULL)
		return (false);
	while (cap->gbm_fd < 0 && (entry = readdir(dir)) != NULL)
	{
		if (strncmp(entry->d_name, "renderD", 7) != 0)
			continue ;
		snprintf(path, sizeof(path), "/dev/dri/%s", entry->d_name);
		if (stat(path, &st) == 0 && st.st_rdev == device)
			cap->gbm_fd = open(path, O_RDWR | O_CLOEXEC);
	}
	closedir(dir);
	/* 2. GBM on it */
	if (cap->gbm_fd < 0)
		return (false);
	cap->gbm = gbm_create_device(cap->gbm_fd);
	cap->gbm_device = device;
	return (cap->gbm != NULL);
}

/* lets go of the protocol objects and of a picture not handed over */
static void	watch_end(t_watch *watch)
{
	if (watch->copy != NULL)
		ext_image_copy_capture_frame_v1_destroy(watch->copy);
	if (watch->session != NULL)
		ext_image_copy_capture_session_v1_destroy(watch->session);
	if (watch->source != NULL)
		ext_image_capture_source_v1_destroy(watch->source);
	if (watch->buffer != NULL)
		wl_buffer_destroy(watch->buffer);
	capture_frame_free(&watch->frame);
	watch->copy = NULL;
	watch->session = NULL;
	watch->source = NULL;
	watch->buffer = NULL;
	watch->state = WATCH_ENDED;
}

/* is a window that was asked still waiting for its first picture */
static bool	watches_wait_first(const t_capture *cap)
{
	int32_t	i;

	for (i = 0; i < cap->watch_count; i++)
	{
		const t_watch	*w = &cap->watches[i];

		if (w->is_wanted && !w->has_framed
			&& (w->state == WATCH_WAIT_SIZE || w->state == WATCH_COPYING))
			return (true);
	}
	return (false);
}

/* dispatches what is queued, sends our requests, and reads what arrives
** before the deadline: 1 something came, 0 the time is up, -1 the
** connection broke. A closed connection is -1 once what came before is
** dispatched: libwayland reads a half message left at its end again and
** again, without an error (1.26; B10) */
static int	wait_events(struct wl_display *display, int64_t deadline_ms)
{
	struct pollfd	pfd;
	int64_t			left;
	int				n;

	/* 1. what is queued already, then our requests out */
	while (wl_display_prepare_read(display) != 0)
	{
		if (wl_display_dispatch_pending(display) < 0)
			return (-1);
	}
	if (wl_display_flush(display) < 0 && errno != EAGAIN)
	{
		wl_display_cancel_read(display);
		return (-1);
	}
	/* 2. wait for more, up to the deadline (0: only look) */
	left = deadline_ms - now_ms();
	if (left < 0)
		left = 0;
	pfd.fd = wl_display_get_fd(display);
	pfd.events = POLLIN;
	n = poll(&pfd, 1, (int)left);
	if (n <= 0)
	{
		wl_display_cancel_read(display);
		if (n < 0 && errno != EINTR)
			return (-1);
		return (n < 0 ? 1 : 0);
	}
	if (wl_display_read_events(display) < 0
		|| wl_display_dispatch_pending(display) < 0
		|| (pfd.revents & (POLLHUP | POLLERR)) != 0)
		return (-1);
	return (1);
}

/* wl_display_roundtrip, but at most CAPTURE_ROUNDTRIP_MS and never on a
** closed connection: libwayland's own spins forever there (B10) */
static t_err	roundtrip(struct wl_display *display)
{
	struct wl_callback	*sync;
	int64_t				deadline;
	bool				is_done;
	int					got;

	/* 1. ask for the done that follows everything sent before */
	is_done = false;
	sync = wl_display_sync(display);
	if (sync == NULL)
		return (ERR_IO);
	wl_callback_add_listener(sync, &g_sync, &is_done);
	/* 2. read until it comes, the time is up or the connection breaks */
	deadline = now_ms() + CAPTURE_ROUNDTRIP_MS;
	got = 1;
	while (!is_done && got > 0 && now_ms() < deadline)
		got = wait_events(display, deadline);
	wl_callback_destroy(sync);
	return (is_done ? ERR_OK : ERR_IO);
}

static void	on_sync_done(void *data, struct wl_callback *callback,
				uint32_t serial)
{
	(void)callback;
	(void)serial;
	*(bool *)data = true;
}

static const struct wl_callback_listener	g_sync = {
	.done = on_sync_done,
};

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
	else if (strcmp(interface, zwp_linux_dmabuf_v1_interface.name) == 0
		&& version >= 3)
		cap->dmabuf = wl_registry_bind(registry, name,
				&zwp_linux_dmabuf_v1_interface, 3);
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

/* ---- a session: the buffer it wants, then a picture at a time ---- */

static void	on_buffer_size(void *data,
				struct ext_image_copy_capture_session_v1 *session,
				uint32_t width, uint32_t height)
{
	t_watch	*watch;

	(void)session;
	watch = data;
	watch->next_width = width;
	watch->next_height = height;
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
	t_watch	*watch;

	(void)session;
	watch = data;
	if (format_rank(format) > (watch->has_next_format
			? format_rank(watch->next_format) : 0))
	{
		watch->next_format = format;
		watch->has_next_format = true;
	}
}

static void	on_dmabuf_device(void *data,
				struct ext_image_copy_capture_session_v1 *session,
				struct wl_array *device)
{
	t_watch	*watch;

	(void)session;
	watch = data;
	if (device->size != sizeof(dev_t))
		return ;
	memcpy(&watch->next_device, device->data, sizeof(dev_t));
	watch->has_next_device = true;
}

/* XRGB8888 is taken over ARGB8888 (the alpha only matters at a window's
** corners); each with its modifiers, the implicit one left out */
static void	on_dmabuf_format(void *data,
				struct ext_image_copy_capture_session_v1 *session,
				uint32_t format, struct wl_array *modifiers)
{
	t_watch		*watch;
	uint64_t	*mod;

	(void)session;
	watch = data;
	if (format != DRM_FORMAT_XRGB8888 && format != DRM_FORMAT_ARGB8888)
		return ;
	if (watch->next_drm_format == DRM_FORMAT_XRGB8888)
		return ;
	watch->next_drm_format = format;
	watch->next_modifier_count = 0;
	wl_array_for_each(mod, modifiers)
	{
		if (*mod != DRM_FORMAT_MOD_INVALID
			&& watch->next_modifier_count < CAPTURE_MODIFIER_CAP)
			watch->next_modifiers[watch->next_modifier_count++] = *mod;
	}
}

/* a batch of constraints is complete (the first, or after a resize): it
** holds from the next copy on; the first copy starts here. Only the
** modifiers that make one plane are kept */
static void	on_session_done(void *data,
				struct ext_image_copy_capture_session_v1 *session)
{
	t_watch	*watch;
	int32_t	i;

	(void)session;
	watch = data;
	/* 1. the batch takes effect; GPU copies where preferred, offered, and
	** not given up on */
	watch->has_shm = watch->has_next_format;
	watch->is_gpu = watch->cap->is_gpu_preferred && watch->cap->dmabuf != NULL
		&& watch->has_next_device && watch->next_drm_format != 0
		&& watch->gpu_failures < CAPTURE_GPU_TRIES
		&& gbm_on(watch->cap, watch->next_device);
	watch->is_usable = (watch->has_shm || watch->is_gpu)
		&& watch->next_width > 0
		&& watch->next_height > 0 && watch->next_width <= CAPTURE_SIDE_CAP
		&& watch->next_height <= CAPTURE_SIDE_CAP;
	watch->width = watch->next_width;
	watch->height = watch->next_height;
	watch->format = watch->next_format;
	watch->drm_format = watch->next_drm_format;
	watch->modifier_count = 0;
	for (i = 0; watch->is_gpu && i < watch->next_modifier_count; i++)
	{
		if (gbm_device_get_format_modifier_plane_count(watch->cap->gbm,
				watch->drm_format, watch->next_modifiers[i]) == 1)
			watch->modifiers[watch->modifier_count++]
				= watch->next_modifiers[i];
	}
	watch->has_next_format = false;
	watch->has_next_device = false;
	watch->next_drm_format = 0;
	watch->next_modifier_count = 0;
	/* 2. the first picture, now that its buffer is known; one not wanted
	** yet waits for capture_ask */
	if (watch->state != WATCH_WAIT_SIZE)
		return ;
	if (!watch->is_usable)
		watch->state = WATCH_ENDED;
	else if (watch->is_wanted)
		watch_ask(watch);
	else
		watch->state = WATCH_IDLE;
}

static void	on_session_stopped(void *data,
				struct ext_image_copy_capture_session_v1 *session)
{
	t_watch	*watch;

	(void)session;
	watch = data;
	watch->is_stopped = true;
	if (watch->state != WATCH_READY && watch->state != WATCH_COPYING)
		watch->state = WATCH_ENDED;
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

/* the picture is in our memory: the copy object and the buffer go (a new
** one per picture, decisions/004), the pixels wait to be handed over */
static void	on_ready(void *data, struct ext_image_copy_capture_frame_v1 *copy)
{
	t_watch	*watch;

	watch = data;
	ext_image_copy_capture_frame_v1_destroy(copy);
	wl_buffer_destroy(watch->buffer);
	watch->copy = NULL;
	watch->buffer = NULL;
	watch->has_framed = true;
	watch->state = WATCH_READY;
}

/* stopped: the window is gone. Else ask again later; a first picture that
** failed for new constraints (a resize) is asked again at once, so the
** pump waiting for it still gets one */
static void	on_failed(void *data, struct ext_image_copy_capture_frame_v1 *copy,
				uint32_t reason)
{
	t_watch	*watch;

	watch = data;
	ext_image_copy_capture_frame_v1_destroy(copy);
	wl_buffer_destroy(watch->buffer);
	watch->copy = NULL;
	watch->buffer = NULL;
	/* a GPU buffer refused twice: shm from now on */
	if (watch->frame.is_gpu && reason
		== EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_BUFFER_CONSTRAINTS
		&& ++watch->gpu_failures >= CAPTURE_GPU_TRIES)
		watch->is_gpu = false;
	capture_frame_free(&watch->frame);
	watch->state = WATCH_IDLE;
	if (reason == EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_STOPPED
		|| watch->is_stopped)
	{
		watch->is_stopped = true;
		watch->state = WATCH_ENDED;
	}
	else if (!watch->has_framed && watch->is_usable
		&& reason
		== EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_BUFFER_CONSTRAINTS)
		watch_ask(watch);
}

static const struct ext_image_copy_capture_frame_v1_listener	g_copy = {
	.transform = on_transform,
	.damage = on_damage,
	.presentation_time = on_presentation,
	.ready = on_ready,
	.failed = on_failed,
};
