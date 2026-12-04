/* tests/lib/vpointer.c: a pointer for tests, through sway's virtual pointer
** (the headless sway has no input devices). Steps, in order:
**   move X Y     the pointer to output-layout px (a 1920x1080 layout)
**   press        the left button down; release: up
**   wait MS      a pause
**   glide X Y N  N even moves from where it is to X Y, 16 ms apart
** Exit 0, or 1 with a message. tests/lib/CONTRACT.md */
#define _GNU_SOURCE
#include "wlr-virtual-pointer-unstable-v1-client-protocol.h"

#include <linux/input-event-codes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>

#define VP_LAYOUT_W 1920
#define VP_LAYOUT_H 1080
#define VP_GLIDE_MS 16

typedef struct s_vp
{
	struct wl_display							*display;
	struct wl_seat								*seat;
	struct zwlr_virtual_pointer_manager_v1		*manager;
	struct zwlr_virtual_pointer_v1				*pointer;
	double										x;
	double										y;
}	t_vp;

static void		on_global(void *data, struct wl_registry *registry,
					uint32_t name, const char *iface, uint32_t version);
static void		on_global_remove(void *data, struct wl_registry *registry,
					uint32_t name);
static uint32_t	now_ms(void);
static void		vp_move(t_vp *vp, double x, double y);
static void		vp_button(t_vp *vp, uint32_t state);

static const struct wl_registry_listener	g_registry = {
	on_global, on_global_remove
};

int	main(int argc, char **argv)
{
	t_vp				vp;
	struct wl_registry	*registry;
	int					i;

	/* 1. sway's seat and its virtual pointer manager */
	memset(&vp, 0, sizeof(vp));
	vp.display = wl_display_connect(NULL);
	if (vp.display == NULL)
		return (fprintf(stderr, "vpointer: no Wayland display\n"), 1);
	registry = wl_display_get_registry(vp.display);
	wl_registry_add_listener(registry, &g_registry, &vp);
	wl_display_roundtrip(vp.display);
	if (vp.seat == NULL || vp.manager == NULL)
		return (fprintf(stderr, "vpointer: no virtual pointer here\n"), 1);
	vp.pointer = zwlr_virtual_pointer_manager_v1_create_virtual_pointer(
			vp.manager, vp.seat);
	wl_display_roundtrip(vp.display);
	/* 2. the steps */
	i = 1;
	while (i < argc)
	{
		if (strcmp(argv[i], "move") == 0 && i + 2 < argc)
		{
			vp_move(&vp, atof(argv[i + 1]), atof(argv[i + 2]));
			i += 3;
		}
		else if (strcmp(argv[i], "glide") == 0 && i + 3 < argc)
		{
			double	from_x;
			double	from_y;
			int		n;
			int		k;

			from_x = vp.x;
			from_y = vp.y;
			n = atoi(argv[i + 3]);
			for (k = 1; k <= n; k++)
			{
				vp_move(&vp, from_x + (atof(argv[i + 1]) - from_x) * k / n,
					from_y + (atof(argv[i + 2]) - from_y) * k / n);
				usleep(VP_GLIDE_MS * 1000);
			}
			i += 4;
		}
		else if (strcmp(argv[i], "press") == 0
			|| strcmp(argv[i], "release") == 0)
		{
			vp_button(&vp, strcmp(argv[i], "press") == 0
				? WL_POINTER_BUTTON_STATE_PRESSED
				: WL_POINTER_BUTTON_STATE_RELEASED);
			i += 1;
		}
		else if (strcmp(argv[i], "wait") == 0 && i + 1 < argc)
		{
			usleep((useconds_t)atoi(argv[i + 1]) * 1000);
			i += 2;
		}
		else
			return (fprintf(stderr, "vpointer: bad step %s\n", argv[i]), 1);
	}
	/* 3. everything delivered before we go */
	wl_display_roundtrip(vp.display);
	zwlr_virtual_pointer_v1_destroy(vp.pointer);
	wl_display_disconnect(vp.display);
	return (0);
}

static void	on_global(void *data, struct wl_registry *registry,
				uint32_t name, const char *iface, uint32_t version)
{
	t_vp	*vp;

	(void)version;
	vp = data;
	if (strcmp(iface, wl_seat_interface.name) == 0 && vp->seat == NULL)
		vp->seat = wl_registry_bind(registry, name, &wl_seat_interface, 1);
	else if (strcmp(iface,
			zwlr_virtual_pointer_manager_v1_interface.name) == 0)
		vp->manager = wl_registry_bind(registry, name,
				&zwlr_virtual_pointer_manager_v1_interface, 1);
}

static void	on_global_remove(void *data, struct wl_registry *registry,
				uint32_t name)
{
	(void)data;
	(void)registry;
	(void)name;
}

static uint32_t	now_ms(void)
{
	struct timespec	ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ((uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000));
}

static void	vp_move(t_vp *vp, double x, double y)
{
	vp->x = x;
	vp->y = y;
	zwlr_virtual_pointer_v1_motion_absolute(vp->pointer, now_ms(),
		(uint32_t)x, (uint32_t)y, VP_LAYOUT_W, VP_LAYOUT_H);
	zwlr_virtual_pointer_v1_frame(vp->pointer);
	wl_display_flush(vp->display);
}

static void	vp_button(t_vp *vp, uint32_t state)
{
	zwlr_virtual_pointer_v1_button(vp->pointer, now_ms(), BTN_LEFT, state);
	zwlr_virtual_pointer_v1_frame(vp->pointer);
	wl_display_flush(vp->display);
}
