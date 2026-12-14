/* gui/bridge/images.cpp: hands QML the captured frames and the apps'
** icons. gui/bridge/CONTRACT.md */
#include "images.h"

#include <QIcon>
#include <QMutexLocker>

#define IMAGES_ICON_PX 64

ThumbProvider::ThumbProvider()
	: QQuickImageProvider(QQuickImageProvider::Texture),
	m_textures(std::make_shared<GpuTextures>())
{
}

/* the id is "<conId>?<generation>"; the generation only defeats QML's
** cache from one frame to the next */
QQuickTextureFactory	*ThumbProvider::requestTexture(const QString &id,
							QSize *size, const QSize &requested)
{
	QMutexLocker	lock(&m_lock);
	Thumb			thumb;

	(void)requested;
	thumb = m_thumbs.value(id.section('?', 0, 0).toLongLong());
	if (thumb.gpu != nullptr)
	{
		if (size != nullptr)
			*size = QSize(thumb.gpu->frame().width,
					thumb.gpu->frame().height);
		return (new GpuTextureFactory(thumb.gpu, m_textures));
	}
	if (thumb.image.isNull())
		return (nullptr);
	if (size != nullptr)
		*size = thumb.image.size();
	return (QQuickTextureFactory::textureFactoryForImage(thumb.image));
}

void	ThumbProvider::set_some(const QHash<qint64, Thumb> &thumbs)
{
	QMutexLocker	lock(&m_lock);

	m_thumbs.insert(thumbs);
}

/* did a GPU frame fail to become a texture (decisions/005) */
bool	ThumbProvider::gpu_failed() const
{
	return (m_textures->has_failed());
}

/* the frames' textures Qt holds now (B19) */
int	ThumbProvider::gpu_textures() const
{
	return (m_textures->alive());
}

/* drops the frames of windows not in ids; the ones left */
QList<qint64>	ThumbProvider::keep(const QSet<qint64> &ids)
{
	QMutexLocker	lock(&m_lock);

	m_thumbs.removeIf([&ids](const QHash<qint64, Thumb>::iterator &it)
		{
			return (!ids.contains(it.key()));
		});
	return (m_thumbs.keys());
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
