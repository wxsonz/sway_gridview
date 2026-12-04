/* gui/bridge/images.cpp: hands QML the captured frames and the apps'
** icons. gui/bridge/CONTRACT.md */
#include "images.h"

#include <QIcon>
#include <QMutexLocker>

#define IMAGES_ICON_PX 64

ThumbProvider::ThumbProvider()
	: QQuickImageProvider(QQuickImageProvider::Image)
{
}

/* the id is "<conId>?<generation>"; the generation only defeats QML's
** cache from one open to the next */
QImage	ThumbProvider::requestImage(const QString &id, QSize *size,
			const QSize &requested)
{
	QMutexLocker	lock(&m_lock);
	QImage			image;

	(void)requested;
	image = m_images.value(id.section('?', 0, 0).toLongLong());
	if (size != nullptr)
		*size = image.size();
	return (image);
}

void	ThumbProvider::set_all(const QHash<qint64, QImage> &images)
{
	QMutexLocker	lock(&m_lock);

	m_images = images;
}

void	ThumbProvider::set_some(const QHash<qint64, QImage> &images)
{
	QMutexLocker	lock(&m_lock);

	m_images.insert(images);
}

void	ThumbProvider::clear()
{
	QMutexLocker	lock(&m_lock);

	m_images.clear();
}

IconProvider::IconProvider()
	: QQuickImageProvider(QQuickImageProvider::Pixmap)
{
}

/* the app id as an icon name, else its last dotted part lower-cased
** (org.example.App -> app), else a generic program icon */
QPixmap	IconProvider::requestPixmap(const QString &id, QSize *size,
			const QSize &requested)
{
	QIcon	icon;
	QSize	want;
	QPixmap	pixmap;

	want = requested.isValid() ? requested
		: QSize(IMAGES_ICON_PX, IMAGES_ICON_PX);
	icon = QIcon::fromTheme(id);
	if (icon.isNull())
		icon = QIcon::fromTheme(id.section('.', -1).toLower());
	if (icon.isNull())
		icon = QIcon::fromTheme("application-x-executable");
	pixmap = icon.pixmap(want);
	if (size != nullptr)
		*size = pixmap.size();
	return (pixmap);
}
