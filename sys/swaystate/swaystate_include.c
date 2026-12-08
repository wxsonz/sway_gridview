/* sys/swaystate/swaystate_include.c: the config with each `include` line
** replaced by the files it names, in place, so what an included file sets
** counts where sway counts it (huewire keeps its colours, the background
** among them, in one). sys/swaystate/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/swaystate/swaystate.h"

#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the text being built, malloc'd and grown as it goes */
typedef struct s_text
{
	char	*s;
	size_t	len;
	size_t	cap;
}	t_text;

static t_err	add(t_text *t, const char *s, size_t n);
static t_err	add_file(t_text *t, const char *path);
static t_err	add_include(t_text *t, const char *line, size_t n);
static size_t	include_at(const char *line, size_t n);

t_err	swaystate_include(const char *config, char **out)
{
	t_text		t;
	size_t		n;
	t_err		err;

	t = (t_text){NULL, 0, 0};
	err = add(&t, "", 0);
	while (err == ERR_OK && *config != '\0')
	{
		n = strcspn(config, "\n");
		if (include_at(config, n) > 0)
			err = add_include(&t, config, n);
		else
			err = add(&t, config, n);
		if (err == ERR_OK)
			err = add(&t, "\n", 1);
		config += n + (config[n] == '\n');
	}
	if (err != ERR_OK)
		free(t.s);
	*out = err == ERR_OK ? t.s : NULL;
	return (err);
}

/* where the path starts when the line is `include <path>`, else 0 */
static size_t	include_at(const char *line, size_t n)
{
	size_t	i;

	i = strspn(line, " \t");
	if (n < i + 8 || strncmp(line + i, "include", 7) != 0
		|| (line[i + 7] != ' ' && line[i + 7] != '\t'))
		return (0);
	i += 7;
	while (i < n && (line[i] == ' ' || line[i] == '\t'))
		i++;
	return (i < n ? i : 0);
}

/* every file the path's pattern names, in glob's order. A path from the
** config's own folder (relative) isn't followed: we don't know the folder */
static t_err	add_include(t_text *t, const char *line, size_t n)
{
	char	path[4096];
	size_t	from;
	size_t	len;
	glob_t	g;
	t_err	err;

	from = include_at(line, n);
	len = n - from;
	while (len > 0 && strchr(" \t\r", line[from + len - 1]) != NULL)
		len--;
	if (len >= 2 && strchr("\"'", line[from]) != NULL
		&& line[from + len - 1] == line[from])
	{
		from++;
		len -= 2;
	}
	if (len == 0 || len >= sizeof(path)
		|| (line[from] != '/' && line[from] != '~'))
		return (ERR_OK);
	memcpy(path, line + from, len);
	path[len] = '\0';
	err = ERR_OK;
	if (glob(path, GLOB_TILDE, NULL, &g) != 0)
		return (ERR_OK);
	for (size_t i = 0; err == ERR_OK && i < g.gl_pathc; i++)
		err = add_file(t, g.gl_pathv[i]);
	globfree(&g);
	return (err);
}

/* the file's text and a newline; one that can't be read adds nothing */
static t_err	add_file(t_text *t, const char *path)
{
	char	buf[4096];
	FILE	*f;
	size_t	got;
	t_err	err;

	f = fopen(path, "r");
	if (f == NULL)
		return (ERR_OK);
	err = ERR_OK;
	got = sizeof(buf);
	while (err == ERR_OK && got == sizeof(buf))
	{
		got = fread(buf, 1, sizeof(buf), f);
		err = add(t, buf, got);
	}
	fclose(f);
	if (err == ERR_OK)
		err = add(t, "\n", 1);
	return (err);
}

static t_err	add(t_text *t, const char *s, size_t n)
{
	char	*grown;
	size_t	cap;

	if (t->len + n + 1 > SWAYSTATE_REPLY_CAP)
		return (ERR_NO_SPACE);
	if (t->len + n + 1 > t->cap)
	{
		cap = (t->len + n + 1) * 2;
		grown = realloc(t->s, cap);
		if (grown == NULL)
			return (ERR_NO_SPACE);
		t->s = grown;
		t->cap = cap;
	}
	memcpy(t->s + t->len, s, n);
	t->len += n;
	t->s[t->len] = '\0';
	return (ERR_OK);
}
