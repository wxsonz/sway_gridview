/* tests/core/grid/grid_test.c: core/grid's B1-B7. core/grid/CONTRACT.md */
#include "core/grid/grid.h"
#include "gvtest.h"

static t_grid	place(int32_t columns, int32_t rows, int32_t count, t_rect area)
{
	t_grid_input	in;
	t_grid			grid;

	in.columns = columns;
	in.rows = rows;
	in.count = count;
	in.focus = 12;
	in.screen_w = 1920;
	in.screen_h = 1080;
	in.area = area;
	in.spacing_px = 16;
	grid_place(&in, &grid);
	return (grid);
}

static void	test_place(void)
{
	t_grid	g;
	t_rect	a;
	t_rect	b;
	t_rect	last;

	/* B1 */
	g = place(5, 5, 25, (t_rect){0, 0, 1920, 1080});
	a = g.tiles[0];
	b = g.tiles[1];
	last = g.tiles[24];
	GV_CHECK(gv_near(a.w / a.h, 1920.0 / 1080.0), "B1 16:9");
	GV_CHECK(gv_near(b.x - (a.x + a.w), 16) && gv_near(g.tiles[5].y
		- (a.y + a.h), 16), "B1 16 px apart");
	GV_CHECK(gv_near(a.x, 1920 - (last.x + last.w))
		&& gv_near(a.y, 1080 - (last.y + last.h)), "B1 centred");
	GV_CHECK(a.x >= 16 - 0.01 && gv_near(a.y, 16), "B1 16 px from the edge");
	/* B2: a 25 px bar at the bottom */
	g = place(5, 5, 25, (t_rect){0, 0, 1920, 1055});
	last = g.tiles[24];
	GV_CHECK(last.y + last.h <= 1055 - 16 + 0.01 && g.tiles[0].y >= 16 - 0.01,
		"B2 inside the area");
}

static void	test_ripple(void)
{
	t_grid	g;
	int32_t	i;
	int		ordered;

	/* B3: focus in the middle (12); corners are farthest */
	g = place(5, 5, 25, (t_rect){0, 0, 1920, 1080});
	GV_CHECK(gv_near(g.delay[12], 0) && gv_near(g.delay[0], 0.45)
		&& gv_near(g.delay[24], 0.45), "B3 0 at focus, 0.45 farthest");
	ordered = gv_near(g.delay[13], g.delay[11]) && g.delay[13] < g.delay[14]
		&& g.delay[18] < g.delay[24];
	for (i = 0; i < 25; i++)
		ordered = ordered && g.delay[i] >= 0 && g.delay[i] <= 0.45 + 1e-9;
	GV_CHECK(ordered, "B3 nearer never waits longer");
}

static void	test_keys(void)
{
	t_grid	g;
	int32_t	row;
	int32_t	index;

	g = place(5, 5, 25, (t_rect){0, 0, 1920, 1080});
	/* B4 */
	GV_CHECK(grid_step(&g, -1, 1, 0) == 13, "B4 from focus");
	GV_CHECK(grid_step(&g, 4, 1, 0) == 4 && grid_step(&g, 0, 0, -1) == 0,
		"B4 edges stop");
	GV_CHECK(grid_step(&g, 7, 0, 1) == 12 && grid_step(&g, 7, -1, 0) == 6,
		"B4 one tile");
	/* B5 */
	row = 0;
	GV_CHECK(grid_digit(&g, &row, 2, &index) == PICK_ROW && row == 2
		&& index == 5, "B5 row 2");
	GV_CHECK(grid_digit(&g, &row, 3, &index) == PICK_TILE && row == 0
		&& index == 7, "B5 23 is tile 7");
	/* B6 */
	GV_CHECK(grid_digit(&g, &row, 6, &index) == PICK_NONE && row == 0,
		"B6 no row 6");
	GV_CHECK(grid_digit(&g, &row, 0, &index) == PICK_NONE, "B6 zero");
	grid_digit(&g, &row, 1, &index);
	GV_CHECK(grid_digit(&g, &row, 7, &index) == PICK_NONE && row == 0,
		"B6 no column 7, row cleared");
	/* B7: 3 x 3 with 7 tiles: row 3 has one tile */
	g = place(3, 3, 7, (t_rect){0, 0, 1920, 1080});
	GV_CHECK(g.count == 7 && grid_step(&g, 6, 1, 0) == 6
		&& grid_step(&g, 4, 0, 1) == 4, "B7 no step to a missing tile");
	row = 0;
	grid_digit(&g, &row, 3, &index);
	GV_CHECK(grid_digit(&g, &row, 2, &index) == PICK_NONE,
		"B7 no pick of a missing tile");
}

/* B8: 5x5, held at the edges */
static void	test_neighbour(void)
{
	GV_CHECK(grid_neighbour(5, 5, 7, 1, 0) == 8
		&& grid_neighbour(5, 5, 7, 0, 1) == 12, "B8 right and down");
	GV_CHECK(grid_neighbour(5, 5, 1, -1, 0) == 1
		&& grid_neighbour(5, 5, 2, 0, -1) == 2
		&& grid_neighbour(5, 5, 5, 1, 0) == 5, "B8 edges hold");
	GV_CHECK(grid_neighbour(5, 5, 25, 1, 0) == 25
		&& grid_neighbour(5, 5, 25, 0, 1) == 25
		&& grid_neighbour(5, 5, 25, -1, 0) == 24, "B8 the last one holds too");
	GV_CHECK(grid_neighbour(5, 5, 0, 1, 0) == 2
		&& grid_neighbour(5, 5, 40, 0, 0) == 1,
		"B8 outside the grid counts as 1");
}

static void	test_slides(void)
{
	GV_CHECK(grid_slides(25, 1, 2) && grid_slides(25, 25, 1),
		"B9 two tiles slide");
	GV_CHECK(!grid_slides(25, 3, 3), "B9 the same one doesn't");
	GV_CHECK(!grid_slides(25, -1, 2) && !grid_slides(25, 2, 26)
		&& !grid_slides(20, 1, 21), "B9 outside the grid doesn't");
}

int	main(void)
{
	test_slides();
	test_place();
	test_ripple();
	test_keys();
	test_neighbour();
	return (gv_done());
}
