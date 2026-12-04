/* sys/capture/capture.h: copies windows' pixels, found by their foreign
** toplevel identifier, through ext-image-copy-capture into shared memory.
** sys/capture/CONTRACT.md */
#ifndef CAPTURE_H
# define CAPTURE_H

# include "core/types.h"

typedef struct s_capture	t_capture;

/* one window's picture; the caller sets toplevel_id, capture_grab the
** rest. pixels stay valid until capture_frame_free. */
typedef struct s_frame
{
	char		toplevel_id[GV_TOPLEVEL_ID_CAP];
	bool		is_ready;
	int32_t		width;
	int32_t		height;
	int32_t		stride;
	uint32_t	format;
	bool		has_alpha;
	bool		is_red_first;
	uint8_t		*pixels;
	size_t		size;
}	t_frame;

t_err	capture_open(t_capture **out);
t_err	capture_grab(t_capture *cap, t_frame *frames, int32_t count,
			int32_t timeout_ms);
void	capture_frame_free(t_frame *frame);
void	capture_close(t_capture *cap);

#endif
