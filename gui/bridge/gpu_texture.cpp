/* gui/bridge/gpu_texture.cpp: GPU frames into textures: EGL import, a blit
** into a texture of our own, mipmaps. gui/bridge/CONTRACT.md B13,
** decisions/005 */
#include "gpu_texture.h"

#include <QMutexLocker>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QQuickWindow>
#include <QSGTexture>

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <drm_fourcc.h>

#include <algorithm>
#include <vector>

extern "C"
{
#include "core/margin/margin.h"
}

/* glEGLImageTargetTexture2DOES (GL_OES_EGL_image), declared here: Qt's GL
** headers and GLES2/gl2ext.h don't go together */
typedef void	(*t_image_target)(GLenum target, void *image);

static GLsizei	level_count(int width, int height);
static EGLImage	import(EGLDisplay display, const t_frame &frame);
static t_crop	crop_of(QOpenGLExtraFunctions *gl, const t_frame &frame,
					QSizeF window);

GpuFrame::GpuFrame(const t_frame &frame, QSizeF window)
	: m_frame(frame), m_window(window)
{
}

GpuFrame::~GpuFrame()
{
	capture_frame_free(&m_frame);
}

void	GpuTextures::bury(unsigned int texture)
{
	QMutexLocker	lock(&m_lock);

	m_dead.append(texture);
}

/* on the render thread, with Qt's context current */
void	GpuTextures::flush()
{
	QMutexLocker	lock(&m_lock);
	QOpenGLContext	*context;

	context = QOpenGLContext::currentContext();
	if (context == nullptr || m_dead.isEmpty())
		return ;
	context->functions()->glDeleteTextures((GLsizei)m_dead.size(),
		m_dead.constData());
	m_dead.clear();
}

void	GpuTextures::set_failed()
{
	m_has_failed.store(true);
}

GpuTextureFactory::GpuTextureFactory(std::shared_ptr<const GpuFrame> frame,
	std::shared_ptr<GpuTextures> textures)
	: m_frame(std::move(frame)), m_textures(std::move(textures))
{
}

/* the dmabuf imported, blitted into a mipmapped texture of our own, cut to
** the window (core/margin); Qt's bindings as they were. nullptr (and the
** failure noted) without GL or when the import fails */
QSGTexture	*GpuTextureFactory::createTexture(QQuickWindow *window) const
{
	const t_frame						&f = m_frame->frame();
	QOpenGLContext						*context;
	QOpenGLExtraFunctions				*gl;
	EGLDisplay							display;
	EGLImage							image;
	t_image_target						target;
	GLint								saved[4];
	GLboolean							is_scissor;
	GLboolean							mask[4];
	GLuint								tex[2];
	GLuint								fbo[2];
	t_crop								crop;

	/* 1. GL, and the dmabuf as an EGL image */
	context = QOpenGLContext::currentContext();
	display = eglGetCurrentDisplay();
	target = (t_image_target)eglGetProcAddress(
			"glEGLImageTargetTexture2DOES");
	image = context != nullptr && target != nullptr
		? import(display, f) : EGL_NO_IMAGE;
	if (image == EGL_NO_IMAGE)
	{
		m_textures->set_failed();
		return (nullptr);
	}
	gl = context->extraFunctions();
	m_textures->flush();
	/* 2. Qt's bindings and the state a blit obeys, kept (Qt leaves its
	** scissor on between frames: the blit would fill only that corner) */
	gl->glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &saved[0]);
	gl->glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &saved[1]);
	gl->glGetIntegerv(GL_ACTIVE_TEXTURE, &saved[2]);
	gl->glActiveTexture(GL_TEXTURE0);
	gl->glGetIntegerv(GL_TEXTURE_BINDING_2D, &saved[3]);
	is_scissor = gl->glIsEnabled(GL_SCISSOR_TEST);
	gl->glGetBooleanv(GL_COLOR_WRITEMASK, mask);
	gl->glDisable(GL_SCISSOR_TEST);
	gl->glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	/* 3. the import's one level, cut to the window, blitted into ours,
	** then the rest */
	gl->glGenTextures(2, tex);
	gl->glBindTexture(GL_TEXTURE_2D, tex[0]);
	target(GL_TEXTURE_2D, image);
	gl->glGenFramebuffers(2, fbo);
	gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo[0]);
	gl->glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
		GL_TEXTURE_2D, tex[0], 0);
	crop = crop_of(gl, f, m_frame->window());
	gl->glBindTexture(GL_TEXTURE_2D, tex[1]);
	gl->glTexStorage2D(GL_TEXTURE_2D, level_count(crop.w, crop.h),
		GL_RGBA8, crop.w, crop.h);
	gl->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo[1]);
	gl->glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
		GL_TEXTURE_2D, tex[1], 0);
	gl->glBlitFramebuffer(crop.x, crop.y, crop.x + crop.w, crop.y + crop.h,
		0, 0, crop.w, crop.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	gl->glGenerateMipmap(GL_TEXTURE_2D);
	/* 4. back as Qt had it; the import goes */
	gl->glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)saved[0]);
	gl->glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)saved[1]);
	gl->glBindTexture(GL_TEXTURE_2D, (GLuint)saved[3]);
	gl->glActiveTexture((GLenum)saved[2]);
	if (is_scissor)
		gl->glEnable(GL_SCISSOR_TEST);
	gl->glColorMask(mask[0], mask[1], mask[2], mask[3]);
	gl->glDeleteFramebuffers(2, fbo);
	gl->glDeleteTextures(1, &tex[0]);
	eglDestroyImage(display, image);
	/* 5. Qt's texture over ours; ours is deleted with it (or at the next
	** import, when no context is current then) */
	QSGTexture							*texture;
	QQuickWindow::CreateTextureOptions	options;
	std::shared_ptr<GpuTextures>		textures;
	GLuint								ours;

	options = QQuickWindow::TextureHasMipmaps;
	options |= f.has_alpha ? QQuickWindow::TextureHasAlphaChannel
		: QQuickWindow::TextureIsOpaque;
	texture = QNativeInterface::QSGOpenGLTexture::fromNative(tex[1], window,
			QSize(crop.w, crop.h), options);
	textures = m_textures;
	ours = tex[1];
	textures->made();
	QObject::connect(texture, &QObject::destroyed, [textures, ours]()
		{
			QOpenGLContext	*now;

			textures->gone();
			now = QOpenGLContext::currentContext();
			if (now != nullptr)
				now->functions()->glDeleteTextures(1, &ours);
			else
				textures->bury(ours);
		});
	return (texture);
}

QSize	GpuTextureFactory::textureSize() const
{
	return (QSize(m_frame->frame().width, m_frame->frame().height));
}

/* with its mipmaps, a third more */
int	GpuTextureFactory::textureByteCount() const
{
	return (m_frame->frame().width * m_frame->frame().height * 4 * 4 / 3);
}

/* none: the pixels never come to memory */
QImage	GpuTextureFactory::image() const
{
	return (QImage());
}

/* down to 1 x 1 */
static GLsizei	level_count(int width, int height)
{
	GLsizei	levels;
	int		side;

	levels = 1;
	for (side = std::max(width, height); side > 1; side >>= 1)
		levels++;
	return (levels);
}

/* the part of the frame (bound as the read framebuffer) to show: when its
** shape isn't the window's, the empty borders are looked for along a few
** rows and columns read back (a few KiB) */
static t_crop	crop_of(QOpenGLExtraFunctions *gl, const t_frame &frame,
					QSizeF window)
{
	std::vector<uint8_t>	rows;
	std::vector<uint8_t>	cols;
	const uint8_t			*row_at[MARGIN_LINES];
	const uint8_t			*col_at[MARGIN_LINES];
	GLint					saved[3];
	int32_t					i;
	t_margins				m;

	if (!margin_is_off(frame.width, frame.height, window.width(),
			window.height()))
		return (t_crop{0, 0, frame.width, frame.height});
	rows.resize((size_t)MARGIN_LINES * (size_t)frame.width * 4);
	cols.resize((size_t)MARGIN_LINES * (size_t)frame.height * 4);
	gl->glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &saved[0]);
	gl->glGetIntegerv(GL_PACK_ALIGNMENT, &saved[1]);
	gl->glGetIntegerv(GL_PACK_ROW_LENGTH, &saved[2]);
	gl->glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
	gl->glPixelStorei(GL_PACK_ALIGNMENT, 4);
	gl->glPixelStorei(GL_PACK_ROW_LENGTH, 0);
	for (i = 0; i < MARGIN_LINES; i++)
	{
		row_at[i] = rows.data() + (size_t)i * (size_t)frame.width * 4;
		col_at[i] = cols.data() + (size_t)i * (size_t)frame.height * 4;
		gl->glReadPixels(0, margin_line(i, frame.height), frame.width, 1,
			GL_RGBA, GL_UNSIGNED_BYTE, rows.data()
			+ (size_t)i * (size_t)frame.width * 4);
		gl->glReadPixels(margin_line(i, frame.width), 0, 1, frame.height,
			GL_RGBA, GL_UNSIGNED_BYTE, cols.data()
			+ (size_t)i * (size_t)frame.height * 4);
	}
	gl->glBindBuffer(GL_PIXEL_PACK_BUFFER, (GLuint)saved[0]);
	gl->glPixelStorei(GL_PACK_ALIGNMENT, saved[1]);
	gl->glPixelStorei(GL_PACK_ROW_LENGTH, saved[2]);
	m = margin_find(row_at, 4, col_at, 4, frame.width, frame.height);
	return (margin_crop(frame.width, frame.height, window.width(),
			window.height(), m));
}

/* the frame's one-plane dmabuf as an EGL image on Qt's display; an
** implicit modifier is left unsaid */
static EGLImage	import(EGLDisplay display, const t_frame &frame)
{
	EGLAttrib	attrs[] = {
		EGL_WIDTH, frame.width,
		EGL_HEIGHT, frame.height,
		EGL_LINUX_DRM_FOURCC_EXT, (EGLAttrib)frame.drm_format,
		EGL_DMA_BUF_PLANE0_FD_EXT, frame.fd,
		EGL_DMA_BUF_PLANE0_OFFSET_EXT, (EGLAttrib)frame.offset,
		EGL_DMA_BUF_PLANE0_PITCH_EXT, frame.stride,
		EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT,
		(EGLAttrib)(frame.modifier & 0xffffffffu),
		EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, (EGLAttrib)(frame.modifier >> 32),
		EGL_NONE
	};

	if (display == EGL_NO_DISPLAY)
		return (EGL_NO_IMAGE);
	if (frame.modifier == DRM_FORMAT_MOD_INVALID)
		attrs[12] = EGL_NONE;
	return (eglCreateImage(display, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT,
			nullptr, attrs));
}
