/* tests/lib/shadowed.c: a window that draws its own see-through border
** around itself, as a client-side shadow or a popup past its edge does
** (Electron, Zen): its buffer is bigger than its window geometry. Sway
** copies all of it, so the grid gets a frame with empty borders around the
** window (core/margin). The window is solid #c03020; the border is
** LEFT TOP RIGHT BOTTOM px (default 60 60 0 0, as Zen's), alpha 0.
**   shadowed APP_ID [LEFT TOP RIGHT BOTTOM]
** Runs until killed. tests/lib/CONTRACT.md */
#define _GNU_SOURCE
#include "xdg-shell-client-protocol.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

#define SH_DEFAULT_W 640
#define SH_DEFAULT_H 400
#define SH_COLOUR 0xffc03020u

typedef struct s_sh
{
	struct wl_compositor	*compositor;
	struct wl_shm			*shm;
	struct xdg_wm_base		*wm;
	struct wl_surface		*surface;
	struct xdg_surface		*xdg;
	struct wl_buffer		*buffer;
	int32_t					border[4];
	int32_t					w;
	int32_t					h;
	int32_t					drawn_w;
	int32_t					drawn_h;
}	t_sh;

static void	on_global(void *data, struct wl_registry *registry,
				uint32_t name, const char *iface, uint32_t version)
{
	t_sh	*sh;

	(void)version;
	sh = data;
	if (strcmp(iface, wl_compositor_interface.name) == 0)
		sh->compositor = wl_registry_bind(registry, name,
				&wl_compositor_interface, 4);
	else if (strcmp(iface, wl_shm_interface.name) == 0)
		sh->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
	else if (strcmp(iface, xdg_wm_base_interface.name) == 0)
		sh->wm = wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
}

static void	on_global_remove(void *data, struct wl_registry *registry,
				uint32_t name)
{
	(void)data;
	(void)registry;
	(void)name;
}

static const struct wl_registry_listener	g_registry = {
	on_global, on_global_remove};

static void	on_ping(void *data, struct xdg_wm_base *wm, uint32_t serial)
{
	(void)data;
	xdg_wm_base_pong(wm, serial);
}

static const struct xdg_wm_base_listener	g_wm = {on_ping};

/* a buffer of the window and its border: the window opaque, the border
** clear */
static struct wl_buffer	*draw(t_sh *sh, int32_t w, int32_t h)
{
	struct wl_shm_pool	*pool;
	struct wl_buffer	*buffer;
	uint32_t			*px;
	int32_t				x;
	int32_t				y;
	int					fd;
	size_t				size;

	size = (size_t)w * (size_t)h * 4;
	fd = memfd_create("shadowed", MFD_CLOEXEC);
	if (fd < 0 || ftruncate(fd, (off_t)size) != 0)
		return (NULL);
	px = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (px == MAP_FAILED)
		return (close(fd), NULL);
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++)
			px[y * w + x] = x >= sh->border[0] && x < w - sh->border[2]
				&& y >= sh->border[1] && y < h - sh->border[3]
				? SH_COLOUR : 0;
	munmap(px, size);
	pool = wl_shm_create_pool(sh->shm, fd, (int32_t)size);
	buffer = wl_shm_pool_create_buffer(pool, 0, w, h, w * 4,
			WL_SHM_FORMAT_ARGB8888);
	wl_shm_pool_destroy(pool);
	close(fd);
	return (buffer);
}

static void	on_configure(void *data, struct xdg_surface *xdg, uint32_t serial)
{
	t_sh	*sh;

	sh = data;
	xdg_surface_ack_configure(xdg, serial);
	if (sh->buffer != NULL && sh->drawn_w == sh->w && sh->drawn_h == sh->h)
	{
		wl_surface_commit(sh->surface);
		return ;
	}
	if (sh->buffer != NULL)
		wl_buffer_destroy(sh->buffer);
	sh->buffer = draw(sh, sh->w + sh->border[0] + sh->border[2],
			sh->h + sh->border[1] + sh->border[3]);
	if (sh->buffer == NULL)
		exit(1);
	sh->drawn_w = sh->w;
	sh->drawn_h = sh->h;
	xdg_surface_set_window_geometry(xdg, sh->border[0], sh->border[1],
		sh->w, sh->h);
	wl_surface_attach(sh->surface, sh->buffer, 0, 0);
	wl_surface_damage(sh->surface, 0, 0, INT32_MAX, INT32_MAX);
	wl_surface_commit(sh->surface);
}

static const struct xdg_surface_listener	g_xdg = {on_configure};

static void	on_toplevel_configure(void *data, struct xdg_toplevel *top,
				int32_t w, int32_t h, struct wl_array *states)
{
	t_sh	*sh;

	(void)top;
	(void)states;
	sh = data;
	sh->w = w > 0 ? w : SH_DEFAULT_W;
	sh->h = h > 0 ? h : SH_DEFAULT_H;
}

static void	on_close(void *data, struct xdg_toplevel *top)
{
	(void)data;
	(void)top;
	exit(0);
}

static const struct xdg_toplevel_listener	g_toplevel = {
	on_toplevel_configure, on_close, NULL, NULL};

int	main(int argc, char **argv)
{
	struct wl_display	*display;
	struct xdg_toplevel	*top;
	t_sh				sh;
	int					i;

	memset(&sh, 0, sizeof(sh));
	sh.border[0] = 60;
	sh.border[1] = 60;
	if (argc != 2 && argc != 6)
		return (fprintf(stderr, "usage: shadowed APP_ID [L T R B]\n"), 1);
	for (i = 0; argc == 6 && i < 4; i++)
		sh.border[i] = atoi(argv[2 + i]);
	display = wl_display_connect(NULL);
	if (display == NULL)
		return (fprintf(stderr, "shadowed: no compositor\n"), 1);
	wl_registry_add_listener(wl_display_get_registry(display), &g_registry,
		&sh);
	wl_display_roundtrip(display);
	if (sh.compositor == NULL || sh.shm == NULL || sh.wm == NULL)
		return (fprintf(stderr, "shadowed: no xdg-shell\n"), 1);
	xdg_wm_base_add_listener(sh.wm, &g_wm, NULL);
	sh.surface = wl_compositor_create_surface(sh.compositor);
	sh.xdg = xdg_wm_base_get_xdg_surface(sh.wm, sh.surface);
	xdg_surface_add_listener(sh.xdg, &g_xdg, &sh);
	top = xdg_surface_get_toplevel(sh.xdg);
	xdg_toplevel_add_listener(top, &g_toplevel, &sh);
	xdg_toplevel_set_app_id(top, argv[1]);
	xdg_toplevel_set_title(top, argv[1]);
	wl_surface_commit(sh.surface);
	while (wl_display_dispatch(display) != -1)
		;
	return (0);
}
