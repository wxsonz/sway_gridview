# 007 The grid is see-through: sway shows an empty workspace under it

Status: accepted (the owner's choice, 2026-12-12)
Date: 2026-12-12

## Context
The overlay was opaque, painted with the colour or picture of sway's
`output * bg` line (read from its config). A live wallpaper (a video, or
`~/_dot/ascii_bg_nature`'s asciibg, on the layer-shell background layer)
turned into that plain colour for every slide and while the grid was up.
gridview can't capture the background layer alone: sway offers output and
window capture, not layers. The overlay was opaque only because sway's
real windows were under it.

## Choice
The overlay is drawn with a clear background, so whatever is on the
output's background shows through it, live. To keep the real windows out
of sight, sway switches to an empty workspace, `gridview`
(`SWAYTEXT_HIDDEN`), on the overlay's first frame, where the frames cover
the windows exactly, and leaves it for the chosen one only at the end:
at the close's last frame or the slide's, with the frames again where the
windows will be. The overlay hides once sway has answered. A window that
opened on `gridview` meanwhile is taken along to where sway goes.

## Why
The other ways lose something: a picture of the wallpaper saved now and
then is stale (the strands jump at each end of the slide); turning every
window's opacity to 0 can't put it back, since sway's IPC doesn't tell a
window's opacity, and a crash would leave the windows invisible. A crash
here leaves sway on an empty workspace, one key away from any other.

## Cost
- Bars and scripts see a workspace named `gridview` while the grid or a
  slide is up (`~/_dot/sway/bar` keeps showing the last grid workspace),
  and two workspace events per slide.
- A sticky window goes along to `gridview` as sway takes it to every
  workspace, so it shows at its real place under the grid.
- sway's `workspace back_and_forth` goes to `gridview` after a grid or a
  slide (it's gone by then, so sway makes it again, empty).
- `gridview where` says `row 1 col 1` while the grid is up (a named
  workspace counts as 1).

## Later (2026-12-12)
The overlay's unmap and the command that takes sway back leave the GUI
thread back to back, unmap first. The command sent from the worker while
Qt's `hide()` waited on the render thread reached sway up to a frame
earlier, and sway drew that frame with the overlay still over the windows:
a see-through window (`--window-opacity`) showed solid for a frame at the
end of every slide and close. The worker still connects (it can wait on a
busy sway) and reads the answer; the GUI thread only writes.
