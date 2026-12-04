/* tests/sys/notify/notify_test.c: sys/notify's B1 and B2.
** sys/notify/CONTRACT.md */
#define _POSIX_C_SOURCE 200809L
#include "sys/notify/notify.h"
#include "gvtest.h"

#include <unistd.h>

int	main(void)
{
	char			path[] = "/tmp/gv-notify-XXXXXX";
	char			text[256];
	ssize_t			n;
	int				fd;

	/* B1, B2; B3 isn't run: unrecorded, it would ping the real HUD */
	fd = mkstemp(path);
	setenv("GRIDVIEW_RECORD", path, 1);
	notify_bar();
	notify_hud(true, "eDP-2");
	notify_hud(false, "a b");
	n = read(fd, text, sizeof(text) - 1);
	text[n > 0 ? n : 0] = '\0';
	GV_CHECK(strcmp(text, "run: pkill -USR1 -x sway-status\n"
		"hud: POST /vis?grid=1&s=eDP-2\nhud: POST /vis?grid=0&s=a%20b\n")
		== 0, "B1 B2 the record");
	close(fd);
	unlink(path);
	return (gv_done());
}
