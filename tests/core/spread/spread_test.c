/* tests/core/spread/spread_test.c: core/spread's B1-B8; the numbers are
** worked out by hand from the formulas. core/spread/CONTRACT.md */
#include "core/spread/spread.h"
#include "gvtest.h"

static t_spread_input	g_in;
static t_spread_output	g_out;
static t_tree			g_tree;
static t_tile_layout	g_layout;

static int	rect_is(t_rect r, double x, double y, double w, double h)
{
	return (gv_near(r.x, x) && gv_near(r.y, y) && gv_near(r.w, w)
		&& gv_near(r.h, h));
}

static void	run(int32_t n, const t_rect *rects, double gap, double icon)
{
	int32_t	i;

	for (i = 0; i < n; i++)
		g_in.rects[i] = rects[i];
	g_in.count = n;
	g_in.gap_px = gap;
	g_in.icon_px = icon;
	spread_layout(&g_in, &g_out);
}

static void	test_spread(void)
{
	/* B1 */
	run(2, (t_rect[]){{0, 0, 50, 50}, {60, 0, 50, 50}}, 10, 0);
	GV_CHECK(g_out.stack_count == 0 && rect_is(g_out.rects[1], 60, 0, 50, 50),
		"B1 apart stay put");
	/* B2 */
	run(2, (t_rect[]){{0, 0, 50, 50}, {50, 0, 50, 50}}, 10, 0);
	GV_CHECK(g_out.stack_count == 0, "B2 touching edges");
	run(2, (t_rect[]){{0, 0, 100, 100}, {92, 0, 100, 100}}, 10, 0);
	GV_CHECK(g_out.stack_count == 0, "B2 8 % is not a stack");
	run(2, (t_rect[]){{0, 0, 100, 100}, {50, 0, 100, 100}}, 10, 0);
	GV_CHECK(g_out.stack_count == 1
		&& rect_is(g_out.stacks[0], 0, 0, 150, 100), "B2 50 % is");
	/* B3: two tabs in 100 x 100, gap 10: one column, 45 x 45 each */
	run(2, (t_rect[]){{0, 0, 100, 100}, {0, 0, 100, 100}}, 10, 0);
	GV_CHECK(rect_is(g_out.rects[0], 27.5, 0, 45, 45)
		&& rect_is(g_out.rects[1], 27.5, 55, 45, 45), "B3 tabs, in order");
	run(2, (t_rect[]){{0, 0, 100, 100}, {0, 0, 100, 100}}, 10, 20);
	/* icon room: one column would be 0.35, two 0.45, so side by side,
	** each 45 x 45 centred in a 45 x 90 slot */
	GV_CHECK(rect_is(g_out.rects[0], 0, 22.5, 45, 45)
		&& rect_is(g_out.rects[1], 55, 22.5, 45, 45), "B3 icon room");
	/* B4 + B7: three in 300 x 100: two columns win, last row centred */
	run(3, (t_rect[]){{0, 0, 300, 100}, {0, 0, 300, 100}, {0, 0, 300, 100}},
		0, 0);
	GV_CHECK(rect_is(g_out.rects[0], 0, 0, 150, 50)
		&& rect_is(g_out.rects[1], 150, 0, 150, 50)
		&& rect_is(g_out.rects[2], 75, 50, 150, 50), "B4 B7 2 + 1 centred");
	/* B5: a stack takes in a window its area overlaps by 8 % */
	run(3, (t_rect[]){{0, 0, 100, 100}, {0, 0, 100, 100}, {92, 0, 100, 100}},
		0, 0);
	GV_CHECK(g_out.stack_count == 1
		&& rect_is(g_out.stacks[0], 0, 0, 192, 100), "B5 merged");
	/* B3: reading order: the lower window goes to the second row */
	run(2, (t_rect[]){{0, 10, 100, 100}, {0, 0, 100, 100}}, 0, 0);
	GV_CHECK(g_out.rects[1].y < g_out.rects[0].y, "B3 top first");
}

static void	add_window(int32_t workspace, int32_t output, t_rect rect)
{
	t_window	*w;

	w = &g_tree.windows[g_tree.window_count++];
	memset(w, 0, sizeof(*w));
	w->workspace = workspace;
	w->output = output;
	w->rect = rect;
}

static void	test_tile(void)
{
	t_spread_look	look;

	/* B6: focused 1000 x 500 at x 0, the other 500 x 250 at x 1000 */
	memset(&g_tree, 0, sizeof(g_tree));
	g_tree.output_count = 2;
	g_tree.outputs[0].rect = (t_rect){0, 0, 1000, 500};
	g_tree.outputs[1].rect = (t_rect){1000, 0, 500, 250};
	g_tree.focused_output = 0;
	add_window(1, 0, (t_rect){0, 0, 500, 500});
	add_window(2, 0, (t_rect){0, 0, 500, 500});
	add_window(1, 1, (t_rect){1250, 0, 250, 250});
	look = (t_spread_look){.tile_w = 220, .tile_h = 120, .padding_px = 10,
		.icon_px = 0, .gap_px = 8};
	spread_tile(&g_tree, 1, &look, NULL, &g_layout);
	GV_CHECK(gv_near(g_layout.mini.scale, 0.2) && gv_near(g_layout.mini.x, 10)
		&& gv_near(g_layout.mini.y, 10), "B6 the miniature");
	GV_CHECK(g_layout.count == 2 && g_layout.window[0] == 0
		&& g_layout.window[1] == 2, "B6 only workspace 1");
	GV_CHECK(rect_is(g_layout.real[0], 10, 10, 100, 100)
		&& rect_is(g_layout.real[1], 110, 10, 100, 100),
		"B6 other output by its own place");
	GV_CHECK(rect_is(g_layout.screen[1], 500, 0, 500, 500),
		"B6 its place on the focused output");
	GV_CHECK(g_layout.stack_count == 0
		&& rect_is(g_layout.slot[1], 110, 10, 100, 100), "B6 no stacks");
}

/* B8: window 1 (on 2) dragged over 1, then over its own tile */
static void	test_drag(void)
{
	t_spread_look	look;
	t_drag			drag;

	look = (t_spread_look){.tile_w = 220, .tile_h = 120, .padding_px = 10,
		.icon_px = 0, .gap_px = 8};
	drag = (t_drag){.window = 1, .to = 1};
	spread_tile(&g_tree, 1, &look, &drag, &g_layout);
	GV_CHECK(g_layout.count == 3 && g_layout.window[1] == 1
		&& rect_is(g_layout.real[1], 10, 10, 100, 100),
		"B8 laid out where it is over, at its real place");
	GV_CHECK(g_layout.stack_count == 1, "B8 it piles with window 0");
	spread_tile(&g_tree, 2, &look, &drag, &g_layout);
	GV_CHECK(g_layout.count == 0, "B8 its own tile without it");
	drag.to = 2;
	spread_tile(&g_tree, 2, &look, &drag, &g_layout);
	GV_CHECK(g_layout.count == 1 && g_layout.window[0] == 1,
		"B8 over its own tile, where it was");
	drag = (t_drag){.window = -1, .to = 0};
	spread_tile(&g_tree, 1, &look, &drag, &g_layout);
	GV_CHECK(g_layout.count == 2, "B8 no window held");
}

int	main(void)
{
	test_spread();
	test_tile();
	test_drag();
	return (gv_done());
}
