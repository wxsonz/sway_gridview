# CONTRACT: core/margin/

## Job
Cut a window's frame down to the window. sway copies a window with every
surface it has, so a client's own drawn shadow (Electron, GTK) or a popup
past its edge (Zen keeps one up and to the left) comes as empty borders,
black in the frame, and the window sits off-centre and small in its
thumbnail.

## Owns
Nothing.

## Publishes
- `margin_is_off(frame_w, frame_h, window_w, window_h) -> bool`: the
  frame's shape is more than `MARGIN_SLACK_PX` off the window's (sway's
  `window_rect`, any scale); only then are borders looked for
- `margin_line(i, length)`: where line `i` of `MARGIN_LINES` sits across a
  length
- `margin_find(rows, row_step, cols, col_step, frame_w, frame_h) ->
  t_margins`: the black border on each side, seen along `MARGIN_LINES` rows
  (at `margin_line(i, frame_h)`) and columns (at `margin_line(i, frame_w)`);
  a pixel is 4 bytes with its colour in the first three
- `margin_crop(frame_w, frame_h, window_w, window_h, margins) -> t_crop`:
  the part of the frame to show, frame px
- `margin_crop_pixels(pixels, stride, frame_w, frame_h, window_w,
  window_h) -> t_crop`: the three above for a frame in memory (whole when
  its shape is already the window's)

## Uses
`core/types.h`, the C maths library.

## Behaviours (tests/core/margin)
- **B1** A frame of the window's shape (within `MARGIN_SLACK_PX`) is not
  off; one with borders that change its shape is.
- **B2** Each border is the shortest black run seen from its side across
  the lines; a pixel with any colour stops it, its fourth byte doesn't.
- **B3** The crop is the frame inside its borders when that has the
  window's shape.
- **B4** When a border ran on into the window's own black (Discord's black
  stream view at its bottom), the window's size comes from the other pair
  of borders and its shape, and it starts at the leading border: the
  biggest crop that fits both runs on every side.
- **B6** The whole frame when no crop fits: the frame has no borders, or is
  all black. (Black of the window's own at both ends of a pair still gives
  a crop, a little off: the runs can't tell which end it is.)
- **B5** `margin_crop_pixels` doesn't look at a frame of the window's shape
  (a black-edged terminal stays whole) and cuts one that isn't.
