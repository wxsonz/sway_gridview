/* core/swaytext/swaytext_command.c: the commands the grid sends sway, the
** check of sway's answer, and the config text of get_config.
** core/swaytext/CONTRACT.md */
#include "core/swaytext/swaytext.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static t_err	put(char *out, size_t cap, int written);

t_err	swaytext_switch(int32_t workspace, char *out, size_t cap)
{
	return (put(out, cap, snprintf(out, cap, "workspace number %" PRId32,
				workspace)));
}

t_err	swaytext_focus(int64_t con_id, char *out, size_t cap)
{
	return (put(out, cap, snprintf(out, cap, "[con_id=%" PRId64 "] focus",
				con_id)));
}

t_err	swaytext_move(int64_t con_id, int32_t workspace, char *out,
			size_t cap)
{
	return (put(out, cap, snprintf(out, cap, "[con_id=%" PRId64 "] move "
				"container to workspace number %" PRId32, con_id, workspace)));
}

/* the focused window to workspace, and follow it there */
t_err	swaytext_take(int32_t workspace, char *out, size_t cap)
{
	return (put(out, cap, snprintf(out, cap, "move container to workspace "
				"number %" PRId32 "; workspace number %" PRId32, workspace,
				workspace)));
}

/* every window of workspace from to workspace to, as one command line;
** sticky ones stay, since sway shows them on every workspace anyway */
t_err	swaytext_move_tile(const t_tree *tree, int32_t from, int32_t to,
			char *out, size_t cap)
{
	size_t	used;
	int32_t	moved;
	int32_t	i;

	if (cap == 0)
		return (ERR_NO_SPACE);
	out[0] = '\0';
	if (from == to)
		return (ERR_NOT_FOUND);
	used = 0;
	moved = 0;
	for (i = 0; i < tree->window_count; i++)
	{
		const t_window	*w = &tree->windows[i];
		t_err			err;

		if (w->workspace != from || w->is_sticky)
			continue ;
		err = ERR_OK;
		if (moved > 0)
			err = put(out + used, cap - used,
					snprintf(out + used, cap - used, "; "));
		if (err == ERR_OK)
		{
			used += strlen(out + used);
			err = swaytext_move(w->con_id, to, out + used, cap - used);
		}
		if (err != ERR_OK)
		{
			out[0] = '\0';
			return (err);
		}
		used += strlen(out + used);
		moved++;
	}
	return (moved > 0 ? ERR_OK : ERR_NOT_FOUND);
}

/* RUN_COMMAND answers one {"success": bool, ...} per command */
t_err	swaytext_reply(t_json *json)
{
	t_json_err	err;
	int32_t		at;
	int32_t		i;

	err = json_parse(json);
	if (err == JSON_FULL)
		return (ERR_NO_SPACE);
	if (err != JSON_OK || json->tokens[0].kind != JSON_ARRAY
		|| json->tokens[0].size == 0)
		return (ERR_BAD_INPUT);
	at = 1;
	for (i = 0; i < json->tokens[0].size; i++)
	{
		int32_t	ok;

		ok = json_get(json, at, "success");
		if (ok < 0 || json->tokens[ok].kind != JSON_TRUE)
			return (ERR_REFUSED);
		at = json->tokens[at].next;
	}
	return (ERR_OK);
}

t_err	swaytext_config(t_json *json, char *out, size_t cap)
{
	t_json_err	err;

	err = json_parse(json);
	if (err == JSON_FULL)
		return (ERR_NO_SPACE);
	if (err != JSON_OK)
		return (ERR_BAD_INPUT);
	err = json_string(json, json_get(json, 0, "config"), out, cap);
	if (err == JSON_FULL)
		return (ERR_NO_SPACE);
	if (err != JSON_OK)
		return (ERR_BAD_INPUT);
	return (ERR_OK);
}

static t_err	put(char *out, size_t cap, int written)
{
	if (written < 0 || (size_t)written >= cap)
	{
		if (cap > 0)
			out[0] = '\0';
		return (ERR_NO_SPACE);
	}
	return (ERR_OK);
}
