/* gui/bridge/grid_bridge.cpp: opens and closes the grid: reads sway off
** the GUI thread, turns core/grid's and core/spread's results into QML's
** model, and sends QML's choices back to sway. gui/bridge/CONTRACT.md */
#include "grid_bridge.h"
#include "images.h"

#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QQuickView>
#include <QScreen>
#include <QThread>
#include <QTimer>
#include <QVariantMap>

#include <LayerShellQt/Window>

#include <cstdio>
#include <cstring>
#include <functional>

extern "C"
{
#include "core/settings/settings.h"
#include "core/spread/spread.h"
#include "core/swaytext/swaytext.h"
#include "sys/notify/notify.h"
#include "sys/swaystate/swaystate.h"
}

#define BRIDGE_CAPTURE_MS 300
#define BRIDGE_COMMAND_CAP 128
/* a whole tile's moves: GV_WINDOW_CAP of about 60 bytes */
#define BRIDGE_TILE_COMMAND_CAP 16384
/* a moved window gets this long to draw itself at its new size */
#define BRIDGE_RECAPTURE_MS 150
#define BRIDGE_HIDE_SLACK_MS 30

/* what one open read off the GUI thread */
struct s_open
{
	t_err					err;
	bool					is_allowed;
	t_tree					tree;
	t_background			bg;
	QHash<qint64, QImage>	thumbs;
};

static std::shared_ptr<s_open>	read_state(const t_settings &settings,
									std::mutex *lock, t_capture **cap);
static void						read_thumbs(std::mutex *lock,
									t_capture **cap, const t_tree &tree,
									const QList<qint64> &only,
									QHash<qint64, QImage> *thumbs);
static void						free_frame(void *info);
static QImage::Format				image_format(const t_frame *frame);
static QVariantMap				rect_map(t_rect r);
static void						off_thread(std::function<void()> job);

GridBridge::GridBridge(const t_settings &settings, ThumbProvider *thumbs)
	: m_settings(settings), m_thumbs(thumbs), m_view(nullptr),
	m_capture(nullptr), m_state(STATE_CLOSED), m_shown(false),
	m_selected(-1), m_pending_row(0), m_generation(0), m_screen_w(1),
	m_screen_h(1), m_area{0, 0, 1, 1}, m_bg_mode(BG_SOLID_COLOR),
	m_is_tracing(qEnvironmentVariableIsSet("GRIDVIEW_TRACE"))
{
	std::memset(&m_grid, 0, sizeof(m_grid));
	m_grid.columns = settings.columns;
	m_grid.rows = settings.rows;
}

GridBridge::~GridBridge()
{
	if (m_capture != nullptr)
		capture_close(m_capture);
}

void	GridBridge::set_view(QQuickView *view)
{
	m_view = view;
}

/* a line from the control socket (sys/ctl) */
void	GridBridge::command(const QString &line)
{
	if (line == "open" || (line == "toggle" && m_state == STATE_CLOSED))
		open();
	else if (line == "close" || (line == "toggle" && m_state == STATE_OPEN))
		close();
	else if (line == "quit")
		emit quitRequested();
}

qreal	GridBridge::padding() const
{
	return (SPREAD_PADDING_PX);
}

qreal	GridBridge::iconSize() const
{
	return (SPREAD_ICON_PX);
}

void	GridBridge::setSelectedIndex(int index)
{
	if (index == m_selected)
		return ;
	m_selected = index;
	emit selectedIndexChanged();
}

/* the grid zooms into the tile, while sway goes there behind it */
void	GridBridge::switchTo(int index)
{
	char	command[BRIDGE_COMMAND_CAP];

	if (m_state != STATE_OPEN || index < 0 || index >= m_grid.count)
		return ;
	swaytext_switch(index + 1, command, sizeof(command));
	send_sway(command);
	m_grid.focus = index;
	emit layoutChanged();
	close();
}

void	GridBridge::focusWindow(int index, qint64 conId)
{
	char	command[BRIDGE_COMMAND_CAP];

	if (m_state != STATE_OPEN || index < 0 || index >= m_grid.count)
		return ;
	swaytext_focus(conId, command, sizeof(command));
	send_sway(command);
	m_grid.focus = index;
	emit layoutChanged();
	close();
}

void	GridBridge::close()
{
	QString	output;

	if (m_state != STATE_OPEN)
		return ;
	m_state = STATE_CLOSING;
	set_shown(false);
	output = m_output;
	off_thread([output]() { notify_hud(false, output.toUtf8().constData()); });
	QTimer::singleShot(m_settings.animation_ms + BRIDGE_HIDE_SLACK_MS, this,
		[this]()
		{
			m_view->hide();
			m_thumbs->clear();
			m_thumb_urls.clear();
			m_open.reset();
			m_state = STATE_CLOSED;
		});
}

void	GridBridge::step(int dx, int dy)
{
	setSelectedIndex(grid_step(&m_grid, m_selected, dx, dy));
}

bool	GridBridge::digit(int n)
{
	int32_t	index;

	index = -1;
	switch (grid_digit(&m_grid, &m_pending_row, n, &index))
	{
		case PICK_ROW:
			setSelectedIndex(index);
			return (true);
		case PICK_TILE:
			switchTo(index);
			return (false);
		case PICK_NONE:
		case PICK_COUNT:
			break ;
	}
	return (false);
}

void	GridBridge::forgetDigit()
{
	m_pending_row = 0;
}

void	GridBridge::activateSelected()
{
	if (m_selected >= 0)
		switchTo(m_selected);
}

/* reads sway off the GUI thread; opened() takes it from there */
void	GridBridge::open()
{
	t_settings	settings;
	t_capture	**cap;
	std::mutex	*lock;

	if (m_state != STATE_CLOSED)
		return ;
	m_state = STATE_OPENING;
	m_clock.start();
	settings = m_settings;
	cap = &m_capture;
	lock = &m_capture_lock;
	off_thread([this, settings, lock, cap]()
		{
			std::shared_ptr<s_open>	state;

			state = read_state(settings, lock, cap);
			QMetaObject::invokeMethod(this, [this, state]() { opened(state); },
				Qt::QueuedConnection);
		});
}

void	GridBridge::opened(std::shared_ptr<s_open> state)
{
	const t_output	*out;
	t_grid_input	in;

	if (m_is_tracing)
		std::fprintf(stderr, "open: sway read in %lld ms, %lld frames, "
			"err %d, allowed %d\n", (long long)m_clock.elapsed(),
			(long long)state->thumbs.size(), state->err, state->is_allowed);
	if (state->err != ERR_OK || !state->is_allowed)
	{
		m_state = STATE_CLOSED;
		return ;
	}
	/* 1. the tiles on the focused output (core/grid) */
	out = &state->tree.outputs[state->tree.focused_output];
	m_output = QString::fromUtf8(out->name);
	m_screen_w = out->rect.w;
	m_screen_h = out->rect.h;
	m_area = t_rect{out->area.x - out->rect.x, out->area.y - out->rect.y,
		out->area.w, out->area.h};
	in.columns = m_settings.columns;
	in.rows = m_settings.rows;
	in.count = m_settings.count;
	in.focus = state->tree.focused_workspace - 1;
	in.screen_w = m_screen_w;
	in.screen_h = m_screen_h;
	in.area = m_area;
	in.spacing_px = GRID_SPACING_PX;
	grid_place(&in, &m_grid);
	/* 2. the windows in each (core/spread), as QML's model */
	m_open = state;
	build_tiles();
	/* 3. the frames and the background */
	m_thumbs->set_all(QHash<qint64, QImage>());
	m_thumb_urls.clear();
	take_thumbs(state->thumbs);
	state->thumbs.clear();
	m_bg_color = QColor::fromRgb(QRgb(state->bg.colour_rgb));
	m_bg_image = state->bg.path[0] != '\0'
		? QUrl::fromLocalFile(QString::fromUtf8(state->bg.path)) : QUrl();
	m_bg_mode = state->bg.mode;
	m_selected = -1;
	m_pending_row = 0;
	emit selectedIndexChanged();
	emit layoutChanged();
	/* 4. up on that output; the zoom starts with the first frame shown */
	QString	output;

	output = m_output;
	off_thread([output]() { notify_hud(true, output.toUtf8().constData()); });
	m_state = STATE_OPEN;
	show_on(m_output);
}

/* QML's tiles from m_open's tree: core/spread's layout of each */
void	GridBridge::build_tiles()
{
	const t_tree	*tree;
	int32_t			i;

	tree = &m_open->tree;
	m_tiles.clear();
	for (i = 0; i < m_grid.count; i++)
	{
		t_spread_look	look;
		t_tile_layout	layout;
		QVariantMap		tile;
		QVariantList	windows;
		QVariantList	stacks;
		int32_t			k;

		look = t_spread_look{m_grid.tiles[i].w, m_grid.tiles[i].h,
			SPREAD_PADDING_PX, SPREAD_ICON_PX, SPREAD_GAP_PX};
		spread_tile(tree, i + 1, &look, NULL, &layout);
		for (k = 0; k < layout.count; k++)
		{
			const t_window	*w = &tree->windows[layout.window[k]];
			QVariantMap		win;

			win["conId"] = qint64(w->con_id);
			win["appId"] = QString::fromUtf8(w->app_id);
			win["title"] = QString::fromUtf8(w->title);
			win["order"] = w->order + (w->is_floating ? GV_WINDOW_CAP : 0);
			win["visible"] = w->is_visible;
			win["movable"] = !w->is_sticky;
			win["screen"] = rect_map(layout.screen[k]);
			win["slot"] = rect_map(layout.slot[k]);
			windows.append(win);
		}
		for (k = 0; k < layout.stack_count; k++)
			stacks.append(rect_map(layout.stacks[k]));
		tile = rect_map(m_grid.tiles[i]);
		tile["workspace"] = i + 1;
		tile["delay"] = m_grid.delay[i];
		tile["windows"] = windows;
		tile["stacks"] = stacks;
		m_tiles.append(tile);
	}
}

/* the index in m_open's tree of the window con_id; -1 when it's gone */
int	GridBridge::find_window(qint64 con_id) const
{
	int32_t	i;

	if (!m_open)
		return (-1);
	for (i = 0; i < m_open->tree.window_count; i++)
	{
		if (m_open->tree.windows[i].con_id == con_id)
			return (i);
	}
	return (-1);
}

/* tile index's layout while window conId is held over tile over (-1: none):
** { slots: { "<conId>": rect }, stacks: [rect], placeholder: rect } with
** placeholder only where the window would land (core/spread B8) */
QVariantMap	GridBridge::dragLayout(int index, qint64 conId, int over)
{
	QVariantMap		result;
	QVariantMap		places;
	QVariantList	stacks;
	t_spread_look	look;
	t_tile_layout	layout;
	t_drag			drag;
	int32_t			k;

	drag.window = find_window(conId);
	if (drag.window < 0 || index < 0 || index >= m_grid.count)
		return (result);
	drag.to = over >= 0 && over < m_grid.count ? over + 1 : 0;
	look = t_spread_look{m_grid.tiles[index].w, m_grid.tiles[index].h,
		SPREAD_PADDING_PX, SPREAD_ICON_PX, SPREAD_GAP_PX};
	spread_tile(&m_open->tree, index + 1, &look, &drag, &layout);
	for (k = 0; k < layout.count; k++)
	{
		if (layout.window[k] != drag.window)
			places[QString::number(m_open->tree.windows[layout.window[k]]
					.con_id)] = rect_map(layout.slot[k]);
		else if (m_open->tree.windows[drag.window].workspace != index + 1)
			result["placeholder"] = rect_map(layout.slot[k]);
	}
	for (k = 0; k < layout.stack_count; k++)
		stacks.append(rect_map(layout.stacks[k]));
	result["slots"] = places;
	result["stacks"] = stacks;
	return (result);
}

void	GridBridge::moveWindow(qint64 conId, int to)
{
	char	command[BRIDGE_COMMAND_CAP];

	if (m_state != STATE_OPEN || find_window(conId) < 0 || to < 0
		|| to >= m_grid.count)
		return ;
	swaytext_move(conId, to + 1, command, sizeof(command));
	refresh(QByteArray(command), QList<qint64>{conId});
}

/* every window of tile from to tile to (sticky ones stay) */
void	GridBridge::moveTile(int from, int to)
{
	static char		command[BRIDGE_TILE_COMMAND_CAP];
	QList<qint64>	moved;
	int32_t			i;

	if (m_state != STATE_OPEN || from < 0 || from >= m_grid.count || to < 0
		|| to >= m_grid.count || swaytext_move_tile(&m_open->tree, from + 1,
			to + 1, command, sizeof(command)) != ERR_OK)
		return ;
	for (i = 0; i < m_open->tree.window_count; i++)
	{
		if (m_open->tree.windows[i].workspace == from + 1)
			moved.append(m_open->tree.windows[i].con_id);
	}
	refresh(QByteArray(command), moved);
}

/* command to sway, then the tree read again off the GUI thread: the tiles
** are laid out anew (sway refused: the old ones, as they are); the moved
** windows' frames follow a little later */
void	GridBridge::refresh(const QByteArray &command, QList<qint64> moved)
{
	off_thread([this, command, moved]()
		{
			std::shared_ptr<s_open>	state;

			state = std::make_shared<s_open>();
			if (swaystate_run(command.constData()) == ERR_OK)
				notify_bar();
			state->err = swaystate_tree(&state->tree);
			QMetaObject::invokeMethod(this, [this, state, moved]()
				{
					if (m_state != STATE_OPEN || state->err != ERR_OK)
					{
						emit layoutChanged();
						return ;
					}
					state->bg = m_open->bg;
					m_open = state;
					build_tiles();
					emit layoutChanged();
					QTimer::singleShot(BRIDGE_RECAPTURE_MS, this,
						[this, moved]() { recapture(moved); });
				}, Qt::QueuedConnection);
		});
}

void	GridBridge::recapture(QList<qint64> moved)
{
	std::shared_ptr<s_open>	state;
	std::mutex				*lock;
	t_capture				**cap;

	if (m_state != STATE_OPEN)
		return ;
	state = m_open;
	lock = &m_capture_lock;
	cap = &m_capture;
	off_thread([this, state, lock, cap, moved]()
		{
			auto	fresh = std::make_shared<QHash<qint64, QImage>>();

			read_thumbs(lock, cap, state->tree, moved, fresh.get());
			QMetaObject::invokeMethod(this, [this, fresh]()
				{
					if (m_state == STATE_OPEN)
						take_thumbs(*fresh);
				}, Qt::QueuedConnection);
		});
}

/* new frames into the provider, each under a new URL so QML loads it */
void	GridBridge::take_thumbs(const QHash<qint64, QImage> &images)
{
	m_generation++;
	m_thumbs->set_some(images);
	for (auto it = images.constBegin(); it != images.constEnd(); ++it)
		m_thumb_urls[QString::number(it.key())] = QString(
			"image://thumb/%1?%2").arg(it.key()).arg(m_generation);
	emit thumbsChanged();
}

void	GridBridge::show_on(const QString &output)
{
	LayerShellQt::Window	*shell;
	QScreen					*screen;

	screen = nullptr;
	for (QScreen *s : QGuiApplication::screens())
	{
		if (s->name() == output)
			screen = s;
	}
	shell = LayerShellQt::Window::get(m_view);
	if (screen != nullptr)
		shell->setScreen(screen);
	else
		shell->setWantsToBeOnActiveScreen(true);
	set_shown(false);
	connect(m_view, &QQuickWindow::frameSwapped, this,
		[this]()
		{
			if (m_is_tracing)
				std::fprintf(stderr, "open: first frame at %lld ms\n",
					(long long)m_clock.elapsed());
			set_shown(true);
		}, Qt::SingleShotConnection);
	m_view->show();
	m_view->requestActivate();
}

void	GridBridge::set_shown(bool is_shown)
{
	if (m_shown == is_shown)
		return ;
	m_shown = is_shown;
	emit shownChanged();
}

/* the command to sway, then the bar's ping, off the GUI thread */
void	GridBridge::send_sway(const QString &command)
{
	QByteArray	text;

	text = command.toUtf8();
	off_thread([text]()
		{
			if (swaystate_run(text.constData()) == ERR_OK)
				notify_bar();
		});
}

/* sway's tree, the output's background and a frame of each window in the
** grid; runs on a worker thread */
static std::shared_ptr<s_open>	read_state(const t_settings &settings,
									std::mutex *lock, t_capture **cap)
{
	std::shared_ptr<s_open>	state;
	const t_output			*out;

	state = std::make_shared<s_open>();
	state->is_allowed = false;
	/* 1. the tree, and may the grid open on the focused output */
	state->err = swaystate_tree(&state->tree);
	if (state->err == ERR_OK && state->tree.focused_output < 0)
		state->err = ERR_NOT_FOUND;
	if (state->err != ERR_OK)
		return (state);
	out = &state->tree.outputs[state->tree.focused_output];
	state->is_allowed = settings_allows(&settings, out->name);
	if (!state->is_allowed)
		return (state);
	/* 2. its background; black when sway won't say */
	if (swaystate_background(out->name, &state->bg) != ERR_OK)
	{
		std::memset(&state->bg, 0, sizeof(state->bg));
		state->bg.mode = BG_SOLID_COLOR;
	}
	/* 3. the frames of the grid's windows */
	QList<qint64>	all;
	int32_t			i;

	for (i = 0; i < state->tree.window_count; i++)
	{
		if (state->tree.windows[i].workspace <= settings.count)
			all.append(state->tree.windows[i].con_id);
	}
	read_thumbs(lock, cap, state->tree, all, &state->thumbs);
	return (state);
}

/* one frame of each window in only, all at once; a broken connection is
** dropped and made again next time. One worker at a time uses it (lock) */
static void	read_thumbs(std::mutex *lock, t_capture **cap, const t_tree &tree,
				const QList<qint64> &only, QHash<qint64, QImage> *thumbs)
{
	std::lock_guard<std::mutex>	held(*lock);
	t_frame						frames[GV_WINDOW_CAP];
	int64_t						ids[GV_WINDOW_CAP];
	int32_t						n;
	int32_t						i;

	if (*cap == nullptr && capture_open(cap) != ERR_OK)
	{
		*cap = nullptr;
		return ;
	}
	n = 0;
	for (i = 0; i < tree.window_count; i++)
	{
		const t_window	*w = &tree.windows[i];

		if (!only.contains(w->con_id) || w->toplevel_id[0] == '\0')
			continue ;
		std::memset(&frames[n], 0, sizeof(frames[n]));
		std::strcpy(frames[n].toplevel_id, w->toplevel_id);
		ids[n] = w->con_id;
		n++;
	}
	if (capture_grab(*cap, frames, n, BRIDGE_CAPTURE_MS) == ERR_IO)
	{
		capture_close(*cap);
		*cap = nullptr;
	}
	for (i = 0; i < n; i++)
	{
		t_frame	*kept;

		if (!frames[i].is_ready)
			continue ;
		kept = new t_frame(frames[i]);
		thumbs->insert(ids[i], QImage(kept->pixels, kept->width,
				kept->height, kept->stride, image_format(kept), free_frame,
				kept));
	}
}

/* the QImage format with the frame's bytes in memory order */
static QImage::Format	image_format(const t_frame *frame)
{
	if (frame->is_red_first)
		return (frame->has_alpha ? QImage::Format_RGBA8888_Premultiplied
			: QImage::Format_RGBX8888);
	return (frame->has_alpha ? QImage::Format_ARGB32_Premultiplied
		: QImage::Format_RGB32);
}

/* QImage's cleanup: the frame's shared memory goes when the image does */
static void	free_frame(void *info)
{
	t_frame	*frame;

	frame = static_cast<t_frame *>(info);
	capture_frame_free(frame);
	delete frame;
}

static QVariantMap	rect_map(t_rect r)
{
	QVariantMap	map;

	map["x"] = r.x;
	map["y"] = r.y;
	map["w"] = r.w;
	map["h"] = r.h;
	return (map);
}

static void	off_thread(std::function<void()> job)
{
	QThread	*thread;

	thread = QThread::create(std::move(job));
	QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
	thread->start();
}
