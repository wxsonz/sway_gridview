/* cli/cli.h: the commands, one function each, shared by cli/'s files.
** cli/CONTRACT.md */
#ifndef CLI_H
# define CLI_H

# include "core/types.h"

# define CLI_OK 0
# define CLI_FAILED 1
# define CLI_USAGE 2
# define CLI_NO_SWAY 3

int	cli_daemon(const char *command, int argc, const char *const *argv);
int	cli_layout(const t_settings *settings, bool is_json);
int	cli_switch(const char *workspace);
int	cli_focus(const char *con_id);
int	cli_move(const char *con_id, const char *workspace);
int	cli_move_tile(const char *from, const char *to);
int	cli_capture(const char *con_id, const char *path);
int	cli_grid(const t_settings *settings, const char *verb, const char *way);
int	cli_exit_code(t_err err);

#endif
