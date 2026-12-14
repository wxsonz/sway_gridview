/* sys/swayipc/swayipc.h: one request to sway, one reply.
** sys/swayipc/CONTRACT.md */
#ifndef SWAYIPC_H
# define SWAYIPC_H

# include "core/types.h"

# define SWAYIPC_RUN_COMMAND 0
# define SWAYIPC_GET_TREE 4

typedef struct s_reply
{
	char	*text;
	size_t	cap;
	size_t	len;
}	t_reply;

t_err	swayipc_request(uint32_t type, const char *payload, t_reply *reply);
t_err	swayipc_connect(int *fd);
t_err	swayipc_send(int fd, uint32_t type, const char *payload);
t_err	swayipc_receive(int fd, t_reply *reply);

#endif
