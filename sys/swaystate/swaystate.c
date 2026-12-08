/* sys/swaystate/swaystate.c: a request through sys/swayipc, its reply
** through core/swaytext, in buffers that live for one call.
** sys/swaystate/CONTRACT.md */
#include "sys/swaystate/swaystate.h"
#include "core/swaytext/swaytext.h"
#include "sys/swayipc/swayipc.h"

#include <stdlib.h>

/* the reply text and its tokens, malloc'd for one call */
typedef struct s_buffers
{
	t_reply	reply;
	t_json	json;
}	t_buffers;

static t_err	ask(uint32_t type, const char *payload, t_buffers *b);
static void		let_go(t_buffers *b);

t_err	swaystate_tree(t_tree *tree)
{
	t_buffers	b;
	t_err		err;

	err = ask(SWAYIPC_GET_TREE, "", &b);
	if (err == ERR_OK)
		err = swaytext_tree(&b.json, tree);
	let_go(&b);
	return (err);
}

/* get_config gives the main file only: its includes are read in here */
t_err	swaystate_background(const char *output, t_background *bg)
{
	t_buffers	b;
	char		*config;
	char		*whole;
	const char	*home;
	t_err		err;

	err = ask(SWAYIPC_GET_CONFIG, "", &b);
	config = NULL;
	if (err == ERR_OK)
	{
		config = malloc(b.reply.len + 1);
		err = config != NULL ? ERR_OK : ERR_NO_SPACE;
	}
	if (err == ERR_OK)
		err = swaytext_config(&b.json, config, b.reply.len + 1);
	whole = NULL;
	if (err == ERR_OK && swaystate_include(config, &whole) != ERR_OK)
		whole = NULL;
	if (err == ERR_OK)
	{
		home = getenv("HOME");
		swaytext_background(whole != NULL ? whole : config, output,
			home != NULL ? home : "", bg);
	}
	free(whole);
	free(config);
	let_go(&b);
	return (err);
}

t_err	swaystate_run(const char *command)
{
	t_buffers	b;
	t_err		err;

	err = ask(SWAYIPC_RUN_COMMAND, command, &b);
	if (err == ERR_OK)
		err = swaytext_reply(&b.json);
	let_go(&b);
	return (err);
}

/* sends the request; on ERR_OK the reply is in b->reply and b->json is
** ready to parse it */
static t_err	ask(uint32_t type, const char *payload, t_buffers *b)
{
	t_err	err;

	b->reply.cap = SWAYSTATE_REPLY_CAP;
	b->reply.len = 0;
	b->reply.text = malloc(b->reply.cap);
	b->json.tokens = malloc(sizeof(t_json_token) * SWAYSTATE_TOKEN_CAP);
	if (b->reply.text == NULL || b->json.tokens == NULL)
		return (ERR_NO_SPACE);
	err = swayipc_request(type, payload, &b->reply);
	b->json.text = b->reply.text;
	b->json.len = b->reply.len;
	b->json.cap = SWAYSTATE_TOKEN_CAP;
	b->json.count = 0;
	return (err);
}

static void	let_go(t_buffers *b)
{
	free(b->reply.text);
	free(b->json.tokens);
}
