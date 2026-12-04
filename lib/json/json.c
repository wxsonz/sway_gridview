/* lib/json/json.c: tokenizes JSON text (RFC 8259) into a fixed array, and
** reads strings and numbers out of tokens. lib/json/CONTRACT.md */
#include "lib/json/json.h"

#include <string.h>

typedef struct s_reader
{
	t_json	*json;
	size_t	at;
}	t_reader;

static t_json_err	read_value(t_reader *rd, int32_t depth);
static t_json_err	read_container(t_reader *rd, int32_t self,
						int32_t depth);
static t_json_err	read_string(t_reader *rd);
static t_json_err	read_number(t_reader *rd);
static t_json_err	read_word(t_reader *rd, const char *word,
						t_json_kind kind);
static int32_t		token_add(t_reader *rd, t_json_kind kind);
static void			skip_space(t_reader *rd);
static size_t		utf8_put(char *out, uint32_t code);
static uint32_t		hex4(const char *s);

/* the whole text must be one value, with only space around it */
t_json_err	json_parse(t_json *json)
{
	t_reader	rd;
	t_json_err	err;

	rd.json = json;
	rd.at = 0;
	json->count = 0;
	/* 1. one value */
	err = read_value(&rd, 0);
	if (err != JSON_OK)
		return (err);
	/* 2. nothing after it */
	skip_space(&rd);
	if (rd.at != json->len)
		return (JSON_BAD);
	return (JSON_OK);
}

/* the value of key in the object at index object, or -1 */
int32_t	json_get(const t_json *json, int32_t object, const char *key)
{
	int32_t	at;
	int32_t	member;
	size_t	key_len;

	if (object < 0 || json->tokens[object].kind != JSON_OBJECT)
		return (-1);
	key_len = strlen(key);
	at = object + 1;
	for (member = 0; member < json->tokens[object].size; member++)
	{
		const t_json_token	*name = &json->tokens[at];

		if ((size_t)(name->end - name->start) == key_len
			&& memcmp(json->text + name->start, key, key_len) == 0)
			return (at + 1);
		at = json->tokens[at + 1].next;
	}
	return (-1);
}

/* the n-th element of the array at index array, or -1 */
int32_t	json_at(const t_json *json, int32_t array, int32_t n)
{
	int32_t	at;
	int32_t	i;

	if (array < 0 || json->tokens[array].kind != JSON_ARRAY
		|| n < 0 || n >= json->tokens[array].size)
		return (-1);
	at = array + 1;
	for (i = 0; i < n; i++)
		at = json->tokens[at].next;
	return (at);
}

/* the string at index at, unescaped and NUL-ended; JSON_FULL when it
** doesn't fit (out then holds as much as fits) */
t_json_err	json_string(const t_json *json, int32_t at, char *out,
				size_t cap)
{
	const t_json_token	*tok;
	size_t				o;
	int32_t				i;

	if (at < 0 || json->tokens[at].kind != JSON_STRING || cap == 0)
		return (JSON_BAD);
	tok = &json->tokens[at];
	o = 0;
	i = tok->start;
	while (i < tok->end)
	{
		char		tmp[4];
		size_t		n;
		const char	*src = json->text;

		/* 1. one plain byte, or one escape into tmp */
		n = 1;
		tmp[0] = src[i];
		if (src[i] == '\\')
		{
			const char	*from = "\"\\/bfnrt";
			const char	*to = "\"\\/\b\f\n\r\t";
			const char	*hit = strchr(from, src[i + 1]);

			if (hit != NULL)
			{
				tmp[0] = to[hit - from];
				i += 2;
			}
			else
			{
				uint32_t	code;
				uint32_t	low;

				/* \uXXXX, maybe a surrogate pair; read_string
				** already checked the hex digits */
				code = hex4(src + i + 2);
				i += 6;
				if (code >= 0xD800 && code < 0xDC00 && i + 6 <= tok->end
					&& src[i] == '\\' && src[i + 1] == 'u')
				{
					low = hex4(src + i + 2);
					if (low >= 0xDC00 && low < 0xE000)
					{
						code = 0x10000 + ((code - 0xD800) << 10)
							+ (low - 0xDC00);
						i += 6;
					}
				}
				n = utf8_put(tmp, code);
			}
		}
		else
			i++;
		/* 2. into out, leaving room for the NUL */
		if (o + n >= cap)
		{
			out[o] = '\0';
			return (JSON_FULL);
		}
		memcpy(out + o, tmp, n);
		o += n;
	}
	out[o] = '\0';
	return (JSON_OK);
}

/* the number at index at; read by hand, since strtod follows the locale
** and a Qt program sets one */
t_json_err	json_number(const t_json *json, int32_t at, double *out)
{
	const char	*s;
	int32_t		i;
	int32_t		end;
	double		value;
	double		sign;

	if (at < 0 || json->tokens[at].kind != JSON_NUMBER)
		return (JSON_BAD);
	s = json->text;
	i = json->tokens[at].start;
	end = json->tokens[at].end;
	value = 0;
	sign = 1;
	/* 1. sign and whole part */
	if (s[i] == '-')
	{
		sign = -1;
		i++;
	}
	while (i < end && s[i] >= '0' && s[i] <= '9')
		value = value * 10 + (s[i++] - '0');
	/* 2. fraction */
	if (i < end && s[i] == '.')
	{
		double	scale;

		scale = 0.1;
		for (i++; i < end && s[i] >= '0' && s[i] <= '9'; i++)
		{
			value += (s[i] - '0') * scale;
			scale /= 10;
		}
	}
	/* 3. exponent */
	if (i < end && (s[i] == 'e' || s[i] == 'E'))
	{
		int32_t	exp;
		int32_t	exp_sign;

		exp = 0;
		exp_sign = 1;
		i++;
		if (s[i] == '-' || s[i] == '+')
			exp_sign = s[i++] == '-' ? -1 : 1;
		while (i < end && exp < 400)
			exp = exp * 10 + (s[i++] - '0');
		for (; exp > 0; exp--)
			value = exp_sign > 0 ? value * 10 : value / 10;
	}
	*out = sign * value;
	return (JSON_OK);
}

static t_json_err	read_value(t_reader *rd, int32_t depth)
{
	char	c;
	int32_t	self;

	skip_space(rd);
	if (rd->at >= rd->json->len)
		return (JSON_BAD);
	c = rd->json->text[rd->at];
	if (c == '{' || c == '[')
	{
		if (depth >= JSON_DEPTH_CAP)
			return (JSON_FULL);
		self = token_add(rd, c == '{' ? JSON_OBJECT : JSON_ARRAY);
		if (self < 0)
			return (JSON_FULL);
		return (read_container(rd, self, depth));
	}
	if (c == '"')
		return (read_string(rd));
	if (c == '-' || (c >= '0' && c <= '9'))
		return (read_number(rd));
	if (c == 't')
		return (read_word(rd, "true", JSON_TRUE));
	if (c == 'f')
		return (read_word(rd, "false", JSON_FALSE));
	if (c == 'n')
		return (read_word(rd, "null", JSON_NULL));
	return (JSON_BAD);
}

/* the members of the object or array whose token is self; rd->at is on
** its opening bracket */
static t_json_err	read_container(t_reader *rd, int32_t self,
						int32_t depth)
{
	t_json		*json;
	char		close;

	json = rd->json;
	close = json->text[rd->at] == '{' ? '}' : ']';
	rd->at++;
	skip_space(rd);
	/* 1. empty */
	if (rd->at < json->len && json->text[rd->at] == close)
	{
		rd->at++;
		json->tokens[self].end = (int32_t)rd->at;
		json->tokens[self].next = json->count;
		return (JSON_OK);
	}
	/* 2. members, separated by commas */
	while (1)
	{
		t_json_err	err;

		if (close == '}')
		{
			skip_space(rd);
			if (rd->at >= json->len || json->text[rd->at] != '"')
				return (JSON_BAD);
			err = read_string(rd);
			if (err != JSON_OK)
				return (err);
			skip_space(rd);
			if (rd->at >= json->len || json->text[rd->at] != ':')
				return (JSON_BAD);
			rd->at++;
		}
		err = read_value(rd, depth + 1);
		if (err != JSON_OK)
			return (err);
		json->tokens[self].size++;
		skip_space(rd);
		if (rd->at >= json->len)
			return (JSON_BAD);
		if (json->text[rd->at] == close)
			break ;
		if (json->text[rd->at] != ',')
			return (JSON_BAD);
		rd->at++;
	}
	/* 3. the closing bracket */
	rd->at++;
	json->tokens[self].end = (int32_t)rd->at;
	json->tokens[self].next = json->count;
	return (JSON_OK);
}

static t_json_err	read_string(t_reader *rd)
{
	t_json		*json;
	int32_t		self;

	json = rd->json;
	self = token_add(rd, JSON_STRING);
	if (self < 0)
		return (JSON_FULL);
	rd->at++;
	json->tokens[self].start = (int32_t)rd->at;
	while (rd->at < json->len && json->text[rd->at] != '"')
	{
		unsigned char	c;

		c = (unsigned char)json->text[rd->at];
		if (c < 0x20)
			return (JSON_BAD);
		if (c == '\\')
		{
			const char	*esc = "\"\\/bfnrtu";
			char		e;

			if (rd->at + 1 >= json->len)
				return (JSON_BAD);
			e = json->text[rd->at + 1];
			if (e == '\0' || strchr(esc, e) == NULL)
				return (JSON_BAD);
			if (e == 'u')
			{
				size_t	k;

				if (rd->at + 6 > json->len)
					return (JSON_BAD);
				for (k = 2; k < 6; k++)
				{
					char	h;

					h = json->text[rd->at + k];
					if (!((h >= '0' && h <= '9') || ((h | 32) >= 'a'
						&& (h | 32) <= 'f')))
						return (JSON_BAD);
				}
				rd->at += 4;
			}
			rd->at++;
		}
		rd->at++;
	}
	if (rd->at >= json->len)
		return (JSON_BAD);
	json->tokens[self].end = (int32_t)rd->at;
	json->tokens[self].next = json->count;
	rd->at++;
	return (JSON_OK);
}

static t_json_err	read_number(t_reader *rd)
{
	t_json		*json;
	int32_t		self;
	size_t		digits;

	json = rd->json;
	self = token_add(rd, JSON_NUMBER);
	if (self < 0)
		return (JSON_FULL);
	/* 1. sign, then digits with no leading zero */
	if (json->text[rd->at] == '-')
		rd->at++;
	digits = 0;
	while (rd->at < json->len && json->text[rd->at] >= '0'
		&& json->text[rd->at] <= '9')
	{
		rd->at++;
		digits++;
	}
	if (digits == 0 || (digits > 1 && json->text[rd->at - digits] == '0'))
		return (JSON_BAD);
	/* 2. a fraction and an exponent, each with at least one digit */
	if (rd->at < json->len && json->text[rd->at] == '.')
	{
		rd->at++;
		digits = 0;
		while (rd->at < json->len && json->text[rd->at] >= '0'
			&& json->text[rd->at] <= '9')
		{
			rd->at++;
			digits++;
		}
		if (digits == 0)
			return (JSON_BAD);
	}
	if (rd->at < json->len && (json->text[rd->at] | 32) == 'e')
	{
		rd->at++;
		if (rd->at < json->len && (json->text[rd->at] == '+'
			|| json->text[rd->at] == '-'))
			rd->at++;
		digits = 0;
		while (rd->at < json->len && json->text[rd->at] >= '0'
			&& json->text[rd->at] <= '9')
		{
			rd->at++;
			digits++;
		}
		if (digits == 0)
			return (JSON_BAD);
	}
	json->tokens[self].end = (int32_t)rd->at;
	json->tokens[self].next = json->count;
	return (JSON_OK);
}

static t_json_err	read_word(t_reader *rd, const char *word,
						t_json_kind kind)
{
	size_t	n;
	int32_t	self;

	n = strlen(word);
	if (rd->at + n > rd->json->len
		|| memcmp(rd->json->text + rd->at, word, n) != 0)
		return (JSON_BAD);
	self = token_add(rd, kind);
	if (self < 0)
		return (JSON_FULL);
	rd->at += n;
	rd->json->tokens[self].end = (int32_t)rd->at;
	rd->json->tokens[self].next = rd->json->count;
	return (JSON_OK);
}

/* a new token starting at rd->at, or -1 when the array is full */
static int32_t	token_add(t_reader *rd, t_json_kind kind)
{
	t_json_token	*tok;

	if (rd->json->count >= rd->json->cap)
		return (-1);
	tok = &rd->json->tokens[rd->json->count];
	tok->kind = kind;
	tok->start = (int32_t)rd->at;
	tok->end = (int32_t)rd->at;
	tok->size = 0;
	tok->next = rd->json->count + 1;
	rd->json->count++;
	return (rd->json->count - 1);
}

static void	skip_space(t_reader *rd)
{
	while (rd->at < rd->json->len && (rd->json->text[rd->at] == ' '
		|| rd->json->text[rd->at] == '\t' || rd->json->text[rd->at] == '\n'
		|| rd->json->text[rd->at] == '\r'))
		rd->at++;
}

/* code as UTF-8 into out (4 bytes room); returns the byte count */
static size_t	utf8_put(char *out, uint32_t code)
{
	if (code < 0x80)
	{
		out[0] = (char)code;
		return (1);
	}
	if (code < 0x800)
	{
		out[0] = (char)(0xC0 | (code >> 6));
		out[1] = (char)(0x80 | (code & 0x3F));
		return (2);
	}
	if (code < 0x10000)
	{
		out[0] = (char)(0xE0 | (code >> 12));
		out[1] = (char)(0x80 | ((code >> 6) & 0x3F));
		out[2] = (char)(0x80 | (code & 0x3F));
		return (3);
	}
	out[0] = (char)(0xF0 | (code >> 18));
	out[1] = (char)(0x80 | ((code >> 12) & 0x3F));
	out[2] = (char)(0x80 | ((code >> 6) & 0x3F));
	out[3] = (char)(0x80 | (code & 0x3F));
	return (4);
}

/* the four hex digits at s; read_string already checked them */
static uint32_t	hex4(const char *s)
{
	uint32_t	value;
	int32_t		k;

	value = 0;
	for (k = 0; k < 4; k++)
	{
		if (s[k] <= '9')
			value = value * 16 + (uint32_t)(s[k] - '0');
		else
			value = value * 16 + (uint32_t)((s[k] | 32) - 'a' + 10);
	}
	return (value);
}
