/* sys/swaystate/swaystate.h: sway's state and commands in our types.
** sys/swaystate/CONTRACT.md */
#ifndef SWAYSTATE_H
# define SWAYSTATE_H

# include "core/types.h"

# define SWAYSTATE_REPLY_CAP (8 << 20)
# define SWAYSTATE_TOKEN_CAP (1 << 18)

t_err	swaystate_tree(t_tree *tree);
t_err	swaystate_run(const char *command);
t_err	swaystate_connect(int *fd);
t_err	swaystate_send(int fd, const char *command);
t_err	swaystate_finish(int fd);

#endif
