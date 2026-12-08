/* tests/sys/swaystate/swaystate_test.c: sys/swaystate's B4 (no sway needed).
** sys/swaystate/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/swaystate/swaystate.h"
#include "core/swaytext/swaytext.h"
#include "gvtest.h"

#include <unistd.h>

static void	put(const char *dir, const char *name, const char *text)
{
	char	path[512];
	FILE	*f;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	f = fopen(path, "w");
	fputs(text, f);
	fclose(f);
}

/* the background `output X` gets from config, includes read in */
static t_background	bg_with_includes(const char *config)
{
	t_background	bg;
	char			*whole;

	memset(&bg, 0, sizeof(bg));
	if (swaystate_include(config, &whole) != ERR_OK)
		return (bg);
	swaytext_background(whole, "X", "/home", &bg);
	free(whole);
	return (bg);
}

int	main(void)
{
	char			dir[] = "/tmp/gv-swaystate-XXXXXX";
	char			config[1024];
	char			*whole;
	t_background	bg;

	mkdtemp(dir);
	put(dir, "huewire.conf", "client.focused #00c172\n"
		"output * bg #151144 solid_color");
	put(dir, "g1.conf", "set $a 1\n");
	put(dir, "g2.conf", "set $b 2\n");
	snprintf(config, sizeof(config), "output * bg #1d1e1d solid_color\n"
		"include %s/huewire.conf\n", dir);
	bg = bg_with_includes(config);
	GV_CHECK(bg.colour_rgb == 0x151144, "B4 an included later bg wins");
	snprintf(config, sizeof(config), "  include \"%s/huewire.conf\"  \n"
		"output * bg #1d1e1d solid_color\n", dir);
	bg = bg_with_includes(config);
	GV_CHECK(bg.colour_rgb == 0x1d1e1d, "B4 a later bg in the config wins");
	snprintf(config, sizeof(config), "bar {\n}\ninclude %s/g*.conf\n"
		"include %s/missing.conf\ninclude relative.conf\nincluded x\n",
		dir, dir);
	GV_CHECK(swaystate_include(config, &whole) == ERR_OK, "B4 include ok");
	GV_CHECK(whole != NULL && strcmp(whole, "bar {\n}\nset $a 1\n\n"
		"set $b 2\n\n\n\n\nincluded x\n") == 0,
		"B4 glob, missing, relative, other lines");
	free(whole);
	snprintf(config, sizeof(config), "%s/g1.conf", dir);
	unlink(config);
	snprintf(config, sizeof(config), "%s/g2.conf", dir);
	unlink(config);
	snprintf(config, sizeof(config), "%s/huewire.conf", dir);
	unlink(config);
	rmdir(dir);
	return (gv_done());
}
