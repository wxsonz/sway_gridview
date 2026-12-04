/* core/spread/spread.c: a workspace's windows as a miniature in its tile,
** stacked windows spread side by side. The layout and spreadStack of
** kde_simplegrid's ScreenView.qml, unchanged. core/spread/CONTRACT.md */
#include "core/spread/spread.h"

#include <math.h>
#include <string.h>

#define SPREAD_TOUCH 0.05
#define SPREAD_OVERLAP 0.1

/* stacks as member lists: head, tail and next keep the order JavaScript's
** concat kept, which decides ties between identical windows (tabs) */
typedef struct s_groups
{
	t_rect	box[GV_WINDOW_CAP];
	int32_t	size[GV_WINDOW_CAP];
	int32_t	head[GV_WINDOW_CAP];
	int32_t	tail[GV_WINDOW_CAP];
	int32_t	next[GV_WINDOW_CAP];
}	t_groups;

static void		group_all(const t_spread_input *in, t_groups *groups);
static bool		overlaps(t_rect a, t_rect b, double fraction);
static t_rect	unite(t_rect a, t_rect b);
static void		spread_stack(const t_spread_input *in, const int32_t *members,
					int32_t n, t_rect box, t_rect *out);
static void		sort_centres(const t_rect *rects, int32_t *order, int32_t n,
					bool is_y_first);

void	spread_tile(const t_tree *tree, int32_t workspace,
			const t_spread_look *look, const t_drag *drag,
			t_tile_layout *layout)
{
	t_spread_input	in;
	t_spread_output	out;
	double			screen_w;
	double			screen_h;
	t_mini			*mini;

	/* 1. the focused output in miniature, room for an icon under it */
	screen_w = look->tile_w;
	screen_h = look->tile_h;
	if (tree->output_count > 0)
	{
		int32_t	o;

		o = tree->focused_output >= 0 ? tree->focused_output : 0;
		screen_w = tree->outputs[o].rect.w;
		screen_h = tree->outputs[o].rect.h;
	}
	mini = &layout->mini;
	mini->scale = fmin((look->tile_w - 2 * look->padding_px) / screen_w,
			(look->tile_h - 2 * look->padding_px - look->icon_px / 2)
			/ screen_h);
	mini->x = (look->tile_w - screen_w * mini->scale) / 2;
	mini->y = (look->tile_h - look->icon_px / 2 - screen_h * mini->scale) / 2;
	/* 2. this workspace's windows, each placed by where it is on its own
	** output; a dragged window belongs to the tile it is over */
	int32_t	i;

	layout->count = 0;
	for (i = 0; i < tree->window_count; i++)
	{
		const t_window	*w = &tree->windows[i];
		const t_rect	*own = &tree->outputs[w->output].rect;
		t_rect			*full;
		t_rect			*real;

		if ((drag != NULL && drag->window == i ? drag->to : w->workspace)
			!= workspace)
			continue ;
		full = &layout->screen[layout->count];
		full->x = (w->rect.x - own->x) / own->w * screen_w;
		full->y = (w->rect.y - own->y) / own->h * screen_h;
		full->w = w->rect.w / own->w * screen_w;
		full->h = w->rect.h / own->h * screen_h;
		real = &layout->real[layout->count];
		real->x = mini->x + full->x * mini->scale;
		real->y = mini->y + full->y * mini->scale;
		real->w = full->w * mini->scale;
		real->h = full->h * mini->scale;
		layout->window[layout->count] = i;
		in.rects[layout->count] = *real;
		layout->count++;
	}
	/* 3. spread the stacks */
	in.count = layout->count;
	in.gap_px = look->gap_px;
	in.icon_px = look->icon_px;
	spread_layout(&in, &out);
	memcpy(layout->slot, out.rects, sizeof(t_rect) * (size_t)in.count);
	memcpy(layout->stacks, out.stacks,
		sizeof(t_rect) * (size_t)out.stack_count);
	layout->stack_count = out.stack_count;
}

void	spread_layout(const t_spread_input *in, t_spread_output *out)
{
	t_groups	groups;
	int32_t		g;

	/* 1. group the windows that overlap */
	group_all(in, &groups);
	/* 2. every window where it is, then each stack spread out */
	memcpy(out->rects, in->rects, sizeof(t_rect) * (size_t)in->count);
	out->stack_count = 0;
	for (g = 0; g < in->count; g++)
	{
		int32_t	members[GV_WINDOW_CAP];
		t_rect	spread[GV_WINDOW_CAP];
		int32_t	n;
		int32_t	m;

		if (groups.size[g] < 2)
			continue ;
		n = 0;
		for (m = groups.head[g]; m >= 0; m = groups.next[m])
			members[n++] = m;
		spread_stack(in, members, n, groups.box[g], spread);
		for (m = 0; m < n; m++)
			out->rects[members[m]] = spread[m];
		out->stacks[out->stack_count++] = groups.box[g];
	}
}

/* a stack: windows overlapping each other by 10 % or more, directly or
** through others. Each spreads out over its whole area, so stacks whose
** areas overlap are merged too. A merged-away group has size 0. */
static void	group_all(const t_spread_input *in, t_groups *groups)
{
	bool	merged;
	int32_t	i;
	int32_t	j;

	for (i = 0; i < in->count; i++)
	{
		groups->box[i] = in->rects[i];
		groups->size[i] = 1;
		groups->head[i] = i;
		groups->tail[i] = i;
		groups->next[i] = -1;
	}
	merged = true;
	while (merged)
	{
		merged = false;
		for (i = 0; i < in->count && !merged; i++)
		{
			for (j = i + 1; j < in->count && !merged; j++)
			{
				if (groups->size[i] == 0 || groups->size[j] == 0
					|| !overlaps(groups->box[i], groups->box[j], SPREAD_TOUCH)
					|| (groups->size[i] == 1 && groups->size[j] == 1
						&& !overlaps(in->rects[groups->head[i]],
							in->rects[groups->head[j]], SPREAD_OVERLAP)))
					continue ;
				groups->next[groups->tail[i]] = groups->head[j];
				groups->tail[i] = groups->tail[j];
				groups->size[i] += groups->size[j];
				groups->size[j] = 0;
				groups->box[i] = unite(groups->box[i], groups->box[j]);
				merged = true;
			}
		}
	}
}

/* overlapping by more than fraction of the smaller one; touching edges
** don't count */
static bool	overlaps(t_rect a, t_rect b, double fraction)
{
	double	w;
	double	h;

	w = fmin(a.x + a.w, b.x + b.w) - fmax(a.x, b.x);
	h = fmin(a.y + a.h, b.y + b.h) - fmax(a.y, b.y);
	return (w > 0 && h > 0 && w * h > fraction * fmin(a.w * a.h, b.w * b.h));
}

static t_rect	unite(t_rect a, t_rect b)
{
	t_rect	u;

	u.x = fmin(a.x, b.x);
	u.y = fmin(a.y, b.y);
	u.w = fmax(a.x + a.w, b.x + b.w) - u.x;
	u.h = fmax(a.y + a.h, b.y + b.h) - u.y;
	return (u);
}

/* the stack's windows side by side in rows inside box, in reading order of
** their centres, each as big as its slot allows but never bigger than it
** is; out[k] is for members[k] */
static void	spread_stack(const t_spread_input *in, const int32_t *members,
				int32_t n, t_rect box, t_rect *out)
{
	t_rect	rects[GV_WINDOW_CAP];
	int32_t	order[GV_WINDOW_CAP];
	int32_t	columns;
	int32_t	rows;
	double	slot_w;
	double	slot_h;

	/* 1. the column count that gives the biggest windows */
	double	avg_w;
	double	avg_h;
	double	best;
	int32_t	c;

	avg_w = 0;
	avg_h = 0;
	for (c = 0; c < n; c++)
	{
		rects[c] = in->rects[members[c]];
		avg_w += rects[c].w / n;
		avg_h += rects[c].h / n;
	}
	columns = 1;
	best = 0;
	for (c = 1; c <= n; c++)
	{
		double	size;

		rows = (n + c - 1) / c;
		size = fmin((box.w - (c - 1) * in->gap_px) / c / avg_w,
				(box.h - (rows - 1) * in->gap_px - rows * in->icon_px / 2)
				/ rows / avg_h);
		if (size > best)
		{
			columns = c;
			best = size;
		}
	}
	rows = (n + columns - 1) / columns;
	slot_w = (box.w - (columns - 1) * in->gap_px) / columns;
	slot_h = (box.h - (rows - 1) * in->gap_px - rows * in->icon_px / 2) / rows;
	/* 2. rows top to bottom, each left to right; a short last row centred */
	int32_t	row;

	for (c = 0; c < n; c++)
		order[c] = c;
	sort_centres(rects, order, n, true);
	for (row = 0; row * columns < n; row++)
	{
		int32_t	*in_row;
		int32_t	count;
		double	offset;
		int32_t	k;

		in_row = order + row * columns;
		count = n - row * columns < columns ? n - row * columns : columns;
		sort_centres(rects, in_row, count, false);
		offset = (columns - count) * (slot_w + in->gap_px) / 2;
		for (k = 0; k < count; k++)
		{
			const t_rect	*r = &rects[in_row[k]];
			double			fit;

			fit = fmin(fmin(slot_w / r->w, slot_h / r->h), 1);
			out[in_row[k]].x = box.x + offset + k * (slot_w + in->gap_px)
				+ (slot_w - r->w * fit) / 2;
			out[in_row[k]].y = box.y + row * (slot_h + in->gap_px
					+ in->icon_px / 2) + (slot_h - r->h * fit) / 2;
			out[in_row[k]].w = r->w * fit;
			out[in_row[k]].h = r->h * fit;
		}
	}
}

/* order sorted by centre, y then x (or x then y), keeping the order of
** equals as JavaScript's stable sort does */
static void	sort_centres(const t_rect *rects, int32_t *order, int32_t n,
				bool is_y_first)
{
	int32_t	i;

	for (i = 1; i < n; i++)
	{
		int32_t	item;
		int32_t	j;

		item = order[i];
		j = i - 1;
		while (j >= 0)
		{
			const t_rect	*a = &rects[order[j]];
			const t_rect	*b = &rects[item];
			double			ax;
			double			ay;
			double			bx;
			double			by;
			double			first;
			double			second;

			ax = a->x + a->w / 2;
			ay = a->y + a->h / 2;
			bx = b->x + b->w / 2;
			by = b->y + b->h / 2;
			first = is_y_first ? ay - by : ax - bx;
			second = is_y_first ? ax - bx : ay - by;
			if (first < 0 || (first == 0 && second <= 0))
				break ;
			order[j + 1] = order[j];
			j--;
		}
		order[j + 1] = item;
	}
}
