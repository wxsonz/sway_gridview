# 003 Frames come through a Wayland connection of our own, in shm

Status: accepted; one frame per open became live frames in 004, and
frames stay on the GPU where they can in 005
Date: 2026-12-04

## Context
sway has no plugin API like KWin's `WindowThumbnail`; since 1.11 it offers
ext-image-copy-capture with a source per toplevel (wlroots renders the
window's scene node, so windows on hidden workspaces work: checked
2026-12-04 on sway 1.12 / wlroots 0.20).

## Choice
`sys/capture` opens its own `wl_display`, separate from Qt's, and copies one
frame per window per open into memfd shm (XRGB8888), wrapped by a QImage
without a copy. No dmabuf.

## Why
Keeps the capture in C (APP-1) and off Qt's connection and thread. shm is
the format every compositor offers; dmabuf would save a copy per frame but
ties the bridge to a GPU API. Revisit if live frames are wanted (each would
then be a CPU copy per damage).
