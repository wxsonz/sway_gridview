/* lib/json/json.h: a JSON tokenizer into the caller's fixed token array,
** and readers for one token. Knows nothing of this project.
** lib/json/CONTRACT.md */
#ifndef JSON_H
# define JSON_H

# include <stddef.h>
# include <stdint.h>

# define JSON_DEPTH_CAP 64

typedef enum e_json_err
{
	JSON_OK,
	JSON_BAD,
	JSON_FULL,
	JSON_ERR_COUNT
}	t_json_err;

typedef enum e_json_kind
{
	JSON_OBJECT,
	JSON_ARRAY,
	JSON_STRING,
	JSON_NUMBER,
	JSON_TRUE,
	JSON_FALSE,
	JSON_NULL,
	JSON_KIND_COUNT
}	t_json_kind;

/* one value; an object's members are key, value, key, value, ... */
typedef struct s_json_token
{
	t_json_kind	kind;
	int32_t		start;
	int32_t		end;
	int32_t		size;
	int32_t		next;
}	t_json_token;

typedef struct s_json
{
	const char		*text;
	size_t			len;
	t_json_token	*tokens;
	int32_t			cap;
	int32_t			count;
}	t_json;

t_json_err	json_parse(t_json *json);
int32_t		json_get(const t_json *json, int32_t object, const char *key);
int32_t		json_at(const t_json *json, int32_t array, int32_t n);
t_json_err	json_string(const t_json *json, int32_t at, char *out,
				size_t cap);
t_json_err	json_number(const t_json *json, int32_t at, double *out);

#endif
