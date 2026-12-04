/* gui/bridge/images.h: the two image providers QML loads from:
** image://thumb (captured frames) and image://icon (the icon theme).
** gui/bridge/CONTRACT.md */
#ifndef IMAGES_H
# define IMAGES_H

# include <QHash>
# include <QImage>
# include <QMutex>
# include <QQuickImageProvider>

/* image://thumb/<conId>?<generation>: the last open's frame of a window */
class ThumbProvider : public QQuickImageProvider
{
public:
	ThumbProvider();
	QImage	requestImage(const QString &id, QSize *size,
				const QSize &requested) override;
	void	set_all(const QHash<qint64, QImage> &images);
	void	set_some(const QHash<qint64, QImage> &images);
	void	clear();

private:
	QMutex					m_lock;
	QHash<qint64, QImage>	m_images;
};

/* image://icon/<appId>: the theme's icon for an app id */
class IconProvider : public QQuickImageProvider
{
public:
	IconProvider();
	QPixmap	requestPixmap(const QString &id, QSize *size,
				const QSize &requested) override;
};

#endif
