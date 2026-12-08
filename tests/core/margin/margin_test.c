/* tests/core/margin/margin_test.c: core/margin's B1-B6, on frames drawn
** here: Zen's (a popup's 198 px up and to the left), an Electron shadow's,
** and Discord's with its black stream view at the bottom.
** core/margin/CONTRACT.md */
#include "core/margin/margin.h"
#include "gvtest.h"

#define W 300
#define H 200

static uint8_t	g_px[H][W][4];

/* black everywhere, the window grey in x0..x1, y0..y1 (exclusive); the
** fourth byte set everywhere, as XRGB's X can be */
static void	draw(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
	int32_t	x;
	int32_t	y;

	for (y = 0; y < H; y++)
		for (x = 0; x < W; x++)
		{
			uint8_t	v = x >= x0 && x < x1 && y >= y0 && y < y1 ? 40 : 0;

			g_px[y][x][0] = v;
			g_px[y][x][1] = v;
			g_px[y][x][2] = v;
			g_px[y][x][3] = 255;
		}
}

static t_margins	find(void)
{
	const uint8_t	*rows[MARGIN_LINES];
	const uint8_t	*cols[MARGIN_LINES];
	int32_t			i;

	for (i = 0; i < MARGIN_LINES; i++)
	{
		rows[i] = g_px[margin_line(i, H)][0];
		cols[i] = g_px[0][margin_line(i, W)];
	}
	return (margin_find(rows, 4, cols, W * 4, W, H));
}

static int	crop_is(t_crop c, int32_t x, int32_t y, int32_t w, int32_t h)
{
	return (c.x == x && c.y == y && c.w == w && c.h == h);
}

int	main(void)
{
	t_margins	m;

	/* B1 */
	GV_CHECK(!margin_is_off(1278, 1414, 1278, 1414), "B1 same size");
	GV_CHECK(!margin_is_off(639, 707, 1278, 1414), "B1 half the size");
	GV_CHECK(!margin_is_off(1600, 1771, 1278, 1414),
		"B1 a 1.25 scale, rounded");
	GV_CHECK(margin_is_off(2756, 1612, 2558, 1414), "B1 Zen's popup");
	GV_CHECK(margin_is_off(2590, 1456, 2558, 1414), "B1 Electron's shadow");
	GV_CHECK(!margin_is_off(0, 0, 10, 10) && !margin_is_off(10, 10, 0, 10),
		"B1 nothing to compare");
	/* B2, B3: the window 250 x 150 bottom-right, 50 px of popup above and
	** to the left */
	draw(50, 50, W, H);
	m = find();
	GV_CHECK(m.left == 50 && m.top == 50 && m.right == 0 && m.bottom == 0,
		"B2 borders up and left");
	GV_CHECK(crop_is(margin_crop(W, H, 250, 150, m), 50, 50, 250, 150),
		"B3 Zen's cut");
	/* a shadow all round, thicker below */
	draw(16, 10, W - 16, H - 32);
	m = find();
	GV_CHECK(m.left == 16 && m.right == 16 && m.top == 10 && m.bottom == 32,
		"B2 a shadow");
	GV_CHECK(crop_is(margin_crop(W, H, 268 * 2, 158 * 2, m), 16, 10, 268, 158),
		"B3 any scale");
	/* B2: a black notch on one row doesn't widen the border */
	draw(50, 50, W, H);
	g_px[margin_line(1, H)][50][0] = 0;
	g_px[margin_line(1, H)][50][1] = 0;
	g_px[margin_line(1, H)][50][2] = 0;
	g_px[margin_line(0, H)][50][1] = 0;
	m = find();
	GV_CHECK(m.left == 50, "B2 the shortest run");
	/* B4: Discord's shadow (16 10 16 32), its own bottom 20 rows black */
	draw(16, 10, W - 16, H - 52);
	m = find();
	GV_CHECK(m.bottom == 52, "B4 the bottom run goes on into the window");
	GV_CHECK(crop_is(margin_crop(W, H, 268, 158, m), 16, 10, 268, 158),
		"B4 the height from the width");
	/* B4: the window's own black left edge, on every line */
	draw(50, 50, W, H);
	for (int32_t y = 0; y < H; y++)
		for (int32_t x = 50; x < 70; x++)
			g_px[y][x][0] = g_px[y][x][1] = g_px[y][x][2] = 0;
	m = find();
	GV_CHECK(crop_is(margin_crop(W, H, 250, 150, m), 50, 50, 250, 150),
		"B4 the width from the height");
	draw(0, 0, W, H);
	m = find();
	GV_CHECK(m.left == 0 && m.top == 0
		&& crop_is(margin_crop(W, H, 250, 150, m), 0, 0, W, H),
		"B6 no borders");
	draw(0, 0, 0, 0);
	m = find();
	GV_CHECK(crop_is(margin_crop(W, H, 250, 150, m), 0, 0, W, H),
		"B6 all black");
	/* B5 */
	draw(50, 50, W, H);
	GV_CHECK(crop_is(margin_crop_pixels(g_px[0][0], W * 4, W, H, 250, 150),
		50, 50, 250, 150), "B5 cut");
	GV_CHECK(crop_is(margin_crop_pixels(g_px[0][0], W * 4, W, H, 600, 400),
		0, 0, W, H), "B5 the window's shape: not looked at");
	return (gv_done());
}
