/* gui/bridge/images.h: the two image providers QML loads from:
** image://thumb (captured frames) and image://icon (the icon theme).
** gui/bridge/CONTRACT.md */
#ifndef IMAGES_H
# define IMAGES_H

# include <QHash>
# include <QImage>
# include <QList>
# include <QMutex>
# include <QSet>
# include <QQuickImageProvider>

# include <memory>

# include "gpu_texture.h"

/* one window's latest frame: in memory, or on the GPU (decisions/005) */
struct Thumb
{
	QImage							image;
	std::shared_ptr<const GpuFrame>	gpu;
};

/* image://thumb/<conId>?<generation>: the latest frame of a window, kept
** between opens (B12), as a texture: a GPU frame's made on the render
** thread (B13) */
class ThumbProvider : public QQuickImageProvider
{
public:
	ThumbProvider();
	QQuickTextureFactory	*requestTexture(const QString &id, QSize *size,
								const QSize &requested) override;
	void			set_some(const QHash<qint64, Thumb> &thumbs);
	QList<qint64>	keep(const QSet<qint64> &ids);
	bool			gpu_failed() const;
	int				gpu_textures() const;

private:
	QMutex							m_lock;
	QHash<qint64, Thumb>			m_thumbs;
	std::shared_ptr<GpuTextures>	m_textures;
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
