/* gui/bridge/grid_bridge.h: the grid as QML sees it: the last open's
** tiles, and the calls QML makes. gui/bridge/CONTRACT.md */
#ifndef GRID_BRIDGE_H
# define GRID_BRIDGE_H

# include <QColor>
# include <QElapsedTimer>
# include <QObject>
# include <QTimer>
# include <QList>
# include <QVariantList>

# include <functional>
# include <memory>

# include "palette.h"
# include "worker.h"

extern "C"
{
# include "core/grid/grid.h"
# include "core/types.h"
# include "sys/capture/capture.h"
}

class QQuickView;
class ThumbProvider;
struct Thumb;
struct s_open;
struct s_live;

class GridBridge : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool shown READ shown NOTIFY shownChanged)
	Q_PROPERTY(int columns READ columns NOTIFY layoutChanged)
	Q_PROPERTY(int rows READ rows NOTIFY layoutChanged)
	Q_PROPERTY(int count READ count NOTIFY layoutChanged)
	Q_PROPERTY(int focusIndex READ focusIndex NOTIFY layoutChanged)
	Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex
		NOTIFY selectedIndexChanged)
	Q_PROPERTY(int animationMs READ animationMs CONSTANT)
	Q_PROPERTY(qreal screenWidth READ screenWidth NOTIFY layoutChanged)
	Q_PROPERTY(qreal screenHeight READ screenHeight NOTIFY layoutChanged)
	Q_PROPERTY(qreal areaX READ areaX NOTIFY layoutChanged)
	Q_PROPERTY(qreal areaY READ areaY NOTIFY layoutChanged)
	Q_PROPERTY(QVariantList tiles READ tiles NOTIFY layoutChanged)
	Q_PROPERTY(QVariantMap thumbs READ thumbs NOTIFY thumbsChanged)
	Q_PROPERTY(QColor accentColor READ accentColor NOTIFY layoutChanged)
	Q_PROPERTY(QColor cardColor READ cardColor NOTIFY layoutChanged)
	Q_PROPERTY(QColor textColor READ textColor NOTIFY layoutChanged)
	Q_PROPERTY(QColor captionColor READ captionColor NOTIFY layoutChanged)
	Q_PROPERTY(qreal spacing READ spacing CONSTANT)
	Q_PROPERTY(qreal padding READ padding CONSTANT)
	Q_PROPERTY(qreal iconSize READ iconSize CONSTANT)
	Q_PROPERTY(bool sliding READ sliding NOTIFY slideChanged)
	Q_PROPERTY(int slideFrom READ slideFrom NOTIFY slideChanged)
	Q_PROPERTY(int slideTo READ slideTo NOTIFY slideChanged)

public:
	GridBridge(const t_settings &settings, ThumbProvider *thumbs);
	~GridBridge() override;
	void	set_view(QQuickView *view);
	void	command(const QString &line);

	bool			shown() const { return (m_shown); }
	int				columns() const { return (m_grid.columns); }
	int				rows() const { return (m_grid.rows); }
	int				count() const { return (m_grid.count); }
	int				focusIndex() const { return (m_grid.focus); }
	int				selectedIndex() const { return (m_selected); }
	int				animationMs() const { return (m_settings.animation_ms); }
	qreal			screenWidth() const { return (m_screen_w); }
	qreal			screenHeight() const { return (m_screen_h); }
	qreal			areaX() const { return (m_area.x); }
	qreal			areaY() const { return (m_area.y); }
	QVariantList	tiles() const { return (m_tiles); }
	QVariantMap		thumbs() const { return (m_thumb_urls); }
	QColor			accentColor() const { return (m_palette.accent); }
	QColor			cardColor() const { return (m_palette.card); }
	QColor			textColor() const { return (m_palette.text); }
	QColor			captionColor() const { return (m_palette.caption); }
	qreal			spacing() const { return (GRID_SPACING_PX); }
	qreal			padding() const;
	qreal			iconSize() const;
	bool			sliding() const { return (m_is_sliding); }
	int				slideFrom() const { return (m_slide_from); }
	int				slideTo() const { return (m_slide_to); }
	void			setSelectedIndex(int index);

	Q_INVOKABLE void	switchTo(int index);
	Q_INVOKABLE void	focusWindow(int index, qint64 conId);
	Q_INVOKABLE void	close();
	Q_INVOKABLE void	step(int dx, int dy);
	Q_INVOKABLE bool	digit(int n);
	Q_INVOKABLE void	forgetDigit();
	Q_INVOKABLE void	activateSelected();
	Q_INVOKABLE QVariantMap	dragLayout(int index, qint64 conId, int over);
	Q_INVOKABLE void	moveWindow(qint64 conId, int to);
	Q_INVOKABLE void	moveTile(int from, int to);
	Q_INVOKABLE void	slideDone();

signals:
	void	shownChanged();
	void	layoutChanged();
	void	selectedIndexChanged();
	void	quitRequested();
	void	thumbsChanged();
	void	slideChanged();

private:
	enum e_state
	{
		STATE_CLOSED,
		STATE_OPENING,
		STATE_OPEN,
		STATE_CLOSING,
		STATE_SLIDING
	};

	void	warm();
	void	open();
	void	opened(std::shared_ptr<s_open> state);
	void	lay_out(std::shared_ptr<s_open> state);
	void	slide(int32_t workspace, int32_t dx, int32_t dy);
	void	slid(std::shared_ptr<s_open> state);
	void	switch_sway(int32_t workspace);
	void	hide_sway();
	void	aim_reveal(int32_t workspace, qint64 con_id);
	void	reveal_then(std::function<void()> done);
	void	finish_close();
	void	hide_now();
	void	closed();
	void	slide_pending();
	void	start_reading(int32_t also_workspace);
	void	show_on(const QString &output);
	void	place_on(const QString &output);
	void	set_shown(bool is_shown);
	void	send_sway(const QString &command);
	void	build_tiles();
	int		find_window(qint64 con_id) const;
	void	refresh(const QByteArray &command);
	void	pump_live();
	void	take_thumbs(const QHash<qint64, Thumb> &thumbs);

	t_settings		m_settings;
	ThumbProvider	*m_thumbs;
	QQuickView		*m_view;
	e_state			m_state;
	bool			m_shown;
	t_grid			m_grid;
	int				m_selected;
	int32_t			m_pending_row;
	int				m_generation;
	qreal			m_screen_w;
	qreal			m_screen_h;
	t_rect			m_area;
	QVariantList	m_tiles;
	/* read at each open, off the GUI thread (B15) */
	Palette			m_palette;
	QString			m_output;
	/* the workspace the last open or slide started on: its number (0 when
	** named) and its name */
	int32_t			m_origin_workspace;
	QByteArray		m_origin_name;
	/* see-through (B18): the command that brings sway back off the hidden
	** workspace (empty: it isn't there), and the workspace that goes to,
	** which a step waiting meanwhile goes from */
	QByteArray		m_reveal;
	int32_t			m_reveal_workspace;
	/* that command is on its way; a slide asked meanwhile, done after it */
	bool			m_is_revealing;
	bool			m_has_pending_slide;
	int32_t			m_pending_slide[3];
	/* the slide (B17): the workspace it goes to (the last asked), and once
	** shown, the pan's two tile indexes */
	int32_t			m_slide_workspace;
	bool			m_is_sliding;
	int				m_slide_from;
	int				m_slide_to;
	QElapsedTimer	m_clock;
	/* GRIDVIEW_TRACE: the longest gap between frames while closing */
	QElapsedTimer	m_frame_clock;
	qint64			m_longest_frame_ms;
	std::shared_ptr<s_open>	m_open;
	QVariantMap		m_thumb_urls;
	bool			m_is_tracing;
	/* frames on the GPU (B13): Qt draws with OpenGL, and no import failed */
	bool			m_is_gpu;
	/* live frames (decisions/004): the tick, a pump on its way, and how
	** many frames came since the open (for GRIDVIEW_TRACE) */
	QTimer			m_live_timer;
	bool			m_is_pumping;
	int				m_live_frames;
	/* the capture connection and the windows it follows: the worker's
	** alone */
	std::unique_ptr<s_live>	m_live;
	/* sway, the capture connection (m_live) and audio-hud, in order */
	Worker			m_worker;
};

#endif
