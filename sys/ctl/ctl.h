/* sys/ctl/ctl.h: one-line commands from the command to the window.
** sys/ctl/CONTRACT.md */
#ifndef CTL_H
# define CTL_H

# include "core/types.h"

t_err	ctl_listen(int *fd);
t_err	ctl_accept(int fd, char *line, size_t cap);
t_err	ctl_send(const char *line);
void	ctl_close(int fd);
bool	ctl_is_listening(void);

#endif
