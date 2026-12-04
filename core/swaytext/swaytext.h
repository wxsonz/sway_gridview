/* core/swaytext/swaytext.h: sway's JSON, config and commands to and from
** our structs. core/swaytext/CONTRACT.md */
#ifndef SWAYTEXT_H
# define SWAYTEXT_H

# include "core/types.h"
# include "lib/json/json.h"

t_err	swaytext_tree(t_json *json, t_tree *tree);
t_err	swaytext_config(t_json *json, char *out, size_t cap);
void	swaytext_background(const char *config, const char *output,
			const char *home, t_background *bg);
t_err	swaytext_reply(t_json *json);
t_err	swaytext_switch(int32_t workspace, char *out, size_t cap);
t_err	swaytext_focus(int64_t con_id, char *out, size_t cap);
t_err	swaytext_move(int64_t con_id, int32_t workspace, char *out,
			size_t cap);
t_err	swaytext_take(int32_t workspace, char *out, size_t cap);
t_err	swaytext_move_tile(const t_tree *tree, int32_t from, int32_t to,
			char *out, size_t cap);

#endif
