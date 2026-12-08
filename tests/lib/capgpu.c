/* tests/lib/capgpu.c: one window copied once in shm, then followed with the
** GPU preferred; each GPU frame is imported through EGL (GBM on the render
** node), read back, and printed as the same 8x8 grid of colour samples as
** the shm frame, so a test can compare them: sys/capture B9.
** tests/lib/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/capture/capture.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <fcntl.h>
#include <gbm.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define CG_FIRST_MS 2000
#define CG_PUMP_MS 20
/* samples a side */
#define CG_GRID 8

typedef struct s_gl
{
	struct gbm_device					*gbm;
	EGLDisplay							display;
	PFNGLEGLIMAGETARGETTEXTURE2DOESPROC	target;
	GLuint								fbo;
}	t_gl;

static int		shm_once(const char *id);
static int		gpu_follow(const char *id, t_gl *gl, int32_t ms);
static bool		gl_open(t_gl *gl, const char *node);
static bool		gl_print(t_gl *gl, const t_frame *frame);
static void		print_shm(const t_frame *frame);
static int64_t	now_ms(void);

int	main(int argc, char **argv)
{
	t_gl	gl;
	int		code;

	if (argc != 4)
	{
		fputs("usage: capgpu <toplevel_id> <render_node> MS\n", stderr);
		return (2);
	}
	/* 1. the shm frame first, the reference */
	code = shm_once(argv[1]);
	if (code != 0)
		return (code);
	/* 2. then GPU frames, each read back */
	if (!gl_open(&gl, argv[2]))
	{
		fputs("capgpu: no EGL on that node\n", stderr);
		return (1);
	}
	return (gpu_follow(argv[1], &gl, atoi(argv[3])));
}

/* one frame in shm, printed; 3 without a capturing compositor */
static int	shm_once(const char *id)
{
	t_capture	*cap;
	t_frame		frame;
	const char	*ids[1];

	if (capture_open(&cap) != ERR_OK)
		return (3);
	ids[0] = id;
	capture_watch(cap, ids, 1, 1);
	if (capture_pump(cap, &frame, 1, CG_FIRST_MS) != ERR_OK
		|| !frame.is_ready)
	{
		capture_close(cap);
		return (1);
	}
	print_shm(&frame);
	capture_frame_free(&frame);
	capture_close(cap);
	return (0);
}

/* follows the window for ms with the GPU preferred; 0 when a GPU frame
** came */
static int	gpu_follow(const char *id, t_gl *gl, int32_t ms)
{
	t_capture	*cap;
	t_frame		frame;
	const char	*ids[1];
	int64_t		end;
	int32_t		wait_ms;
	int32_t		gpu_frames;

	if (capture_open(&cap) != ERR_OK)
		return (3);
	capture_prefer_gpu(cap);
	ids[0] = id;
	capture_watch(cap, ids, 1, 1);
	gpu_frames = 0;
	wait_ms = CG_FIRST_MS;
	end = now_ms() + ms;
	while (now_ms() < end)
	{
		if (capture_pump(cap, &frame, 1, wait_ms) != ERR_OK)
			break ;
		wait_ms = CG_PUMP_MS;
		if (frame.is_ready && !frame.is_gpu)
			printf("shm-frame %d %d\n", frame.width, frame.height);
		else if (frame.is_ready && gl_print(gl, &frame))
			gpu_frames++;
		if (frame.is_ready)
			capture_frame_free(&frame);
		fflush(stdout);
		capture_ask(cap);
	}
	capture_close(cap);
	return (gpu_frames > 0 ? 0 : 1);
}

/* EGL on GBM on the render node, a GLES context with nothing to draw on,
** and a framebuffer to read through */
static bool	gl_open(t_gl *gl, const char *node)
{
	int			fd;
	EGLContext	context;
	EGLint		attrs[3];

	fd = open(node, O_RDWR | O_CLOEXEC);
	if (fd < 0)
		return (false);
	gl->gbm = gbm_create_device(fd);
	if (gl->gbm == NULL)
		return (false);
	gl->display = eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR, gl->gbm, NULL);
	if (gl->display == EGL_NO_DISPLAY
		|| !eglInitialize(gl->display, NULL, NULL)
		|| !eglBindAPI(EGL_OPENGL_ES_API))
		return (false);
	attrs[0] = EGL_CONTEXT_MAJOR_VERSION;
	attrs[1] = 2;
	attrs[2] = EGL_NONE;
	context = eglCreateContext(gl->display, EGL_NO_CONFIG_KHR,
			EGL_NO_CONTEXT, attrs);
	if (context == EGL_NO_CONTEXT
		|| !eglMakeCurrent(gl->display, EGL_NO_SURFACE, EGL_NO_SURFACE,
			context))
		return (false);
	gl->target = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)eglGetProcAddress(
			"glEGLImageTargetTexture2DOES");
	glGenFramebuffers(1, &gl->fbo);
	return (gl->target != NULL);
}

/* the GPU frame imported, read back at the grid's points, printed */
static bool	gl_print(t_gl *gl, const t_frame *frame)
{
	EGLAttrib		attrs[17];
	EGLImage		image;
	GLuint			texture;
	unsigned char	px[4];
	int32_t			i;

	/* 1. the dmabuf as an EGL image, and a texture on it */
	attrs[0] = EGL_WIDTH;
	attrs[1] = frame->width;
	attrs[2] = EGL_HEIGHT;
	attrs[3] = frame->height;
	attrs[4] = EGL_LINUX_DRM_FOURCC_EXT;
	attrs[5] = frame->drm_format;
	attrs[6] = EGL_DMA_BUF_PLANE0_FD_EXT;
	attrs[7] = frame->fd;
	attrs[8] = EGL_DMA_BUF_PLANE0_OFFSET_EXT;
	attrs[9] = frame->offset;
	attrs[10] = EGL_DMA_BUF_PLANE0_PITCH_EXT;
	attrs[11] = frame->stride;
	attrs[12] = EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT;
	attrs[13] = (EGLAttrib)(frame->modifier & 0xffffffffu);
	attrs[14] = EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT;
	attrs[15] = (EGLAttrib)(frame->modifier >> 32);
	attrs[16] = EGL_NONE;
	image = eglCreateImage(gl->display, EGL_NO_CONTEXT,
			EGL_LINUX_DMA_BUF_EXT, NULL, attrs);
	if (image == EGL_NO_IMAGE)
		return (false);
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	gl->target(GL_TEXTURE_2D, image);
	/* 2. read through the framebuffer: texel row 0 is the picture's top,
	** as in memory */
	glBindFramebuffer(GL_FRAMEBUFFER, gl->fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
		GL_TEXTURE_2D, texture, 0);
	printf("gpu %d %d", frame->width, frame->height);
	for (i = 0; i < CG_GRID * CG_GRID; i++)
	{
		glReadPixels((2 * (i % CG_GRID) + 1) * frame->width / (2 * CG_GRID),
			(2 * (i / CG_GRID) + 1) * frame->height / (2 * CG_GRID), 1, 1,
			GL_RGBA, GL_UNSIGNED_BYTE, px);
		printf(" %d,%d,%d", px[0], px[1], px[2]);
	}
	printf("\n");
	glDeleteTextures(1, &texture);
	eglDestroyImage(gl->display, image);
	return (true);
}

/* the shm frame's samples at the same points, red first */
static void	print_shm(const t_frame *frame)
{
	int32_t			i;
	int32_t			x;
	int32_t			y;
	const uint8_t	*p;

	printf("shm %d %d", frame->width, frame->height);
	for (i = 0; i < CG_GRID * CG_GRID; i++)
	{
		x = (2 * (i % CG_GRID) + 1) * frame->width / (2 * CG_GRID);
		y = (2 * (i / CG_GRID) + 1) * frame->height / (2 * CG_GRID);
		p = frame->pixels + (size_t)y * (size_t)frame->stride
			+ (size_t)x * 4;
		if (frame->is_red_first)
			printf(" %d,%d,%d", p[0], p[1], p[2]);
		else
			printf(" %d,%d,%d", p[2], p[1], p[0]);
	}
	printf("\n");
}

static int64_t	now_ms(void)
{
	struct timespec	ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ((int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}
