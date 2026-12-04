/* sys/exec/exec.h: the one way to start a process, recorded in tests.
** sys/exec/CONTRACT.md */
#ifndef EXEC_H
# define EXEC_H

# include "core/types.h"

t_err	exec_run(const char *const *argv, int *status);
t_err	exec_spawn(const char *const *argv);
bool	exec_record(const char *line);

#endif
