/* sys/swaystate/swaystate.c: a request through sys/swayipc, its reply
** through core/swaytext, in buffers that live for one call.
** sys/swaystate/CONTRACT.md */
#include "sys/swaystate/swaystate.h"
#include "core/swaytext/swaytext.h"
#include "sys/swayipc/swayipc.h"

#include <stdlib.h>
#include <unistd.h>

/* the reply text and its tokens, malloc'd for one call */
typedef struct s_buffers
{
	t_reply	reply;
	t_json	json;
}	t_buffers;

static t_err	ask(uint32_t type, const char *payload, t_buffers *b);
static t_err	hold(t_buffers *b);
static void		point_json(t_buffers *b);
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

t_err	swaystate_run(const char *command)
{
	t_err	err;
	int		fd;

	err = swaystate_connect(&fd);
	if (err == ERR_OK)
		err = swaystate_send(fd, command);
	if (err != ERR_OK)
		return (err);
	return (swaystate_finish(fd));
}

/* a connection for one command; it can wait on a busy sway */
t_err	swaystate_connect(int *fd)
{
	return (swayipc_connect(fd));
}

/* the command on its way: sway runs it as it arrives. A short write to a
** fresh connection: it doesn't wait. On an error fd is closed */
t_err	swaystate_send(int fd, const char *command)
{
	return (swayipc_send(fd, SWAYIPC_RUN_COMMAND, command));
}

/* swaystate_send's answer, as swaystate_run's; fd is closed */
t_err	swaystate_finish(int fd)
{
	t_buffers	b;
	t_err		err;

	err = hold(&b);
	if (err == ERR_OK)
		err = swayipc_receive(fd, &b.reply);
	else
		close(fd);
	point_json(&b);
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

	err = hold(b);
	if (err == ERR_OK)
		err = swayipc_request(type, payload, &b->reply);
	point_json(b);
	return (err);
}

/* the buffers, for one call */
static t_err	hold(t_buffers *b)
{
	b->reply.cap = SWAYSTATE_REPLY_CAP;
	b->reply.len = 0;
	b->reply.text = malloc(b->reply.cap);
	b->json.tokens = malloc(sizeof(t_json_token) * SWAYSTATE_TOKEN_CAP);
	if (b->reply.text == NULL || b->json.tokens == NULL)
		return (ERR_NO_SPACE);
	return (ERR_OK);
}

/* the JSON parser over the reply read */
static void	point_json(t_buffers *b)
{
	b->json.text = b->reply.text;
	b->json.len = b->reply.len;
	b->json.cap = SWAYSTATE_TOKEN_CAP;
	b->json.count = 0;
}

static void	let_go(t_buffers *b)
{
	free(b->reply.text);
	free(b->json.tokens);
}
