/* tests/sys/exec/exec_test.c: sys/exec's B1-B4. sys/exec/CONTRACT.md */
#define _POSIX_C_SOURCE 200809L
#include "sys/exec/exec.h"
#include "gvtest.h"

#include <unistd.h>

int	main(void)
{
	char		path[] = "/tmp/gv-exec-XXXXXX";
	char		text[256];
	const char	*fail[] = {"sh", "-c", "exit 3", NULL};
	const char	*none[] = {"gridview-no-such-program", NULL};
	int			fd;
	int			status;
	ssize_t		n;

	/* B4 */
	unsetenv("GRIDVIEW_RECORD");
	GV_CHECK(!exec_record("x"), "B4 not recording");
	/* B2 */
	GV_CHECK(exec_run(fail, &status) == ERR_OK && status == 3, "B2 status");
	/* B3 */
	GV_CHECK(exec_run(none, &status) == ERR_NOT_FOUND, "B3 missing");
	/* B1 */
	fd = mkstemp(path);
	setenv("GRIDVIEW_RECORD", path, 1);
	GV_CHECK(exec_run(fail, &status) == ERR_OK && status == 0, "B1 run");
	GV_CHECK(exec_spawn(none) == ERR_OK, "B1 spawn");
	n = read(fd, text, sizeof(text) - 1);
	text[n > 0 ? n : 0] = '\0';
	GV_CHECK(strcmp(text, "run: sh -c exit 3\n"
		"spawn: gridview-no-such-program\n") == 0, "B1 the record");
	close(fd);
	unlink(path);
	return (gv_done());
}
