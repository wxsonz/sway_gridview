/* tests/lib/gvtest.h: checks for the C tests, and a skip.
** tests/lib/CONTRACT.md */
#ifndef GVTEST_H
# define GVTEST_H

# include <stdio.h>
# include <stdlib.h>
# include <string.h>

static int	g_gv_failed;

# define GV_CHECK(cond, msg) gv_check_at((cond), (msg), __FILE__, __LINE__)

static inline void	gv_check_at(int ok, const char *msg, const char *file,
						int line)
{
	if (ok)
		return ;
	fprintf(stderr, "%s:%d: FAIL: %s\n", file, line, msg);
	g_gv_failed++;
}

/* two doubles within a hundredth of a pixel */
static inline int	gv_near(double a, double b)
{
	return (a - b < 0.01 && b - a < 0.01);
}

static inline void	gv_skip(const char *msg)
{
	printf("skipped: %s\n", msg);
	exit(77);
}

static inline int	gv_done(void)
{
	if (g_gv_failed)
		fprintf(stderr, "%d check(s) failed\n", g_gv_failed);
	return (g_gv_failed != 0);
}

#endif
