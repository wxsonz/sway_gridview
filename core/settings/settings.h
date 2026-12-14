/* core/settings/settings.h: the grid's flags into a t_settings.
** core/settings/CONTRACT.md */
#ifndef SETTINGS_H
# define SETTINGS_H

# include "core/types.h"

void	settings_default(t_settings *s);
int		settings_take(t_settings *s, int argc, const char *const *argv,
			int at);
t_err	settings_finish(t_settings *s);
bool	settings_allows(const t_settings *s, const char *output);
int32_t	settings_opacity(const t_settings *s, const char *app_id);

#endif
