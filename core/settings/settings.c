/* core/settings/settings.c: reads --columns, --rows, --count,
** --animation-ms and --allowed-output. core/settings/CONTRACT.md */
#include "core/settings/settings.h"

#include <string.h>

typedef enum e_flag
{
	FLAG_COLUMNS,
	FLAG_ROWS,
	FLAG_COUNT,
	FLAG_ANIMATION_MS,
	FLAG_ALLOWED_OUTPUT,
	FLAG_COUNT_OF
}	t_flag;

/* each number flag's name and range; the output name is a string */
typedef struct s_flag_row
{
	const char	*name;
	int32_t		min;
	int32_t		max;
}	t_flag_row;

static const t_flag_row	FLAGS[FLAG_COUNT_OF] = {
	[FLAG_COLUMNS] = {"--columns", 1, 9},
	[FLAG_ROWS] = {"--rows", 1, 9},
	[FLAG_COUNT] = {"--count", 1, GV_TILE_CAP},
	[FLAG_ANIMATION_MS] = {"--animation-ms", 0, 5000},
	[FLAG_ALLOWED_OUTPUT] = {"--allowed-output", 0, 0},
};

static int	read_whole(const char *text, int32_t min, int32_t max,
				int32_t *out);

void	settings_default(t_settings *s)
{
	memset(s, 0, sizeof(*s));
	s->columns = 5;
	s->rows = 5;
	s->count = 0;
	s->animation_ms = 200;
}

int	settings_take(t_settings *s, int argc, const char *const *argv, int at)
{
	t_flag	flag;
	int32_t	value;

	/* 1. which flag */
	for (flag = 0; flag < FLAG_COUNT_OF; flag++)
	{
		if (strcmp(argv[at], FLAGS[flag].name) == 0)
			break ;
	}
	if (flag == FLAG_COUNT_OF)
		return (0);
	if (at + 1 >= argc)
		return (-1);
	/* 2. its value */
	if (flag == FLAG_ALLOWED_OUTPUT)
	{
		if (strlen(argv[at + 1]) >= GV_NAME_CAP)
			return (-1);
		strcpy(s->allowed_output, argv[at + 1]);
		return (2);
	}
	if (!read_whole(argv[at + 1], FLAGS[flag].min, FLAGS[flag].max, &value))
		return (-1);
	switch (flag)
	{
		case FLAG_COLUMNS:
			s->columns = value;
			break ;
		case FLAG_ROWS:
			s->rows = value;
			break ;
		case FLAG_COUNT:
			s->count = value;
			break ;
		case FLAG_ANIMATION_MS:
			s->animation_ms = value;
			break ;
		case FLAG_ALLOWED_OUTPUT:
		case FLAG_COUNT_OF:
			break ;
	}
	return (2);
}

t_err	settings_finish(t_settings *s)
{
	if (s->count == 0)
		s->count = s->columns * s->rows;
	if (s->count > s->columns * s->rows)
		return (ERR_BAD_INPUT);
	return (ERR_OK);
}

bool	settings_allows(const t_settings *s, const char *output)
{
	return (s->allowed_output[0] == '\0'
		|| strcmp(s->allowed_output, output) == 0);
}

/* text as a whole number in min..max; 0 when it isn't one */
static int	read_whole(const char *text, int32_t min, int32_t max,
				int32_t *out)
{
	int64_t	value;
	size_t	i;

	value = 0;
	if (text[0] == '\0' || strlen(text) > 6)
		return (0);
	for (i = 0; text[i] != '\0'; i++)
	{
		if (text[i] < '0' || text[i] > '9')
			return (0);
		value = value * 10 + (text[i] - '0');
	}
	if (value < min || value > max)
		return (0);
	*out = (int32_t)value;
	return (1);
}
