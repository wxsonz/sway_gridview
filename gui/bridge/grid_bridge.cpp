/* gui/bridge/grid_bridge.cpp: opens and closes the grid: reads sway on
** the worker thread, turns core/grid's and core/spread's results into QML's
** model, and sends QML's choices back to sway. gui/bridge/CONTRACT.md */
#include "grid_bridge.h"
#include "images.h"

#include <QGuiApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QImage>
#include <QQuickView>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QScreen>
#include <QSet>
#include <QTimer>
#include <QVariantMap>

#include <LayerShellQt/Window>
#include <wayland-client.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>

extern "C"
{
#include "core/margin/margin.h"
#include "core/settings/settings.h"
#include "core/spread/spread.h"
#include "core/swaytext/swaytext.h"
#include "sys/notify/notify.h"
#include "sys/swaystate/swaystate.h"
}

/* how long an open waits for the windows' first frames */
#define BRIDGE_CAPTURE_MS 300
/* how long the copy of every window at start may take */
#define BRIDGE_WARM_MS 2000
/* live frames' widest when sway names no focused output */
#define BRIDGE_MAX_WIDTH_PX 1280
/* live frames: the pump's tick, so at most ~30 frames a second per window
** (decisions/004) */
#define BRIDGE_LIVE_FRAME_MS 100
/* the same for frames on the GPU, which cost a blit (decisions/005) */
#define BRIDGE_GPU_FRAME_MS 33
#define BRIDGE_COMMAND_CAP 128
/* back from the hidden workspace (B18): a name escaped, twice, and a
** focus */
#define BRIDGE_REVEAL_CAP 512
/* a whole tile's moves: GV_WINDOW_CAP of about 60 bytes */
#define BRIDGE_TILE_COMMAND_CAP 16384
#define BRIDGE_HIDE_SLACK_MS 30

/* what one open read off the GUI thread */
struct s_open
{
	t_err					err;
	bool					is_allowed;
	t_tree					tree;
	Palette					palette;
	QHash<qint64, Thumb>	thumbs;
};

/* the capture connection and the con_id of each window it follows (window
** i of sys/capture is followed[i]), with its size in sway (sizes[i], to cut
** its frames to it: core/margin); the first full_count keep their size,
** the others are scaled to max_width at most (B11); is_gpu: the GPU is
** preferred (B13). Only the worker touches it */
struct s_live
{
	t_capture		*capture;
	QList<qint64>	followed;
	QList<QSizeF>	sizes;
	int32_t			full_count;
	int32_t			max_width;
	bool			is_gpu;
};

static std::shared_ptr<s_open>	read_state(const t_settings &settings,
									s_live *live, int32_t also_workspace);
static void						follow(s_live *live, const t_tree &tree,
									int32_t count, bool is_warming,
									int32_t also_workspace,
									QHash<qint64, Thumb> *thumbs);
static void						pump(s_live *live, int32_t timeout_ms,
									bool is_asking,
									QHash<qint64, Thumb> *thumbs);
static bool						watch(s_live *live, const char **ids,
									int32_t count, int32_t now_count);
static void						drop(s_live *live);
static void						raise_notifications(void);
static void						free_frame(void *info);
static QImage::Format				image_format(const t_frame *frame);
static QVariantMap				rect_map(t_rect r);

GridBridge::GridBridge(const t_settings &settings, ThumbProvider *thumbs)
	: m_settings(settings), m_thumbs(thumbs), m_view(nullptr),
	m_state(STATE_CLOSED), m_shown(false),
	m_selected(-1), m_pending_row(0), m_generation(0), m_screen_w(1),
	m_screen_h(1), m_area{0, 0, 1, 1},
	m_origin_workspace(0), m_reveal_workspace(0),
	m_is_revealing(false), m_has_pending_slide(false),
	m_pending_slide{0, 0, 0}, m_slide_workspace(0), m_is_sliding(false),
	m_slide_from(-1), m_slide_to(-1), m_longest_frame_ms(0),
	m_is_tracing(qEnvironmentVariableIsSet("GRIDVIEW_TRACE")),
	m_is_gpu(QQuickWindow::graphicsApi() == QSGRendererInterface::OpenGL
		&& !qEnvironmentVariableIsSet("GRIDVIEW_NO_GPU_FRAMES")),
	m_is_pumping(false), m_live_frames(0),
	m_live(new s_live{nullptr, {}, {}, 0, 0, m_is_gpu})
{
	std::memset(&m_grid, 0, sizeof(m_grid));
	m_grid.columns = settings.columns;
	m_grid.rows = settings.rows;
	m_live_timer.setInterval(BRIDGE_LIVE_FRAME_MS);
	connect(&m_live_timer, &QTimer::timeout, this, &GridBridge::pump_live);
	warm();
}

/* the worker first: a job still reading may be using m_live (B10) */
GridBridge::~GridBridge()
{
	m_worker.stop();
	drop(m_live.get());
}

/* GRIDVIEW_TRACE also times the close's frames: a stall there is what the
** eye sees as a close that isn't smooth */
void	GridBridge::set_view(QQuickView *view)
{
	m_view = view;
	if (!m_is_tracing)
		return ;
	connect(m_view, &QQuickWindow::frameSwapped, this, [this]()
		{
			if (m_state == STATE_CLOSING && m_frame_clock.isValid())
				m_longest_frame_ms = std::max(m_longest_frame_ms,
						m_frame_clock.elapsed());
			m_frame_clock.start();
		});
}

/* a line from the control socket (sys/ctl) */
void	GridBridge::command(const QString &line)
{
	if (line == "open" || (line == "toggle" && m_state == STATE_CLOSED))
		open();
	else if (line == "close" || (line == "toggle" && m_state == STATE_OPEN))
		close();
	else if (line.startsWith("slide "))
	{
		QStringList	words;
		bool		is_number[3];
		int			n[3];

		words = line.mid(6).split(' ', Qt::SkipEmptyParts);
		n[0] = words.value(0).toInt(&is_number[0]);
		n[1] = words.value(1).toInt(&is_number[1]);
		n[2] = words.value(2).toInt(&is_number[2]);
		if (words.size() == 1 && is_number[0])
			slide(n[0], 0, 0);
		else if (words.size() == 3 && is_number[0] && is_number[1]
			&& is_number[2])
			slide(n[0], n[1], n[2]);
	}
	else if (line == "quit")
	{
		QByteArray	reveal;

		/* sway back off the hidden workspace first (B18) */
		reveal = m_reveal;
		m_worker.run([this, reveal]()
			{
				if (!reveal.isEmpty())
					swaystate_run(reveal.constData());
				QMetaObject::invokeMethod(this, [this]()
					{
						emit quitRequested();
					}, Qt::QueuedConnection);
			});
	}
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

/* the grid zooms into the tile, and sway goes there at its end (B3) */
void	GridBridge::switchTo(int index)
{
	if (m_state != STATE_OPEN || index < 0 || index >= m_grid.count)
		return ;
	aim_reveal(index + 1, -1);
	m_grid.focus = index;
	emit layoutChanged();
	finish_close();
}

void	GridBridge::focusWindow(int index, qint64 conId)
{
	if (m_state != STATE_OPEN || index < 0 || index >= m_grid.count)
		return ;
	aim_reveal(index + 1, conId);
	m_grid.focus = index;
	emit layoutChanged();
	finish_close();
}

/* back to where the grid opened: sway goes there at the zoom's end, as
** the hidden workspace was left aimed (B2) */
void	GridBridge::close()
{
	if (m_state != STATE_OPEN)
		return ;
	finish_close();
}

/* the zoom back; at its end sway leaves the hidden workspace (m_reveal),
** and once it has, the overlay hides (B18) */
void	GridBridge::finish_close()
{
	QString	output;

	m_state = STATE_CLOSING;
	m_live_timer.stop();
	m_longest_frame_ms = 0;
	m_frame_clock.start();
	set_shown(false);
	output = m_output;
	m_worker.run([output]()
		{
			notify_hud(false, output.toUtf8().constData());
		});
	QTimer::singleShot(m_settings.animation_ms + BRIDGE_HIDE_SLACK_MS, this,
		[this]()
		{
			reveal_then([this]() { closed(); });
		});
}

/* the zoom has ended, the overlay is gone and sway is where it goes:
** nothing is followed, and a slide asked meanwhile starts */
void	GridBridge::closed()
{
	s_live	*live;

	/* 1. out of sight (reveal_then hid it): nothing is followed */
	live = m_live.get();
	m_worker.run([live]()
		{
			if (live->capture != nullptr)
				capture_watch(live->capture, nullptr, 0, 0);
			live->followed.clear();
		});
	if (m_is_tracing)
		std::fprintf(stderr, "close: %d live frames while open, "
			"%lld windows framed, longest frame %lld ms\n",
			m_live_frames, (long long)m_thumb_urls.size(),
			(long long)m_longest_frame_ms);
	/* 2. the open's state goes; the frames stay (B12), QML lets go of
	** them (their textures went with the overlay, B19) */
	m_thumb_urls.clear();
	emit thumbsChanged();
	m_open.reset();
	m_state = STATE_CLOSED;
	/* 3. a slide that waited (B17) */
	slide_pending();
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

/* every window on the grid's workspaces copied once on the worker, so the
** first open has a picture for each (B12) */
void	GridBridge::warm()
{
	s_live	*live;
	int32_t	count;

	live = m_live.get();
	count = m_settings.count;
	m_worker.run([this, live, count]()
		{
			auto	tree = std::make_unique<t_tree>();
			auto	thumbs = std::make_shared<QHash<qint64, Thumb>>();

			if (swaystate_tree(tree.get()) != ERR_OK)
				return ;
			follow(live, *tree, count, true, 0, thumbs.get());
			if (live->capture != nullptr)
				capture_watch(live->capture, nullptr, 0, 0);
			live->followed.clear();
			QMetaObject::invokeMethod(this, [this, thumbs]()
				{
					m_thumbs->set_some(*thumbs);
				}, Qt::QueuedConnection);
		});
}

/* reads sway on the worker; opened() takes it from there */
void	GridBridge::open()
{
	if (m_state != STATE_CLOSED)
		return ;
	m_state = STATE_OPENING;
	start_reading(0);
}

/* sway, huewire's colours and the first frames (those of the focused
** workspace and also_workspace, 0 for none) on the worker, then opened()
** or, sliding, slid(). A GPU frame that failed to become a texture puts
** this read and the rest on shm */
void	GridBridge::start_reading(int32_t also_workspace)
{
	t_settings	settings;
	s_live		*live;
	bool		is_gpu;

	m_clock.start();
	if (m_is_gpu && m_thumbs->gpu_failed())
	{
		m_is_gpu = false;
		std::fprintf(stderr, "gridview: a GPU frame didn't import; frames "
			"in memory from now on (decisions/005)\n");
	}
	settings = m_settings;
	live = m_live.get();
	is_gpu = m_is_gpu;
	m_worker.run([this, settings, live, is_gpu, also_workspace]()
		{
			std::shared_ptr<s_open>	state;

			/* a new connection when the GPU is given up on */
			if (live->is_gpu != is_gpu)
			{
				drop(live);
				live->is_gpu = is_gpu;
			}
			state = read_state(settings, live, also_workspace);
			QMetaObject::invokeMethod(this, [this, state]()
				{
					if (m_state == STATE_SLIDING)
						slid(state);
					else
						opened(state);
				}, Qt::QueuedConnection);
		});
}

void	GridBridge::opened(std::shared_ptr<s_open> state)
{
	if (m_is_tracing)
	{
		std::fprintf(stderr, "open: sway read in %lld ms, %lld frames, "
			"err %d, allowed %d\n", (long long)m_clock.elapsed(),
			(long long)state->thumbs.size(), state->err, state->is_allowed);
		std::fprintf(stderr, "open: %d frame textures kept from before\n",
			m_thumbs->gpu_textures());
	}
	if (state->err != ERR_OK || !state->is_allowed)
	{
		m_state = STATE_CLOSED;
		return ;
	}
	/* 1. the model */
	lay_out(state);
	/* 2. up on that output; the zoom starts with the first frame shown */
	QString	output;

	output = m_output;
	m_worker.run([output]()
		{
			notify_hud(true, output.toUtf8().constData());
		});
	m_state = STATE_OPEN;
	show_on(m_output);
	/* 3. the windows go live once the zoom has ended (B11), the ones not
	** framed yet asked at once: a copy makes sway read the window back,
	** and on a GPU that stalls our frames */
	m_live_frames = 0;
	m_live_timer.setInterval(m_is_gpu ? BRIDGE_GPU_FRAME_MS
		: BRIDGE_LIVE_FRAME_MS);
	QTimer::singleShot(m_settings.animation_ms, this, [this]()
		{
			if (m_state != STATE_OPEN)
				return ;
			m_live_timer.start();
			pump_live();
		});
}

/* `slide <n> [<dx> <dy>]` (B17, decisions/006): sway switched at the end
** of the overlay panning there; or the plain switch. A step (dx, dy) goes
** from where a slide or the grid is going, not from sway, which is on the
** hidden workspace meanwhile (B18) */
void	GridBridge::slide(int32_t workspace, int32_t dx, int32_t dy)
{
	bool	is_step;

	is_step = dx != 0 || dy != 0;
	/* 1. sway being sent back: after that, from there */
	if (m_is_revealing || m_state == STATE_CLOSING)
	{
		m_has_pending_slide = true;
		m_pending_slide[0] = workspace;
		m_pending_slide[1] = dx;
		m_pending_slide[2] = dy;
		return ;
	}
	/* 2. sliding already: the target moves, and once panning the pan
	** turns there; sway goes there at the end */
	if (m_state == STATE_SLIDING)
	{
		if (is_step)
			workspace = grid_neighbour(m_settings.columns, m_settings.rows,
					m_slide_workspace, dx, dy);
		if (!m_is_sliding)
			m_slide_workspace = workspace;
		else if (grid_slides(m_settings.count, m_slide_workspace, workspace))
		{
			if (m_is_tracing)
				std::fprintf(stderr, "slide: turned to %d at %lld ms\n",
					workspace, (long long)m_clock.elapsed());
			m_slide_workspace = workspace;
			m_slide_to = workspace - 1;
			aim_reveal(workspace, -1);
			emit slideChanged();
		}
		else if (workspace != m_slide_workspace)
		{
			m_slide_workspace = workspace;
			aim_reveal(workspace, -1);
		}
		return ;
	}
	/* 3. the grid open: into that tile, or out to a workspace beyond it */
	if (m_state == STATE_OPEN)
	{
		if (is_step)
			workspace = grid_neighbour(m_settings.columns, m_settings.rows,
					m_origin_workspace, dx, dy);
		if (workspace >= 1 && workspace <= m_grid.count)
			switchTo(workspace - 1);
		else
		{
			aim_reveal(workspace, -1);
			finish_close();
		}
		return ;
	}
	/* 4. the grid's read on, or no animation: the plain switch */
	if (m_state != STATE_CLOSED || m_settings.animation_ms == 0)
	{
		switch_sway(workspace);
		return ;
	}
	/* 5. the read, as an open's, with the target's frames too */
	m_state = STATE_SLIDING;
	m_slide_workspace = workspace;
	start_reading(workspace);
}

/* the slide that came while sway was being sent back, from where it went
** (a step from there) */
void	GridBridge::slide_pending()
{
	int32_t	workspace;

	if (!m_has_pending_slide)
		return ;
	m_has_pending_slide = false;
	workspace = m_pending_slide[0];
	if (m_pending_slide[1] != 0 || m_pending_slide[2] != 0)
		workspace = grid_neighbour(m_settings.columns, m_settings.rows,
				m_reveal_workspace, m_pending_slide[1], m_pending_slide[2]);
	slide(workspace, 0, 0);
}

/* the slide's read is in: the overlay at the zoom's start (the focused tile
** over the desktop), the keyboard left where it is; on its first frame
** sway goes to the hidden workspace behind it and QML starts the pan */
void	GridBridge::slid(std::shared_ptr<s_open> state)
{
	LayerShellQt::Window	*shell;

	if (m_is_tracing)
		std::fprintf(stderr, "slide: sway read in %lld ms, %lld frames\n",
			(long long)m_clock.elapsed(), (long long)state->thumbs.size());
	/* 1. nowhere to slide: the plain switch */
	if (state->err != ERR_OK || !state->is_allowed
		|| !grid_slides(m_settings.count, state->tree.focused_workspace,
			m_slide_workspace))
	{
		m_state = STATE_CLOSED;
		switch_sway(m_slide_workspace);
		return ;
	}
	/* 2. the model, and the overlay without the keyboard */
	lay_out(state);
	m_slide_from = state->tree.focused_workspace - 1;
	m_slide_to = m_slide_workspace - 1;
	shell = LayerShellQt::Window::get(m_view);
	shell->setKeyboardInteractivity(
		LayerShellQt::Window::KeyboardInteractivityNone);
	place_on(m_output);
	/* 3. shown: sway goes to the hidden workspace behind it, and the pan
	** starts */
	connect(m_view, &QQuickWindow::frameSwapped, this,
		[this]()
		{
			if (m_is_tracing)
				std::fprintf(stderr, "slide: first frame at %lld ms\n",
					(long long)m_clock.elapsed());
			m_slide_to = m_slide_workspace - 1;
			raise_notifications();
			hide_sway();
			aim_reveal(m_slide_workspace, -1);
			m_is_sliding = true;
			emit slideChanged();
		}, Qt::SingleShotConnection);
	m_view->show();
}

/* QML's pan has ended: the overlay goes and sway to the target, and the
** windows aren't followed */
void	GridBridge::slideDone()
{
	if (m_state != STATE_SLIDING || !m_is_sliding || m_is_revealing)
		return ;
	if (m_is_tracing)
		std::fprintf(stderr, "slide: done at %lld ms\n",
			(long long)m_clock.elapsed());
	reveal_then([this]()
		{
			s_live	*live;

			m_state = STATE_CLOSED;
			m_is_sliding = false;
			emit slideChanged();
			live = m_live.get();
			m_worker.run([live]()
				{
					if (live->capture != nullptr)
						capture_watch(live->capture, nullptr, 0, 0);
					live->followed.clear();
				});
			slide_pending();
		});
}

/* the overlay unmapped, and that sent to sway at once: Qt would send it
** only once the GUI thread is back in its event loop, past the render
** thread's wait, and sway, already showing the windows again, would draw
** a frame with both (a see-through window then looks solid; B18) */
void	GridBridge::hide_now()
{
	auto	*wayland = qGuiApp->nativeInterface<
		QNativeInterface::QWaylandApplication>();

	m_view->hide();
	if (wayland != nullptr && wayland->display() != nullptr)
		wl_display_flush(wayland->display());
}

/* sway to the empty workspace, behind the overlay's first frame, so the
** wallpaper shows through it; back is to where it started until told
** otherwise (B18). Not when sway is there already */
void	GridBridge::hide_sway()
{
	char	command[BRIDGE_COMMAND_CAP];

	if (swaytext_hide(m_origin_name.constData(), command, sizeof(command))
		!= ERR_OK)
		return ;
	aim_reveal(m_origin_workspace, -1);
	send_sway(command);
}

/* where sway goes when it leaves the hidden workspace: workspace, or with
** 0 the one the grid opened on (by name); then the window con_id focused
** (-1: none) */
void	GridBridge::aim_reveal(int32_t workspace, qint64 con_id)
{
	char	command[BRIDGE_REVEAL_CAP];
	char	focus[BRIDGE_COMMAND_CAP];

	/* 1. a workspace without a number: the one the grid opened on */
	if (workspace <= 0)
		workspace = m_origin_workspace;
	swaytext_reveal(workspace, m_origin_name.constData(), command,
		sizeof(command));
	m_reveal = QByteArray(command);
	m_reveal_workspace = workspace;
	/* 2. the window, which sway shows wherever it is */
	if (con_id < 0)
		return ;
	swaytext_focus(con_id, focus, sizeof(focus));
	m_reveal += "; ";
	m_reveal += focus;
}

/* the overlay unmapped, then at once sway sent off the hidden workspace
** (m_reveal; nothing when sway is on no errand), back to back on the GUI
** thread so both reach sway before its next frame (B18): sway shown the
** windows first drew a frame with the overlay still over them (a
** see-through window solid for a frame), as Qt's hide() first waits for
** the render thread's frame, up to a whole one. The worker connects, so
** the command still comes after every job asked before it (B8) and the GUI
** thread only writes; the worker reads the answer. Then done; a slide
** asked meanwhile waits (B17) */
void	GridBridge::reveal_then(std::function<void()> done)
{
	QByteArray	command;

	command = m_reveal;
	m_reveal.clear();
	m_is_revealing = true;
	m_worker.run([this, command, done]()
		{
			int		fd;

			fd = -1;
			if (!command.isEmpty() && swaystate_connect(&fd) != ERR_OK)
				fd = -1;
			QMetaObject::invokeMethod(this, [this, command, done, fd]()
				{
					/* 1. the overlay gone, then at once the command */
					hide_now();
					if (fd >= 0 && swaystate_send(fd, command.constData())
						== ERR_OK)
					{
						/* 2. sway's answer, on the worker */
						m_worker.run([fd]()
							{
								swaystate_finish(fd);
								notify_bar();
							});
					}
					m_is_revealing = false;
					done();
				}, Qt::QueuedConnection);
		});
}

void	GridBridge::switch_sway(int32_t workspace)
{
	char	command[BRIDGE_COMMAND_CAP];

	swaytext_switch(workspace, command, sizeof(command));
	send_sway(command);
}

/* an open's or a slide's read made the model: the tiles on the focused
** output (core/grid), the windows in each (core/spread), the frames and
** the colours */
void	GridBridge::lay_out(std::shared_ptr<s_open> state)
{
	const t_output	*out;
	t_grid_input	in;

	/* 1. the tiles on the focused output (core/grid) */
	out = &state->tree.outputs[state->tree.focused_output];
	m_output = QString::fromUtf8(out->name);
	m_origin_workspace = state->tree.focused_workspace;
	m_origin_name = QByteArray(out->current_name);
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
	/* 3. the frames: those kept of windows still there (B12), the fresh
	** ones over them; and the colours */
	QSet<qint64>	ids;
	int32_t			i;

	for (i = 0; i < state->tree.window_count; i++)
		ids.insert(state->tree.windows[i].con_id);
	if (m_is_tracing)
	{
		int	on_gpu;

		on_gpu = 0;
		for (const Thumb &thumb : state->thumbs)
			on_gpu += thumb.gpu != nullptr;
		std::fprintf(stderr, "open: %d of the frames on the GPU\n", on_gpu);
	}
	m_generation++;
	m_thumb_urls.clear();
	for (qint64 id : m_thumbs->keep(ids))
		m_thumb_urls[QString::number(id)] = QString(
			"image://thumb/%1?%2").arg(id).arg(m_generation);
	take_thumbs(state->thumbs);
	state->thumbs.clear();
	if (m_is_tracing)
		std::fprintf(stderr, "open: %lld windows pictured at the start\n",
			(long long)m_thumb_urls.size());
	m_palette = state->palette;
	m_selected = -1;
	m_pending_row = 0;
	emit selectedIndexChanged();
	emit layoutChanged();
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
			win["opacity"] = settings_opacity(&m_settings, w->app_id) / 100.0;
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
	refresh(QByteArray(command));
}

/* every window of tile from to tile to (sticky ones stay) */
void	GridBridge::moveTile(int from, int to)
{
	QByteArray	command;

	if (m_state != STATE_OPEN || from < 0 || from >= m_grid.count || to < 0
		|| to >= m_grid.count)
		return ;
	command.resize(BRIDGE_TILE_COMMAND_CAP);
	if (swaytext_move_tile(&m_open->tree, from + 1, to + 1, command.data(),
			command.size()) != ERR_OK)
		return ;
	command.truncate(std::strlen(command.constData()));
	refresh(command);
}

/* command to sway, then the tree read again on the worker: the tiles are
** laid out anew (sway refused: the old ones, as they are); the moved
** windows' new frames come live once they redraw (B11). The worker keeps
** the order, so a later move's tree always lands after this one's (B8) */
void	GridBridge::refresh(const QByteArray &command)
{
	m_worker.run([this, command]()
		{
			std::shared_ptr<s_open>	state;

			state = std::make_shared<s_open>();
			if (swaystate_run(command.constData()) == ERR_OK)
				notify_bar();
			state->err = swaystate_tree(&state->tree);
			QMetaObject::invokeMethod(this, [this, state]()
				{
					if (m_state != STATE_OPEN || state->err != ERR_OK)
					{
						emit layoutChanged();
						return ;
					}
					m_open = state;
					build_tiles();
					emit layoutChanged();
				}, Qt::QueuedConnection);
		});
}

/* the live tick: the frames that came since the last, then every window
** asked for its next. One pump at a time: ticks while the worker is busy
** (a sway command) are skipped, not queued */
void	GridBridge::pump_live()
{
	s_live	*live;

	if (m_is_pumping)
		return ;
	m_is_pumping = true;
	live = m_live.get();
	m_worker.run([this, live]()
		{
			auto	fresh = std::make_shared<QHash<qint64, Thumb>>();

			pump(live, 0, true, fresh.get());
			QMetaObject::invokeMethod(this, [this, fresh]()
				{
					m_is_pumping = false;
					if (fresh->isEmpty() || m_state == STATE_CLOSED)
						return ;
					m_live_frames += fresh->size();
					take_thumbs(*fresh);
				}, Qt::QueuedConnection);
		});
}

/* new frames into the provider, each under a new URL so QML loads it */
void	GridBridge::take_thumbs(const QHash<qint64, Thumb> &thumbs)
{
	m_generation++;
	m_thumbs->set_some(thumbs);
	for (auto it = thumbs.constBegin(); it != thumbs.constEnd(); ++it)
		m_thumb_urls[QString::number(it.key())] = QString(
			"image://thumb/%1?%2").arg(it.key()).arg(m_generation);
	emit thumbsChanged();
}

void	GridBridge::show_on(const QString &output)
{
	LayerShellQt::Window	*shell;

	shell = LayerShellQt::Window::get(m_view);
	shell->setKeyboardInteractivity(
		LayerShellQt::Window::KeyboardInteractivityExclusive);
	place_on(output);
	set_shown(false);
	connect(m_view, &QQuickWindow::frameSwapped, this,
		[this]()
		{
			if (m_is_tracing)
				std::fprintf(stderr, "open: first frame at %lld ms\n",
					(long long)m_clock.elapsed());
			if (m_state == STATE_OPEN)
				hide_sway();
			set_shown(true);
			raise_notifications();
		}, Qt::SingleShotConnection);
	m_view->show();
	m_view->requestActivate();
}

/* the overlay is a full-screen layer surface mapped last, so it covers the
** desktop theme's notifications (~/_dot/w_swaytheme's session host, on the
** same Overlay layer): once it shows, the host maps them again, on top.
** Nothing happens without that host. */
static void	raise_notifications(void)
{
	const QString	host = QDir::homePath()
		+ "/.config/w_swaytheme/current/host";

	if (!QFileInfo::exists(host + "/shell.qml"))
		return ;
	QProcess::startDetached("qs", {"-p", host, "ipc", "call", "host",
		"raise"});
}

/* the overlay on that output (sway's name), the focused one if Qt has
** no screen of that name */
void	GridBridge::place_on(const QString &output)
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
}

void	GridBridge::set_shown(bool is_shown)
{
	if (m_shown == is_shown)
		return ;
	m_shown = is_shown;
	emit shownChanged();
}

/* the command to sway, then the bar's ping, on the worker */
void	GridBridge::send_sway(const QString &command)
{
	QByteArray	text;

	text = command.toUtf8();
	m_worker.run([text]()
		{
			if (swaystate_run(text.constData()) == ERR_OK)
				notify_bar();
		});
}

/* sway's tree, huewire's colours, and the grid's windows followed
** from now on with their first frames; runs on the worker */
static std::shared_ptr<s_open>	read_state(const t_settings &settings,
									s_live *live, int32_t also_workspace)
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
	/* 2. huewire's colours */
	state->palette = palette_load();
	/* 3. the grid's windows, followed; the focused workspace's first
	** frames (the zoom starts on them), and a slide's target's */
	follow(live, state->tree, settings.count, false, also_workspace,
		&state->thumbs);
	return (state);
}

/* follows the windows on the grid's workspaces (1..count) from now on,
** and waits for the first frames of those on the focused workspace and
** also_workspace (a slide's target; 0: none), kept full size; the others
** are asked at the next pump that asks (B1, B17). Warming: all of them
** asked and waited for, all scaled (B12) */
static void	follow(s_live *live, const t_tree &tree, int32_t count,
				bool is_warming, int32_t also_workspace,
				QHash<qint64, Thumb> *thumbs)
{
	const char	*ids[GV_WINDOW_CAP];
	int32_t		n;
	int32_t		now_count;
	int32_t		asked;
	int32_t		pass;
	int32_t		i;

	/* 1. the windows there, the focused workspace's and also_workspace's
	** first (pass 0), as capture_watch asks the first now_count at once */
	live->followed.clear();
	live->sizes.clear();
	n = 0;
	now_count = 0;
	for (pass = 0; pass < 2; pass++)
	{
		for (i = 0; i < tree.window_count; i++)
		{
			const t_window	*w = &tree.windows[i];

			if (w->workspace > count || w->toplevel_id[0] == '\0'
				|| (w->workspace == tree.focused_workspace
					|| w->workspace == also_workspace) != (pass == 0))
				continue ;
			ids[n] = w->toplevel_id;
			live->followed.append(w->con_id);
			live->sizes.append(QSizeF(w->rect.w, w->rect.h));
			n++;
		}
		if (pass == 0)
			now_count = n;
	}
	live->full_count = is_warming ? 0 : now_count;
	live->max_width = tree.focused_output >= 0
		? (int32_t)tree.outputs[tree.focused_output].rect.w / 2
		: BRIDGE_MAX_WIDTH_PX;
	/* 2. a session on each, on the connection kept since the last open;
	** sway may have dropped it while the grid was closed (sys/capture
	** B10): then once more on a new one (B16) */
	asked = is_warming ? n : now_count;
	if (!watch(live, ids, n, asked) && !watch(live, ids, n, asked))
	{
		drop(live);
		return ;
	}
	/* 3. their first frames; the rest stay unasked through the zoom */
	pump(live, is_warming ? BRIDGE_WARM_MS : BRIDGE_CAPTURE_MS, false,
		thumbs);
}

/* the frames that came (waiting up to timeout_ms for first ones): a GPU
** frame as it is (cut on the render thread), a frame in memory as a QImage
** that owns it, cut to the window; then
** (is_asking) every window asked for its next. A broken connection is
** dropped and made again at the next open */
static void	pump(s_live *live, int32_t timeout_ms, bool is_asking,
				QHash<qint64, Thumb> *thumbs)
{
	t_frame	frames[GV_WINDOW_CAP];
	t_err	err;
	int32_t	i;

	if (live->capture == nullptr)
		return ;
	err = capture_pump(live->capture, frames, live->followed.size(),
			timeout_ms);
	for (i = 0; i < live->followed.size(); i++)
	{
		t_frame	*kept;
		QImage	image;
		t_crop	crop;

		if (!frames[i].is_ready)
			continue ;
		if (frames[i].is_gpu)
		{
			thumbs->insert(live->followed[i], Thumb{QImage(),
					std::make_shared<const GpuFrame>(frames[i],
						live->sizes[i])});
			continue ;
		}
		kept = new t_frame(frames[i]);
		crop = margin_crop_pixels(kept->pixels, kept->stride, kept->width,
				kept->height, live->sizes[i].width(),
				live->sizes[i].height());
		image = QImage(kept->pixels + (size_t)crop.y * (size_t)kept->stride
				+ (size_t)crop.x * 4, crop.w, crop.h, kept->stride,
				image_format(kept), free_frame, kept);
		/* a copy at most max_width wide; the frame goes with the wrapper */
		if (i >= live->full_count && image.width() > live->max_width)
			image = image.scaledToWidth(live->max_width,
					Qt::SmoothTransformation);
		thumbs->insert(live->followed[i], Thumb{image, nullptr});
	}
	if (err != ERR_OK)
		drop(live);
	else if (is_asking)
		capture_ask(live->capture);
}

/* the windows followed on the live connection, made first when there is
** none; false, and the connection closed, when it broke */
static bool	watch(s_live *live, const char **ids, int32_t count,
				int32_t now_count)
{
	/* 1. the connection */
	if (live->capture == nullptr)
	{
		if (capture_open(&live->capture) != ERR_OK)
		{
			live->capture = nullptr;
			return (false);
		}
		if (live->is_gpu)
			capture_prefer_gpu(live->capture);
	}
	/* 2. the sessions */
	if (capture_watch(live->capture, ids, count, now_count) == ERR_OK)
		return (true);
	capture_close(live->capture);
	live->capture = nullptr;
	return (false);
}

static void	drop(s_live *live)
{
	if (live->capture != nullptr)
		capture_close(live->capture);
	live->capture = nullptr;
	live->followed.clear();
	live->sizes.clear();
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
