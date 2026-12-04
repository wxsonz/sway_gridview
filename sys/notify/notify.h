/* sys/notify/notify.h: pings for the bar and audio-hud.
** sys/notify/CONTRACT.md */
#ifndef NOTIFY_H
# define NOTIFY_H

# include "core/types.h"

void	notify_bar(void);
void	notify_hud(bool is_visible, const char *output);

#endif
