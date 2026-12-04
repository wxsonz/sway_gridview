/* core/swaytext/swaytext_background.c: which background sway's config
** gives an output ("output <name> bg <file|colour> <mode> [fallback]").
** core/swaytext/CONTRACT.md */
#include "core/swaytext/swaytext.h"

#include <stdio.h>
#include <string.h>

#define BG_VAR_CAP 64
#define BG_NAME_CAP 64
#define BG_VALUE_CAP 512
#define BG_LINE_CAP 4096
#define BG_WORD_CAP 48
#define BG_DEPTH_CAP 8

/* the $variables set so far */
typedef struct s_vars
{
	char	name[BG_VAR_CAP][BG_NAME_CAP];
	char	value[BG_VAR_CAP][BG_VALUE_CAP];
	int32_t	count;
}	t_vars;

/* one line cut into words, in place */
typedef struct s_words
{
	char	text[BG_LINE_CAP];
	char	*word[BG_WORD_CAP];
	int32_t	count;
}	t_words;

/* what is looked for, and the best line found so far for each kind of
** target: the output by name, or "*" */
typedef struct s_find
{
	const char		*output;
	const char		*home;
	t_background	named;
	bool			has_named;
	t_background	any;
	bool			has_any;
}	t_find;

static size_t	next_line(const char *config, size_t at, char *out);
static void		expand(const t_vars *vars, const char *line, char *out);
static void		split(const char *line, t_words *words);
static void		set_var(t_vars *vars, const t_words *words);
static void		read_output(const t_words *words, int32_t from,
					const char *target, t_find *find);
static bool		read_bg(const t_words *words, int32_t at, const char *home,
					t_background *bg);
static uint32_t	read_colour(const char *text);

void	swaytext_background(const char *config, const char *output,
			const char *home, t_background *bg)
{
	t_vars	vars;
	t_find	find;
	char	block[BG_DEPTH_CAP][GV_NAME_CAP];
	int32_t	depth;
	size_t	at;

	vars.count = 0;
	memset(&find, 0, sizeof(find));
	find.output = output;
	find.home = home;
	depth = 0;
	at = 0;
	/* 1. each line, with its $variables replaced, as words */
	while (config[at] != '\0')
	{
		char	raw[BG_LINE_CAP];
		char	line[BG_LINE_CAP];
		t_words	words;

		at = next_line(config, at, raw);
		if (strncmp(raw, "set ", 4) == 0)
			strcpy(line, raw);
		else
			expand(&vars, raw, line);
		split(line, &words);
		if (words.count == 0 || words.word[0][0] == '#')
			continue ;
		/* 2. blocks: remember which output an "output X {" is for */
		if (strcmp(words.word[words.count - 1], "{") == 0)
		{
			if (depth < BG_DEPTH_CAP)
			{
				block[depth][0] = '\0';
				if (strcmp(words.word[0], "output") == 0 && words.count == 3
					&& strlen(words.word[1]) < GV_NAME_CAP)
					strcpy(block[depth], words.word[1]);
			}
			depth++;
			continue ;
		}
		if (strcmp(words.word[0], "}") == 0)
		{
			if (depth > 0)
				depth--;
			continue ;
		}
		/* 3. a line inside "output X { }", or one at the top */
		if (depth > 0)
		{
			if (depth <= BG_DEPTH_CAP && block[depth - 1][0] != '\0')
				read_output(&words, 0, block[depth - 1], &find);
		}
		else if (strcmp(words.word[0], "set") == 0)
			set_var(&vars, &words);
		else if (strcmp(words.word[0], "output") == 0 && words.count >= 3)
			read_output(&words, 2, words.word[1], &find);
	}
	/* 4. by name beats "*"; else black */
	memset(bg, 0, sizeof(*bg));
	bg->mode = BG_SOLID_COLOR;
	if (find.has_named)
		*bg = find.named;
	else if (find.has_any)
		*bg = find.any;
}

/* one config line from config[at] into out, a trailing backslash joining
** the next; returns where the line after it starts */
static size_t	next_line(const char *config, size_t at, char *out)
{
	size_t	o;

	o = 0;
	while (config[at] != '\0' && config[at] != '\n')
	{
		if (config[at] == '\\' && config[at + 1] == '\n')
		{
			at += 2;
			continue ;
		}
		if (o + 1 < BG_LINE_CAP)
			out[o++] = config[at];
		at++;
	}
	out[o] = '\0';
	if (config[at] == '\n')
		at++;
	return (at);
}

/* line with each $name replaced by its value, the longest name first,
** as sway does */
static void	expand(const t_vars *vars, const char *line, char *out)
{
	size_t	o;
	size_t	i;

	o = 0;
	i = 0;
	while (line[i] != '\0' && o + 1 < BG_LINE_CAP)
	{
		int32_t	best;
		size_t	best_len;
		int32_t	v;

		best = -1;
		best_len = 0;
		if (line[i] == '$')
		{
			for (v = 0; v < vars->count; v++)
			{
				size_t	n;

				n = strlen(vars->name[v]);
				if (n > best_len && strncmp(line + i, vars->name[v], n) == 0)
				{
					best = v;
					best_len = n;
				}
			}
		}
		if (best < 0)
		{
			out[o++] = line[i++];
			continue ;
		}
		o += (size_t)snprintf(out + o, BG_LINE_CAP - o, "%s",
				vars->value[best]);
		if (o >= BG_LINE_CAP)
			o = BG_LINE_CAP - 1;
		i += best_len;
	}
	out[o] = '\0';
}

/* words split on spaces and tabs; "..." and '...' keep spaces, and a
** backslash keeps the next byte */
static void	split(const char *line, t_words *words)
{
	size_t	i;
	size_t	o;

	words->count = 0;
	i = 0;
	o = 0;
	while (line[i] != '\0' && words->count < BG_WORD_CAP)
	{
		char	quote;

		/* 1. skip the space before a word */
		while (line[i] == ' ' || line[i] == '\t')
			i++;
		if (line[i] == '\0')
			break ;
		/* 2. the word, quotes taken off */
		words->word[words->count++] = &words->text[o];
		quote = '\0';
		while (line[i] != '\0'
			&& (quote != '\0' || (line[i] != ' ' && line[i] != '\t')))
		{
			if (quote == '\0' && (line[i] == '"' || line[i] == '\''))
				quote = line[i];
			else if (quote != '\0' && line[i] == quote)
				quote = '\0';
			else
			{
				if (line[i] == '\\' && line[i + 1] != '\0')
					i++;
				words->text[o++] = line[i];
			}
			i++;
		}
		words->text[o++] = '\0';
	}
}

/* "set $name value...": the value is the rest of the line */
static void	set_var(t_vars *vars, const t_words *words)
{
	char	*value;
	size_t	used;
	int32_t	slot;
	int32_t	w;

	if (words->count < 3 || words->word[1][0] != '$'
		|| strlen(words->word[1]) >= BG_NAME_CAP)
		return ;
	/* 1. the same name again replaces it, else a new slot */
	for (slot = 0; slot < vars->count; slot++)
	{
		if (strcmp(vars->name[slot], words->word[1]) == 0)
			break ;
	}
	if (slot == BG_VAR_CAP)
		return ;
	if (slot == vars->count)
		vars->count++;
	strcpy(vars->name[slot], words->word[1]);
	/* 2. the words after it, joined by spaces */
	value = vars->value[slot];
	used = 0;
	value[0] = '\0';
	for (w = 2; w < words->count && used < BG_VALUE_CAP; w++)
	{
		used += (size_t)snprintf(value + used, BG_VALUE_CAP - used, "%s%s",
				w > 2 ? " " : "", words->word[w]);
	}
}

/* the output subcommands from word from on; each "bg" (or "background")
** found replaces what is kept for its kind of target */
static void	read_output(const t_words *words, int32_t from,
				const char *target, t_find *find)
{
	bool	is_named;
	int32_t	w;

	is_named = strcmp(target, find->output) == 0;
	if (!is_named && strcmp(target, "*") != 0)
		return ;
	for (w = from; w < words->count; w++)
	{
		t_background	bg;

		if (strcmp(words->word[w], "bg") != 0
			&& strcmp(words->word[w], "background") != 0)
			continue ;
		if (!read_bg(words, w, find->home, &bg))
			continue ;
		if (is_named)
		{
			find->named = bg;
			find->has_named = true;
		}
		else
		{
			find->any = bg;
			find->has_any = true;
		}
	}
}

/* "bg <colour> solid_color" or "bg <file> <mode> [<fallback colour>]",
** "bg" being word at; false when the words after it don't fit */
static bool	read_bg(const t_words *words, int32_t at, const char *home,
				t_background *bg)
{
	const char	*mode_names[BG_MODE_COUNT];
	const char	*what;
	const char	*mode;
	int32_t		m;

	mode_names[BG_SOLID_COLOR] = "solid_color";
	mode_names[BG_FILL] = "fill";
	mode_names[BG_FIT] = "fit";
	mode_names[BG_STRETCH] = "stretch";
	mode_names[BG_CENTER] = "center";
	mode_names[BG_TILE] = "tile";
	if (at + 2 >= words->count)
		return (false);
	what = words->word[at + 1];
	mode = words->word[at + 2];
	memset(bg, 0, sizeof(*bg));
	/* 1. the mode */
	for (m = 0; m < BG_MODE_COUNT; m++)
	{
		if (strcmp(mode, mode_names[m]) == 0)
			break ;
	}
	if (m == BG_MODE_COUNT)
		return (false);
	bg->mode = (t_bg_mode)m;
	/* 2. a colour, or a file and maybe a fallback colour */
	if (bg->mode == BG_SOLID_COLOR)
	{
		bg->colour_rgb = read_colour(what);
		return (true);
	}
	if (at + 3 < words->count && words->word[at + 3][0] == '#')
		bg->colour_rgb = read_colour(words->word[at + 3]);
	if (strncmp(what, "~/", 2) == 0)
	{
		if ((size_t)snprintf(bg->path, GV_PATH_CAP, "%s%s", home, what + 1)
			>= GV_PATH_CAP)
			return (false);
	}
	else if (strlen(what) < GV_PATH_CAP)
		strcpy(bg->path, what);
	else
		return (false);
	return (true);
}

/* "#rrggbb" or "#rrggbbaa" as 0xrrggbb; black when it isn't one */
static uint32_t	read_colour(const char *text)
{
	uint32_t	value;
	size_t		n;
	size_t		i;

	n = strlen(text);
	if (text[0] != '#' || (n != 7 && n != 9))
		return (0);
	value = 0;
	for (i = 1; i < 7; i++)
	{
		char	c;

		c = text[i] | 32;
		if (c >= '0' && c <= '9')
			value = value * 16 + (uint32_t)(c - '0');
		else if (c >= 'a' && c <= 'f')
			value = value * 16 + (uint32_t)(c - 'a' + 10);
		else
			return (0);
	}
	return (value);
}
