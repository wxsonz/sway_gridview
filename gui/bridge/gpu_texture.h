/* gui/bridge/gpu_texture.h: a window's frame kept on the GPU (sys/capture's
** dmabuf) and the texture QML draws from it: imported through EGL on Qt's
** render thread and copied into a mipmapped texture of our own, since an
** imported buffer has one level only. gui/bridge/CONTRACT.md B13,
** decisions/005 */
#ifndef GPU_TEXTURE_H
# define GPU_TEXTURE_H

# include <QList>
# include <QMutex>
# include <QQuickTextureFactory>

# include <atomic>
# include <memory>

# include <QSizeF>

extern "C"
{
# include "sys/capture/capture.h"
}

/* the dmabuf of one frame, and the window's size in sway (its shape says
** whether there are empty borders to cut off, core/margin); closed with
** the last reference */
class GpuFrame
{
public:
	GpuFrame(const t_frame &frame, QSizeF window);
	~GpuFrame();
	GpuFrame(const GpuFrame &) = delete;
	GpuFrame	&operator=(const GpuFrame &) = delete;
	const t_frame	&frame() const { return (m_frame); }
	QSizeF			window() const { return (m_window); }

private:
	t_frame	m_frame;
	QSizeF	m_window;
};

/* what every GPU texture shares: GL textures whose QSGTexture went while
** no context was current (deleted at the next import), whether an import
** failed, and how many textures Qt holds (B19) */
class GpuTextures
{
public:
	void	bury(unsigned int texture);
	void	flush();
	void	set_failed();
	bool	has_failed() const { return (m_has_failed.load()); }
	void	made() { m_alive++; }
	void	gone() { m_alive--; }
	int		alive() const { return (m_alive.load()); }

private:
	QMutex				m_lock;
	QList<unsigned int>	m_dead;
	std::atomic<bool>	m_has_failed{false};
	std::atomic<int>	m_alive{0};
};

/* one frame's texture, made on the render thread when QML first draws it;
** cut to the window, so it can be smaller than textureSize() says */
class GpuTextureFactory : public QQuickTextureFactory
{
public:
	GpuTextureFactory(std::shared_ptr<const GpuFrame> frame,
		std::shared_ptr<GpuTextures> textures);
	QSGTexture	*createTexture(QQuickWindow *window) const override;
	QSize		textureSize() const override;
	int			textureByteCount() const override;
	QImage		image() const override;

private:
	std::shared_ptr<const GpuFrame>	m_frame;
	std::shared_ptr<GpuTextures>	m_textures;
};

#endif
