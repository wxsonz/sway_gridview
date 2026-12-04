# 002 The window stays running

Status: accepted (the owner's choice, 2026-12-04)
Date: 2026-12-04

## Context
Starting Qt and loading the QML for every toggle would delay each open.

## Choice
`gridview-window` stays up, hidden, listening on
`$XDG_RUNTIME_DIR/gridview-<display>.sock`; `gridview toggle` sends it a
line and starts it if it isn't there.

## Why
Measured (headless sway, pixman, Qt software renderer, 6 foot windows on
1920x1080): open to the overlay's first frame 67 ms warm (116 ms the first
time); reading sway and capturing the windows is 52 ms of it. The cost:
70 MB resident at start, 103 MB after six opens (Qt's caches), 0 CPU idle.
Not measured on the real GPU or the 2560x1440 panel.
