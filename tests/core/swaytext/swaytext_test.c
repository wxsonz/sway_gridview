/* tests/core/swaytext/swaytext_test.c: core/swaytext's B1-B15, on a real
** headless tree (tests/data/tree.json) and small texts made here.
** core/swaytext/CONTRACT.md */
#define _POSIX_C_SOURCE 200809L
#include "core/swaytext/swaytext.h"
#include "gvtest.h"

#define TEST_TOKEN_CAP 65536
#define TEST_TEXT_CAP (1 << 20)

static t_json_token	g_tokens[TEST_TOKEN_CAP];
static char			g_text[TEST_TEXT_CAP];
static t_tree		g_tree;

static t_json	json_over(const char *text, int32_t cap)
{
	t_json	json;

	json.text = text;
	json.len = strlen(text);
	json.tokens = g_tokens;
	json.cap = cap;
	json.count = 0;
	return (json);
}

static const char	*read_data(const char *name)
{
	char	path[512];
	FILE	*f;
	size_t	n;

	snprintf(path, sizeof(path), "%s/%s", getenv("GV_DATA"), name);
	f = fopen(path, "rb");
	if (f == NULL)
		gv_skip("tests/data missing (run through ctest)");
	n = fread(g_text, 1, TEST_TEXT_CAP - 1, f);
	fclose(f);
	g_text[n] = '\0';
	return (g_text);
}

static const t_window	*find(const t_tree *tree, const char *app_id)
{
	int32_t	i;

	for (i = 0; i < tree->window_count; i++)
	{
		if (strcmp(tree->windows[i].app_id, app_id) == 0)
			return (&tree->windows[i]);
	}
	return (NULL);
}

static int	rect_is(t_rect r, double x, double y, double w, double h)
{
	return (gv_near(r.x, x) && gv_near(r.y, y) && gv_near(r.w, w)
		&& gv_near(r.h, h));
}

static void	test_tree(void)
{
	t_json			json;
	const t_window	*w;

	json = json_over(read_data("tree.json"), TEST_TOKEN_CAP);
	GV_CHECK(swaytext_tree(&json, &g_tree) == ERR_OK, "tree parses");
	/* B1 */
	w = find(&g_tree, "main");
	GV_CHECK(w != NULL && w->workspace == 1 && w->output == 0
		&& w->con_id == 7 && rect_is(w->rect, 1922, 2, 1276, 691)
		&& w->is_visible && !w->is_floating, "B1 main on 1");
	GV_CHECK(w != NULL && strcmp(w->title, "main") == 0
		&& strlen(w->toplevel_id) == 32, "B1 title and identifier");
	w = find(&g_tree, "flo");
	GV_CHECK(w != NULL && w->workspace == 3 && w->output == 1
		&& w->is_floating && rect_is(w->rect, 3302, 102, 592, 380),
		"B1 floating flo on 3");
	w = find(&g_tree, "side");
	GV_CHECK(w != NULL && w->workspace == 7, "B1 side on 7");
	/* B15: side and flo are on workspaces not shown, and show on theirs;
	** workspace 2 is tabbed with two in front of one */
	GV_CHECK(find(&g_tree, "side")->is_visible
		&& find(&g_tree, "flo")->is_visible, "B15 shown on their workspace");
	GV_CHECK(find(&g_tree, "two")->is_visible
		&& !find(&g_tree, "one")->is_visible, "B15 the tab behind");
	/* B2 */
	GV_CHECK(find(&g_tree, "one") != NULL && find(&g_tree, "one")->order == 0
		&& find(&g_tree, "two")->order == 1
		&& rect_is(find(&g_tree, "two")->rect, 3202, 27, 1916, 1026),
		"B2 tabbed in tree order, same rect");
	/* B3 */
	GV_CHECK(g_tree.output_count == 2
		&& strcmp(g_tree.outputs[0].name, "HEADLESS-2") == 0
		&& rect_is(g_tree.outputs[0].rect, 1920, 0, 1280, 720)
		&& rect_is(g_tree.outputs[0].area, 1920, 0, 1280, 695)
		&& g_tree.outputs[0].current_workspace == 1, "B3 outputs");
	GV_CHECK(g_tree.focused_output == 1 && g_tree.outputs[1].is_focused
		&& !g_tree.outputs[0].is_focused, "B3 focused output");
	GV_CHECK(g_tree.focused_workspace == 0, "B3 focused named workspace");
	/* B4 */
	GV_CHECK(find(&g_tree, "web") == NULL && find(&g_tree, "scratch") == NULL
		&& g_tree.window_count == 5, "B4 scratchpad and named left out");
}

/* a root with outputs outputs, each with one workspace of windows windows */
static const char	*synthetic(int32_t outputs, int32_t windows)
{
	size_t	n;
	int32_t	o;
	int32_t	w;

	n = (size_t)snprintf(g_text, TEST_TEXT_CAP,
			"{\"type\":\"root\",\"focus\":[1],\"nodes\":[");
	for (o = 0; o < outputs; o++)
	{
		n += (size_t)snprintf(g_text + n, TEST_TEXT_CAP - n, "%s{\"id\":%d,"
				"\"name\":\"OUT-%d\",\"current_workspace\":\"1\",\"rect\":{"
				"\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"nodes\":[{"
				"\"name\":\"1\",\"num\":1,\"floating_nodes\":[],\"nodes\":[",
				o > 0 ? "," : "", o + 1, o);
		for (w = 0; w < windows; w++)
			n += (size_t)snprintf(g_text + n, TEST_TEXT_CAP - n,
					"%s{\"id\":%d,\"pid\":1,\"app_id\":\"a\",\"nodes\":[]}",
					w > 0 ? "," : "", 1000 * o + w);
		n += (size_t)snprintf(g_text + n, TEST_TEXT_CAP - n, "]}]}");
	}
	snprintf(g_text + n, TEST_TEXT_CAP - n, "]}");
	return (g_text);
}

static void	test_limits(void)
{
	t_json	json;

	/* B5 */
	json = json_over(synthetic(1, GV_WINDOW_CAP + 7), TEST_TOKEN_CAP);
	GV_CHECK(swaytext_tree(&json, &g_tree) == ERR_OK
		&& g_tree.window_count == GV_WINDOW_CAP
		&& g_tree.windows_dropped == 7, "B5 windows dropped");
	json = json_over(synthetic(GV_OUTPUT_CAP + 2, 1), TEST_TOKEN_CAP);
	GV_CHECK(swaytext_tree(&json, &g_tree) == ERR_OK
		&& g_tree.output_count == GV_OUTPUT_CAP
		&& g_tree.outputs_dropped == 2 && g_tree.windows_dropped == 2,
		"B5 outputs dropped, their windows counted");
	/* B6 */
	json = json_over("{\"type\":\"workspace\",\"nodes\":[]}", TEST_TOKEN_CAP);
	GV_CHECK(swaytext_tree(&json, &g_tree) == ERR_BAD_INPUT, "B6 not a root");
	json = json_over("{\"type\":", TEST_TOKEN_CAP);
	GV_CHECK(swaytext_tree(&json, &g_tree) == ERR_BAD_INPUT, "B6 not JSON");
	json = json_over(synthetic(1, 10), 8);
	GV_CHECK(swaytext_tree(&json, &g_tree) == ERR_NO_SPACE, "B6 no tokens");
}

static t_background	bg_of(const char *config, const char *output)
{
	t_background	bg;

	swaytext_background(config, output, "/home/u", &bg);
	return (bg);
}

static void	test_background(void)
{
	t_background	bg;
	t_json			json;
	char			config[256];

	/* B7: the fixture's own config */
	json = json_over(read_data("config.json"), TEST_TOKEN_CAP);
	GV_CHECK(swaytext_config(&json, config, sizeof(config)) == ERR_OK,
		"B7 config text");
	bg = bg_of(config, "HEADLESS-1");
	GV_CHECK(bg.colour_rgb == 0x1f1f28 && bg.mode == BG_SOLID_COLOR
		&& bg.path[0] == '\0', "B7 solid colour");
	bg = bg_of("output * mode 1x1\n", "X");
	GV_CHECK(bg.colour_rgb == 0 && bg.path[0] == '\0', "B7 none is black");
	/* B8 */
	bg = bg_of("output eDP-1 bg /a.png fit\noutput * bg #ffffff solid_color\n",
			"eDP-1");
	GV_CHECK(strcmp(bg.path, "/a.png") == 0 && bg.mode == BG_FIT,
		"B8 name beats a later *");
	bg = bg_of("output * bg #111111 solid_color\noutput * background #222222 "
			"solid_color\n", "X");
	GV_CHECK(bg.colour_rgb == 0x222222, "B8 last wins, background word");
	bg = bg_of("output X mode 2560x1440@240Hz bg /b.jpg fill #102030\n", "X");
	GV_CHECK(strcmp(bg.path, "/b.jpg") == 0 && bg.mode == BG_FILL
		&& bg.colour_rgb == 0x102030, "B8 chained, fallback colour");
	bg = bg_of("output X {\n\tmode 1x1\n\tbg /c.png center\n}\n", "X");
	GV_CHECK(strcmp(bg.path, "/c.png") == 0 && bg.mode == BG_CENTER,
		"B8 block");
	/* B9 */
	bg = bg_of("set $wall ~/pics/my wall.png\nset $w nope\n"
			"output * bg \"$wall\" stretch\n", "X");
	GV_CHECK(strcmp(bg.path, "/home/u/pics/my wall.png") == 0
		&& bg.mode == BG_STRETCH, "B9 variable, quotes, home");
	bg = bg_of("# output * bg /no.png fill\nbar {\n\tbg /no.png fill\n}\n"
			"output * bg '/yes.png' tile\n", "X");
	GV_CHECK(strcmp(bg.path, "/yes.png") == 0 && bg.mode == BG_TILE,
		"B9 comment and other block skipped");
}

static void	test_commands(void)
{
	t_json	json;
	char	out[64];
	char	tiny[8];

	/* B10 */
	json = json_over("[{\"success\":true},{\"success\":true}]", 64);
	GV_CHECK(swaytext_reply(&json) == ERR_OK, "B10 all true");
	json = json_over("[{\"success\":true},{\"success\":false,\"error\":\"x\"}]",
			64);
	GV_CHECK(swaytext_reply(&json) == ERR_REFUSED, "B10 one false");
	/* B11 */
	GV_CHECK(swaytext_switch(3, out, sizeof(out)) == ERR_OK
		&& strcmp(out, "workspace number 3") == 0, "B11 switch");
	GV_CHECK(swaytext_focus(12, out, sizeof(out)) == ERR_OK
		&& strcmp(out, "[con_id=12] focus") == 0, "B11 focus");
	GV_CHECK(swaytext_move(12, 25, out, sizeof(out)) == ERR_OK
		&& strcmp(out, "[con_id=12] move container to workspace number 25")
		== 0, "B11 move");
	GV_CHECK(swaytext_take(7, out, sizeof(out)) == ERR_OK
		&& strcmp(out, "move container to workspace number 7; workspace "
			"number 7") == 0, "B14 take and follow");
	GV_CHECK(swaytext_switch(3, tiny, sizeof(tiny)) == ERR_NO_SPACE,
		"B11 too small");
}

/* B12, B13: a sticky window, and whole tiles moved */
static void	test_tiles(void)
{
	t_json	json;
	char	out[256];
	char	small[40];

	json = json_over("{\"type\":\"root\",\"focus\":[1],\"nodes\":[{"
			"\"id\":1,\"name\":\"OUT-0\",\"current_workspace\":\"1\","
			"\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},"
			"\"nodes\":[{\"name\":\"1\",\"num\":1,\"nodes\":["
			"{\"id\":11,\"pid\":1,\"app_id\":\"a\",\"nodes\":[]},"
			"{\"id\":12,\"pid\":1,\"app_id\":\"b\",\"nodes\":[]}],"
			"\"floating_nodes\":[{\"id\":13,\"pid\":1,\"app_id\":\"c\","
			"\"sticky\":true,\"nodes\":[]}]},{\"name\":\"2\",\"num\":2,"
			"\"nodes\":[],\"floating_nodes\":[]}]}]}", TEST_TOKEN_CAP);
	GV_CHECK(swaytext_tree(&json, &g_tree) == ERR_OK
		&& g_tree.window_count == 3 && g_tree.windows[2].is_sticky
		&& !g_tree.windows[0].is_sticky, "B12 sticky read");
	GV_CHECK(swaytext_move_tile(&g_tree, 1, 4, out, sizeof(out)) == ERR_OK
		&& strcmp(out, "[con_id=11] move container to workspace number 4; "
			"[con_id=12] move container to workspace number 4") == 0,
		"B13 every window but the sticky one");
	GV_CHECK(swaytext_move_tile(&g_tree, 2, 4, out, sizeof(out))
		== ERR_NOT_FOUND && out[0] == '\0', "B13 an empty tile");
	GV_CHECK(swaytext_move_tile(&g_tree, 1, 1, out, sizeof(out))
		== ERR_NOT_FOUND, "B13 onto itself");
	GV_CHECK(swaytext_move_tile(&g_tree, 1, 4, small, sizeof(small))
		== ERR_NO_SPACE && small[0] == '\0', "B13 too long");
}

int	main(void)
{
	test_tree();
	test_limits();
	test_background();
	test_commands();
	test_tiles();
	return (gv_done());
}
