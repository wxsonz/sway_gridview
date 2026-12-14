/* core/swaytext/swaytext_tree.c: a get_tree reply into a t_tree: outputs,
** and the windows of each numbered workspace. core/swaytext/CONTRACT.md */
#include "core/swaytext/swaytext.h"

#include <string.h>

/* where the walk is: the output and workspace the next window belongs to */
typedef struct s_walk
{
	const t_json	*json;
	t_tree			*tree;
	int32_t			output;
	int32_t			workspace;
	int32_t			order;
	/* the containers walked into show when their workspace does (B15) */
	bool			is_shown;
}	t_walk;

static void		read_output(t_walk *walk, int32_t node, int64_t focused_id);
static void		read_cons(t_walk *walk, int32_t parent, int32_t list,
					bool is_floating);
static bool		is_behind(const t_json *json, int32_t parent, int32_t child);
static void		read_window(t_walk *walk, int32_t node, bool is_floating);
static t_rect	rect_of(const t_json *json, int32_t object, const char *key);
static double	number_of(const t_json *json, int32_t at);
static bool		is_string(const t_json *json, int32_t at, const char *text);
static bool		is_true(const t_json *json, int32_t at);

t_err	swaytext_tree(t_json *json, t_tree *tree)
{
	t_walk		walk;
	t_json_err	err;
	int32_t		outputs;
	int64_t		focused_id;

	memset(tree, 0, sizeof(*tree));
	tree->focused_output = -1;
	/* 1. tokens */
	err = json_parse(json);
	if (err == JSON_FULL)
		return (ERR_NO_SPACE);
	if (err != JSON_OK)
		return (ERR_BAD_INPUT);
	/* 2. it must be sway's root, with outputs under it */
	outputs = json_get(json, 0, "nodes");
	if (!is_string(json, json_get(json, 0, "type"), "root") || outputs < 0
		|| json->tokens[outputs].kind != JSON_ARRAY)
		return (ERR_BAD_INPUT);
	focused_id = (int64_t)number_of(json,
			json_at(json, json_get(json, 0, "focus"), 0));
	/* 3. every output */
	int32_t	at;
	int32_t	i;

	walk.json = json;
	walk.tree = tree;
	at = outputs + 1;
	for (i = 0; i < json->tokens[outputs].size; i++)
	{
		read_output(&walk, at, focused_id);
		at = json->tokens[at].next;
	}
	/* 4. the focused output's workspace */
	if (tree->focused_output >= 0)
		tree->focused_workspace
			= tree->outputs[tree->focused_output].current_workspace;
	return (ERR_OK);
}

/* one output and its numbered workspaces; sway's hidden "__i3" output
** (the scratchpad) is left out */
static void	read_output(t_walk *walk, int32_t node, int64_t focused_id)
{
	const t_json	*json;
	t_output		*out;
	char			name[GV_NAME_CAP];
	char			current[GV_NAME_CAP];
	int32_t			workspaces;

	json = walk->json;
	/* 1. which output, or none */
	name[0] = '\0';
	json_string(json, json_get(json, node, "name"), name, sizeof(name));
	if (strncmp(name, "__", 2) == 0)
		return ;
	out = NULL;
	walk->output = -1;
	if (walk->tree->output_count < GV_OUTPUT_CAP)
	{
		walk->output = walk->tree->output_count++;
		out = &walk->tree->outputs[walk->output];
	}
	else
		walk->tree->outputs_dropped++;
	/* 2. its name, place and focus */
	current[0] = '\0';
	json_string(json, json_get(json, node, "current_workspace"), current,
		sizeof(current));
	if (out != NULL)
	{
		strcpy(out->name, name);
		out->rect = rect_of(json, node, "rect");
		out->area = out->rect;
		strcpy(out->current_name, current);
		out->is_focused = (int64_t)number_of(json,
				json_get(json, node, "id")) == focused_id;
		if (out->is_focused)
			walk->tree->focused_output = walk->output;
	}
	/* 3. its workspaces that have a number */
	int32_t	at;
	int32_t	i;

	workspaces = json_get(json, node, "nodes");
	if (workspaces < 0)
		return ;
	at = workspaces + 1;
	for (i = 0; i < json->tokens[workspaces].size; i++)
	{
		int32_t	num_at;
		char	ws_name[GV_NAME_CAP];

		num_at = json_get(json, at, "num");
		if (number_of(json, num_at) >= 1)
		{
			walk->workspace = (int32_t)number_of(json, num_at);
			walk->order = 0;
			walk->is_shown = true;
			ws_name[0] = '\0';
			json_string(json, json_get(json, at, "name"), ws_name,
				sizeof(ws_name));
			if (out != NULL)
			{
				out->area = rect_of(json, at, "rect");
				if (strcmp(ws_name, current) == 0)
					out->current_workspace = walk->workspace;
			}
			read_cons(walk, at, json_get(json, at, "nodes"), false);
			read_cons(walk, at, json_get(json, at, "floating_nodes"), true);
		}
		at = json->tokens[at].next;
	}
}

/* every window under the containers in list (parent's nodes or floating
** nodes), in tree order; a tiled one behind its parent's front tab, and
** all under it, hidden (B15) */
static void	read_cons(t_walk *walk, int32_t parent, int32_t list,
				bool is_floating)
{
	const t_json	*json;
	int32_t			at;
	int32_t			i;
	bool			was_shown;
	bool			is_tabs;

	json = walk->json;
	if (list < 0 || json->tokens[list].kind != JSON_ARRAY)
		return ;
	was_shown = walk->is_shown;
	is_tabs = json_get(json, parent, "nodes") == list;
	at = list + 1;
	for (i = 0; i < json->tokens[list].size; i++)
	{
		int32_t	pid;

		walk->is_shown = was_shown
			&& !(is_tabs && is_behind(json, parent, at));
		pid = json_get(json, at, "pid");
		if (pid >= 0 && json->tokens[pid].kind == JSON_NUMBER)
			read_window(walk, at, is_floating);
		else
			read_cons(walk, at, json_get(json, at, "nodes"), is_floating);
		at = json->tokens[at].next;
	}
	walk->is_shown = was_shown;
}

/* is child a tab or stack entry behind the one in front (the first of
** parent's focus list) */
static bool	is_behind(const t_json *json, int32_t parent, int32_t child)
{
	int32_t	layout;
	int32_t	focus;

	layout = json_get(json, parent, "layout");
	if (!is_string(json, layout, "tabbed") && !is_string(json, layout,
			"stacked"))
		return (false);
	focus = json_get(json, parent, "focus");
	if (focus < 0 || json->tokens[focus].kind != JSON_ARRAY
		|| json->tokens[focus].size == 0)
		return (false);
	return (number_of(json, focus + 1)
		!= number_of(json, json_get(json, child, "id")));
}

static void	read_window(t_walk *walk, int32_t node, bool is_floating)
{
	const t_json	*json;
	t_window		*win;
	t_rect			inner;
	int32_t			at;

	json = walk->json;
	/* 1. room for it (FLOW-3) */
	if (walk->output < 0 || walk->tree->window_count >= GV_WINDOW_CAP)
	{
		walk->tree->windows_dropped++;
		return ;
	}
	win = &walk->tree->windows[walk->tree->window_count++];
	memset(win, 0, sizeof(*win));
	/* 2. where it is: the content, inside sway's border */
	win->con_id = (int64_t)number_of(json, json_get(json, node, "id"));
	win->workspace = walk->workspace;
	win->output = walk->output;
	win->rect = rect_of(json, node, "rect");
	if (json_get(json, node, "window_rect") >= 0)
	{
		inner = rect_of(json, node, "window_rect");
		win->rect.x += inner.x;
		win->rect.y += inner.y;
		win->rect.w = inner.w;
		win->rect.h = inner.h;
	}
	win->order = walk->order++;
	win->is_floating = is_floating;
	win->is_focused = is_true(json, json_get(json, node, "focused"));
	win->is_visible = walk->is_shown;
	win->is_sticky = is_true(json, json_get(json, node, "sticky"));
	/* 3. what it is: app_id, or an Xwayland window's class */
	at = json_get(json, node, "app_id");
	if (at < 0 || json->tokens[at].kind != JSON_STRING)
		at = json_get(json, json_get(json, node, "window_properties"),
				"class");
	json_string(json, at, win->app_id, sizeof(win->app_id));
	json_string(json, json_get(json, node, "name"), win->title,
		sizeof(win->title));
	json_string(json, json_get(json, node, "foreign_toplevel_identifier"),
		win->toplevel_id, sizeof(win->toplevel_id));
}

/* {x, y, width, height} under key; zeros when it isn't there */
static t_rect	rect_of(const t_json *json, int32_t object, const char *key)
{
	t_rect	rect;
	int32_t	at;

	at = json_get(json, object, key);
	rect.x = number_of(json, json_get(json, at, "x"));
	rect.y = number_of(json, json_get(json, at, "y"));
	rect.w = number_of(json, json_get(json, at, "width"));
	rect.h = number_of(json, json_get(json, at, "height"));
	return (rect);
}

/* the number at index at; 0 when there is none */
static double	number_of(const t_json *json, int32_t at)
{
	double	value;

	value = 0;
	if (json_number(json, at, &value) != JSON_OK)
		return (0);
	return (value);
}

static bool	is_string(const t_json *json, int32_t at, const char *text)
{
	size_t	n;

	if (at < 0 || json->tokens[at].kind != JSON_STRING)
		return (false);
	n = strlen(text);
	return ((size_t)(json->tokens[at].end - json->tokens[at].start) == n
		&& memcmp(json->text + json->tokens[at].start, text, n) == 0);
}

static bool	is_true(const t_json *json, int32_t at)
{
	return (at >= 0 && json->tokens[at].kind == JSON_TRUE);
}
