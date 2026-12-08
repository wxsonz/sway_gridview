# 005 Frames stay on the GPU when sway and Qt can share them

Status: accepted
Date: 2026-12-05

## Context
KDE's grid draws each window's own texture: it runs inside KWin. sway has
no plugin API, and Wayland lets no client borrow another's buffer, so every
picture is a copy (003). In shm that copy is a read back: sway's GPU
renderer stops to move the window into our memory, and we upload it again
as a texture. With 15 windows live (004) that made the grid lag at rest.

ext-image-copy-capture also takes dmabufs. Measured 2026-12-05 on the
owner's laptop (sway 1.12, NVIDIA RTX 4060 laptop, driver 620): sway offers
XR24 and AR24 on the NVIDIA render node with 6 modifiers; a GBM buffer is
made in 0.06 ms, sway copies a 2558x1414 window into it in 2 ms (a GPU
blit, no read back), and EGL imports it (EGL_EXT_image_dma_buf_import). An
imported buffer has one level only (its mip levels are incomplete), so a
GPU blit into a texture of our own with mipmaps follows: 0.2 ms of CPU,
about 0.5 ms with the GPU waited for.

## Choice
When Qt draws with OpenGL, sys/capture is asked to prefer GPU frames: each
frame is a new one-plane GBM buffer (as each shm frame is a new memfd), and
what is handed over is its dmabuf fd, size, stride, format and modifier.
The bridge's image provider turns it into a texture on Qt's render thread
(import, blit, mipmaps); nothing passes through memory. GPU frames aren't
scaled down (004's half size was for the upload) and come up to 30 a
second again.

shm stays: for the CLI (it writes files), Qt's software renderer (the
tests), a compositor that offers no dmabuf, and as the fallback when an
import fails (the next open goes back to shm and says so in the trace).
`GRIDVIEW_NO_GPU_FRAMES=1` forces it.

## Why
It is the closest a client gets to KWin's own textures: one GPU copy per
changed frame, no stall in sway, no upload in Qt.

## Cost
- New dependencies: gbm and libdrm's headers (sys/capture), EGL (the
  bridge), the linux-dmabuf protocol.
- Video memory instead of system memory: a kept frame is its dmabuf (about
  15 MB for a 1440p window), and a shown one its texture too.
- sway's GPU and Qt's must be the same one: on a laptop where Qt draws on
  the other GPU the import fails and shm takes over.
