/* sys/capture/capture.h: follows windows, found by their foreign toplevel
** identifier, and copies each new picture of them into shared memory or a
** GPU buffer (ext-image-copy-capture). sys/capture/CONTRACT.md */
#ifndef CAPTURE_H
# define CAPTURE_H

# include "core/types.h"

typedef struct s_capture	t_capture;

/* one picture of a window; capture_pump hands it over, and its pixels
** (shm) or its dmabuf (is_gpu) are the caller's until capture_frame_free */
typedef struct s_frame
{
	char		toplevel_id[GV_TOPLEVEL_ID_CAP];
	bool		is_ready;
	int32_t		width;
	int32_t		height;
	int32_t		stride;
	bool		has_alpha;
	bool		is_gpu;
	uint32_t	format;
	bool		is_red_first;
	uint8_t		*pixels;
	size_t		size;
	int			fd;
	uint32_t	drm_format;
	uint64_t	modifier;
	uint32_t	offset;
}	t_frame;

t_err	capture_open(t_capture **out);
void	capture_prefer_gpu(t_capture *cap);
t_err	capture_watch(t_capture *cap, const char *const *ids, int32_t count,
			int32_t now_count);
t_err	capture_pump(t_capture *cap, t_frame *frames, int32_t count,
			int32_t timeout_ms);
void	capture_ask(t_capture *cap);
void	capture_frame_free(t_frame *frame);
void	capture_close(t_capture *cap);

#endif
