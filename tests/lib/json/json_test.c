/* tests/lib/json/json_test.c: lib/json's behaviours B1-B6.
** lib/json/CONTRACT.md */
#define _POSIX_C_SOURCE 200809L
#include "lib/json/json.h"
#include "gvtest.h"

#include <locale.h>

#define TEST_TOKEN_CAP 64

static t_json_err	parse(const char *text, t_json *json,
						t_json_token *tokens, int32_t cap)
{
	json->text = text;
	json->len = strlen(text);
	json->tokens = tokens;
	json->cap = cap;
	return (json_parse(json));
}

static void	test_values(void)
{
	t_json			json;
	t_json_token	tok[TEST_TOKEN_CAP];
	int32_t			arr;
	double			num;
	char			out[32];

	/* B1 */
	GV_CHECK(parse(" {\"a\": [1, -2.5e1, true], \"b\": {\"c\": null},"
		" \"d\": \"x\"} ", &json, tok, TEST_TOKEN_CAP) == JSON_OK, "B1 parse");
	GV_CHECK(json.count == 12, "B1 one token per value");
	arr = json_get(&json, 0, "a");
	GV_CHECK(arr == 2 && tok[arr].kind == JSON_ARRAY && tok[arr].size == 3,
		"B1 array a");
	GV_CHECK(json_number(&json, json_at(&json, arr, 1), &num) == JSON_OK
		&& num == -25.0, "B1 -2.5e1");
	GV_CHECK(tok[json_at(&json, arr, 2)].kind == JSON_TRUE, "B1 true");
	GV_CHECK(json_at(&json, arr, 3) == -1, "B1 past the end");
	GV_CHECK(tok[json_get(&json, json_get(&json, 0, "b"), "c")].kind
		== JSON_NULL, "B1 nested null");
	GV_CHECK(json_string(&json, json_get(&json, 0, "d"), out, sizeof(out))
		== JSON_OK && strcmp(out, "x") == 0, "B1 string after an object");
	GV_CHECK(json_get(&json, 0, "zz") == -1, "B1 missing key");
	GV_CHECK(tok[0].next == json.count, "B1 root next is the end");
}

static void	test_bad(void)
{
	t_json			json;
	t_json_token	tok[TEST_TOKEN_CAP];
	const char		*bad[] = {"[1,]", "nope", "\"a\x01\"", "\"\\q\"", "01",
		"[1] 2", "{\"a\" 1}", "\"\\u12g4\"", "", "[", "-", "1.", "{1:2}"};
	size_t			i;

	/* B2 */
	for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
	{
		GV_CHECK(parse(bad[i], &json, tok, TEST_TOKEN_CAP) == JSON_BAD,
			bad[i]);
	}
}

static void	test_full(void)
{
	t_json			json;
	t_json_token	tok[TEST_TOKEN_CAP + 1];
	char			deep[2 * JSON_DEPTH_CAP + 8];
	int32_t			i;

	/* B3: four values in a three-token array; the guard stays untouched */
	tok[3].kind = JSON_KIND_COUNT;
	GV_CHECK(parse("[1,2,3]", &json, tok, 3) == JSON_FULL, "B3 too many");
	GV_CHECK(tok[3].kind == JSON_KIND_COUNT, "B3 nothing past the array");
	for (i = 0; i <= JSON_DEPTH_CAP; i++)
		deep[i] = '[';
	for (i = 0; i <= JSON_DEPTH_CAP; i++)
		deep[JSON_DEPTH_CAP + 1 + i] = ']';
	deep[2 * JSON_DEPTH_CAP + 2] = '\0';
	GV_CHECK(parse(deep, &json, tok, TEST_TOKEN_CAP) == JSON_FULL,
		"B3 too deep");
}

static void	test_strings(void)
{
	t_json			json;
	t_json_token	tok[TEST_TOKEN_CAP];
	char			out[32];
	char			small[4];

	/* B4 */
	GV_CHECK(parse("\"a\\n\\\"\\u00e9\\ud83d\\ude00\"", &json, tok,
		TEST_TOKEN_CAP) == JSON_OK, "B4 parse");
	GV_CHECK(json_string(&json, 0, out, sizeof(out)) == JSON_OK
		&& strcmp(out, "a\n\"\xc3\xa9\xf0\x9f\x98\x80") == 0, "B4 escapes");
	/* B5 */
	GV_CHECK(parse("\"abcdef\"", &json, tok, TEST_TOKEN_CAP) == JSON_OK,
		"B5 parse");
	GV_CHECK(json_string(&json, 0, small, sizeof(small)) == JSON_FULL
		&& strcmp(small, "abc") == 0, "B5 prefix");
}

static void	test_locale(void)
{
	t_json			json;
	t_json_token	tok[TEST_TOKEN_CAP];
	double			num;

	/* B6: de_DE may be missing; the check holds either way */
	setlocale(LC_NUMERIC, "de_DE.UTF-8");
	GV_CHECK(parse("1.5", &json, tok, TEST_TOKEN_CAP) == JSON_OK
		&& json_number(&json, 0, &num) == JSON_OK && num == 1.5,
		"B6 decimal point");
	setlocale(LC_NUMERIC, "C");
}

int	main(void)
{
	test_values();
	test_bad();
	test_full();
	test_strings();
	test_locale();
	return (gv_done());
}
