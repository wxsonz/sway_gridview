/* tests/core/settings/settings_test.c: core/settings' B1-B9.
** core/settings/CONTRACT.md */
#include "core/settings/settings.h"
#include "gvtest.h"

static int	take(t_settings *s, const char *flag, const char *value)
{
	const char	*argv[2];

	argv[0] = flag;
	argv[1] = value;
	return (settings_take(s, value != NULL ? 2 : 1, argv, 0));
}

int	main(void)
{
	t_settings	s;
	t_settings	before;
	char		long_name[GV_NAME_CAP + 1];

	/* B1 */
	settings_default(&s);
	GV_CHECK(settings_finish(&s) == ERR_OK && s.columns == 5 && s.rows == 5
		&& s.count == 25 && s.animation_ms == 200
		&& s.allowed_output[0] == '\0', "B1 defaults");
	/* B2 */
	GV_CHECK(take(&s, "--columns", "4") == 2 && s.columns == 4, "B2 columns");
	GV_CHECK(take(&s, "--rows", "3") == 2 && s.rows == 3, "B2 rows");
	GV_CHECK(take(&s, "--count", "10") == 2 && s.count == 10, "B2 count");
	GV_CHECK(take(&s, "--animation-ms", "0") == 2 && s.animation_ms == 0,
		"B2 animation");
	GV_CHECK(take(&s, "--allowed-output", "eDP-2") == 2
		&& strcmp(s.allowed_output, "eDP-2") == 0, "B2 output");
	/* B3 */
	before = s;
	GV_CHECK(take(&s, "--columns", NULL) == -1, "B3 missing value");
	GV_CHECK(take(&s, "--columns", "0") == -1, "B3 below range");
	GV_CHECK(take(&s, "--columns", "10") == -1, "B3 above range");
	GV_CHECK(take(&s, "--rows", "2x") == -1, "B3 not a number");
	GV_CHECK(take(&s, "--animation-ms", "-1") == -1, "B3 negative");
	GV_CHECK(take(&s, "--count", "") == -1, "B3 empty");
	GV_CHECK(memcmp(&s, &before, sizeof(s)) == 0, "B3 nothing changed");
	/* B4 */
	GV_CHECK(take(&s, "--json", NULL) == 0 && take(&s, "toggle", NULL) == 0,
		"B4 not ours");
	/* B5 */
	settings_default(&s);
	s.columns = 3;
	s.rows = 3;
	s.count = 10;
	GV_CHECK(settings_finish(&s) == ERR_BAD_INPUT, "B5 too many tiles");
	s.count = 0;
	GV_CHECK(settings_finish(&s) == ERR_OK && s.count == 9, "B5 all tiles");
	/* B6 */
	GV_CHECK(settings_allows(&s, "DP-1"), "B6 any output");
	strcpy(s.allowed_output, "eDP-2");
	GV_CHECK(settings_allows(&s, "eDP-2") && !settings_allows(&s, "DP-1"),
		"B6 only eDP-2");
	/* B7 */
	memset(long_name, 'a', GV_NAME_CAP);
	long_name[GV_NAME_CAP] = '\0';
	GV_CHECK(take(&s, "--allowed-output", long_name) == -1, "B7 long name");
	/* B8 */
	settings_default(&s);
	GV_CHECK(settings_opacity(&s, "a.b") == 100, "B8 none given");
	GV_CHECK(take(&s, "--window-opacity", "a.b=95") == 2
		&& settings_opacity(&s, "a.b") == 95
		&& settings_opacity(&s, "c") == 100, "B8 one app");
	GV_CHECK(take(&s, "--window-opacity", "a.b=80") == 2
		&& settings_opacity(&s, "a.b") == 80 && s.opacity_count == 1,
		"B8 the same app replaced");
	GV_CHECK(take(&s, "--window-opacity", "x=y=50") == 2
		&& settings_opacity(&s, "x=y") == 50, "B8 split at the last =");
	/* B9 */
	char	text[GV_NAME_CAP + 8];
	int		i;

	before = s;
	GV_CHECK(take(&s, "--window-opacity", "a.b") == -1, "B9 no =");
	GV_CHECK(take(&s, "--window-opacity", "=50") == -1, "B9 no app");
	GV_CHECK(take(&s, "--window-opacity", "a.b=0") == -1
		&& take(&s, "--window-opacity", "a.b=101") == -1
		&& take(&s, "--window-opacity", "a.b=") == -1, "B9 out of range");
	snprintf(text, sizeof(text), "%s=50", long_name);
	GV_CHECK(take(&s, "--window-opacity", text) == -1, "B9 long app id");
	GV_CHECK(memcmp(&s, &before, sizeof(s)) == 0, "B9 nothing changed");
	for (i = s.opacity_count; i < GV_OPACITY_CAP; i++)
	{
		snprintf(text, sizeof(text), "app%d=50", i);
		take(&s, "--window-opacity", text);
	}
	before = s;
	GV_CHECK(s.opacity_count == GV_OPACITY_CAP
		&& take(&s, "--window-opacity", "one.more=50") == -1
		&& memcmp(&s, &before, sizeof(s)) == 0, "B9 past the cap");
	GV_CHECK(take(&s, "--window-opacity", "a.b=60") == 2
		&& settings_opacity(&s, "a.b") == 60, "B9 a known app still fits");
	return (gv_done());
}
