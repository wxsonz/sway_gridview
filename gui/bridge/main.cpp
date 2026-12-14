/* gui/bridge/main.cpp: gridview-window, the resident window: reads its
** flags, listens on the control socket, and keeps a hidden layer-shell
** overlay that opens on request. gui/bridge/CONTRACT.md */
#include "grid_bridge.h"
#include "images.h"
#include "worker.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickView>
#include <QSocketNotifier>
#include <QSurfaceFormat>
#include <QVariantMap>

#include <LayerShellQt/Window>

#include <cstdio>

extern "C"
{
#include "core/settings/settings.h"
#include "sys/ctl/ctl.h"
}

#define EXIT_USAGE 2
#define EXIT_NOT_HERE 3
#define CTL_LINE_CAP 64

static bool	read_flags(int argc, char **argv, t_settings *settings);
static void	make_overlay(QQuickView *view);

int	main(int argc, char **argv)
{
	t_settings	settings;
	int			fd;
	t_err		err;

	/* 1. the flags, before Qt takes any of its own */
	if (!read_flags(argc, argv, &settings))
	{
		std::fputs("usage: gridview-window [--columns N] [--rows N] "
			"[--count N] [--animation-ms N] [--allowed-output NAME]\n"
			"       [--window-opacity APP=PERCENT]...\n", stderr);
		return (EXIT_USAGE);
	}
	/* 2. Wayland (layer shell needs it), and the control socket: one window
	** per session */
	if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
		qputenv("QT_QPA_PLATFORM", "wayland");
	QGuiApplication	app(argc, argv);

	err = ctl_listen(&fd);
	if (err != ERR_OK)
	{
		std::fprintf(stderr, "gridview-window: %s\n", err == ERR_REFUSED
			? "already running" : "no control socket (XDG_RUNTIME_DIR)");
		return (EXIT_NOT_HERE);
	}
	/* 3. the bridge and the hidden overlay with the QML in it */
	ThumbProvider	*thumbs = new ThumbProvider();
	GridBridge		bridge(settings, thumbs);
	QQuickView		view;

	view.engine()->addImageProvider("thumb", thumbs);
	view.engine()->addImageProvider("icon", new IconProvider());
	/* clear, so the output's wallpaper shows through (B18) */
	QSurfaceFormat	format = view.format();

	format.setAlphaBufferSize(8);
	view.setFormat(format);
	view.setColor(Qt::transparent);
	view.setResizeMode(QQuickView::SizeRootObjectToView);
	/* hidden, the scene graph and its textures go (about half the video
	** memory); the GL context stays, as making it again costs an open
	** some 60 ms (B19) */
	view.setPersistentSceneGraph(false);
	view.setInitialProperties(QVariantMap{
		{"grid", QVariant::fromValue(static_cast<QObject *>(&bridge))}});
	view.setSource(QUrl("qrc:/gridview/Main.qml"));
	if (view.status() != QQuickView::Ready)
	{
		for (const QQmlError &e : view.errors())
			std::fprintf(stderr, "gridview-window: %s\n",
				e.toString().toUtf8().constData());
		return (1);
	}
	make_overlay(&view);
	bridge.set_view(&view);
	/* 4. a client on the socket: its line is read on the control worker,
	** since a slow client could hold ctl_accept for seconds (B9); the
	** notifier rests meanwhile, so one client is read at a time */
	QSocketNotifier	notifier(fd, QSocketNotifier::Read);
	Worker			control;

	QObject::connect(&notifier, &QSocketNotifier::activated, &bridge,
		[fd, &bridge, &notifier, &control]()
		{
			notifier.setEnabled(false);
			control.run([fd, &bridge, &notifier]()
				{
					char	line[CTL_LINE_CAP];
					QString	text;
					bool	is_read;

					is_read = ctl_accept(fd, line, sizeof(line)) == ERR_OK;
					if (is_read)
						text = QString::fromUtf8(line);
					QMetaObject::invokeMethod(&bridge,
						[&bridge, &notifier, is_read, text]()
						{
							notifier.setEnabled(true);
							if (is_read)
								bridge.command(text);
						}, Qt::QueuedConnection);
				});
		});
	QObject::connect(&bridge, &GridBridge::quitRequested, &app,
		&QCoreApplication::quit);
	int	code;

	/* 5. run; the control worker stops before its socket closes */
	code = app.exec();
	control.stop();
	ctl_close(fd);
	return (code);
}

static bool	read_flags(int argc, char **argv, t_settings *settings)
{
	const char *const	*args;
	int					at;

	args = (const char *const *)argv;
	settings_default(settings);
	at = 1;
	while (at < argc)
	{
		int	used;

		used = settings_take(settings, argc, args, at);
		if (used <= 0)
			return (false);
		at += used;
	}
	return (settings_finish(settings) == ERR_OK);
}

/* an overlay over the whole free area of an output (exclusive zone 0: bars
** stay visible), taking the keyboard while it is up */
static void	make_overlay(QQuickView *view)
{
	LayerShellQt::Window	*shell;

	shell = LayerShellQt::Window::get(view);
	shell->setLayer(LayerShellQt::Window::LayerOverlay);
	shell->setAnchors(LayerShellQt::Window::Anchors(
		LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom
		| LayerShellQt::Window::AnchorLeft
		| LayerShellQt::Window::AnchorRight));
	shell->setExclusiveZone(0);
	shell->setKeyboardInteractivity(
		LayerShellQt::Window::KeyboardInteractivityExclusive);
	shell->setScope("gridview");
}
