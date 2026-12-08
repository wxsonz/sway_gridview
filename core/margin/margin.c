/* core/margin/margin.c: the empty borders of a window's frame, found along
** a few rows and columns, and the frame cut down to the window inside them.
** core/margin/CONTRACT.md */
#include "core/margin/margin.h"

#include <math.h>

static int32_t	dark_run(const uint8_t *px, int32_t count, int32_t step);
static int32_t	place(int32_t lead, int32_t trail, int32_t room);

/* does the frame's shape differ from the window's (sway's window_rect, any
** scale): only then is it worth looking for borders */
bool	margin_is_off(int32_t frame_w, int32_t frame_h, double window_w,
			double window_h)
{
	if (frame_w <= 0 || frame_h <= 0 || window_w <= 0 || window_h <= 0)
		return (false);
	if (window_w / window_h >= (double)frame_w / frame_h)
		return (fabs(frame_w * window_h / window_w - frame_h)
			> MARGIN_SLACK_PX);
	return (fabs(frame_h * window_w / window_h - frame_w) > MARGIN_SLACK_PX);
}

/* where line i of MARGIN_LINES sits across length: evenly inside it */
int32_t	margin_line(int32_t i, int32_t length)
{
	return ((int32_t)((int64_t)length * (i + 1) / (MARGIN_LINES + 1)));
}

/* rows[i] is row margin_line(i, frame_h), frame_w pixels row_step bytes
** apart; cols[i] column margin_line(i, frame_w), frame_h pixels col_step
** apart. A pixel is 4 bytes, colour in the first three (XRGB, XBGR, a GL
** RGBA read). Each border is the shortest black run seen from that side */
t_margins	margin_find(const uint8_t *const rows[MARGIN_LINES],
				int32_t row_step, const uint8_t *const cols[MARGIN_LINES],
				int32_t col_step, int32_t frame_w, int32_t frame_h)
{
	t_margins	m;
	int32_t		i;
	int32_t		run;

	m = (t_margins){frame_w, frame_w, frame_h, frame_h};
	for (i = 0; i < MARGIN_LINES; i++)
	{
		run = dark_run(rows[i], frame_w, row_step);
		m.left = run < m.left ? run : m.left;
		run = dark_run(rows[i] + (int64_t)(frame_w - 1) * row_step, frame_w,
				-row_step);
		m.right = run < m.right ? run : m.right;
		run = dark_run(cols[i], frame_h, col_step);
		m.top = run < m.top ? run : m.top;
		run = dark_run(cols[i] + (int64_t)(frame_h - 1) * col_step, frame_h,
				-col_step);
		m.bottom = run < m.bottom ? run : m.bottom;
	}
	return (m);
}

/* the window inside the frame: its size from the borders across (both
** borders right) or the borders up and down, the other side from the
** window's shape; the bigger that fits wins, as a border run too far into
** the window's own black only ever makes it smaller. The whole frame when
** neither fits (both of a pair ran into black, or there are none) */
t_crop	margin_crop(int32_t frame_w, int32_t frame_h, double window_w,
			double window_h, t_margins m)
{
	t_crop	best;
	t_crop	c;
	int		pass;

	best = (t_crop){0, 0, frame_w, frame_h};
	if (window_w <= 0 || window_h <= 0)
		return (best);
	best.w = 0;
	for (pass = 0; pass < 2; pass++)
	{
		c.w = pass == 0 ? frame_w - m.left - m.right
			: (int32_t)lround((frame_h - m.top - m.bottom) * window_w
				/ window_h);
		c.h = pass == 0 ? (int32_t)lround(c.w * window_h / window_w)
			: frame_h - m.top - m.bottom;
		if (c.w <= 0 || c.h <= 0 || c.w > frame_w || c.h > frame_h)
			continue ;
		c.x = place(m.left, m.right, frame_w - c.w);
		c.y = place(m.top, m.bottom, frame_h - c.h);
		if (c.x >= 0 && c.y >= 0 && (int64_t)c.w * c.h
			> (int64_t)best.w * best.h)
			best = c;
	}
	if (best.w == 0)
		return ((t_crop){0, 0, frame_w, frame_h});
	return (best);
}

/* where the window starts along one side, given the black runs from each
** end and the room left over: the leading border, unless that's longer
** than the room; -1 when the trailing run can't cover what's left (a
** pixel's rounding allowed) */
static int32_t	place(int32_t lead, int32_t trail, int32_t room)
{
	int32_t	at;

	at = lead < room ? lead : room;
	if (room - at > trail + 1)
		return (-1);
	return (at);
}

/* all of the above for a frame in memory, stride bytes a row */
t_crop	margin_crop_pixels(const uint8_t *pixels, int32_t stride,
			int32_t frame_w, int32_t frame_h, double window_w, double window_h)
{
	const uint8_t	*rows[MARGIN_LINES];
	const uint8_t	*cols[MARGIN_LINES];
	int32_t			i;
	t_margins		m;

	if (!margin_is_off(frame_w, frame_h, window_w, window_h))
		return ((t_crop){0, 0, frame_w, frame_h});
	for (i = 0; i < MARGIN_LINES; i++)
	{
		rows[i] = pixels + (int64_t)margin_line(i, frame_h) * stride;
		cols[i] = pixels + (int64_t)margin_line(i, frame_w) * 4;
	}
	m = margin_find(rows, 4, cols, stride, frame_w, frame_h);
	return (margin_crop(frame_w, frame_h, window_w, window_h, m));
}

/* how many pixels from px on, step bytes apart, are black */
static int32_t	dark_run(const uint8_t *px, int32_t count, int32_t step)
{
	int32_t	n;

	n = 0;
	while (n < count && px[0] == 0 && px[1] == 0 && px[2] == 0)
	{
		px += step;
		n++;
	}
	return (n);
}
