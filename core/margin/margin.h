/* core/margin/margin.h: a window's frame cut down to the window. sway
** copies a window with all its surfaces, so a client's drawn shadow or a
** popup past its edge comes as empty (black) borders around it.
** core/margin/CONTRACT.md */
#ifndef MARGIN_H
# define MARGIN_H

# include "core/types.h"

/* how many rows and columns are looked along for the borders */
# define MARGIN_LINES 3
/* a frame within this of the window's shape is taken as it is */
# define MARGIN_SLACK_PX 2.0

/* the empty border on each side, frame px */
typedef struct s_margins
{
	int32_t	left;
	int32_t	right;
	int32_t	top;
	int32_t	bottom;
}	t_margins;

/* the part of the frame to show, frame px */
typedef struct s_crop
{
	int32_t	x;
	int32_t	y;
	int32_t	w;
	int32_t	h;
}	t_crop;

bool		margin_is_off(int32_t frame_w, int32_t frame_h, double window_w,
				double window_h);
int32_t		margin_line(int32_t i, int32_t length);
t_margins	margin_find(const uint8_t *const rows[MARGIN_LINES],
				int32_t row_step, const uint8_t *const cols[MARGIN_LINES],
				int32_t col_step, int32_t frame_w, int32_t frame_h);
t_crop		margin_crop(int32_t frame_w, int32_t frame_h, double window_w,
				double window_h, t_margins margins);
t_crop		margin_crop_pixels(const uint8_t *pixels, int32_t stride,
				int32_t frame_w, int32_t frame_h, double window_w,
				double window_h);

#endif
