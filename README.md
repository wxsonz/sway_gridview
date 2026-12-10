# sway_gridview

[![check](https://github.com/wxsonz/sway_gridview/actions/workflows/check.yml/badge.svg)](https://github.com/wxsonz/sway_gridview/actions/workflows/check.yml)

KDE Plasma's desktop grid for [sway](https://swaywm.org). Press a key and the screen zooms out to a live
grid of your workspaces: click one to go there, drag windows between them.

![the grid](docs/screenshot.png)

## Install
Needs sway 1.11 or newer and Qt 6.5+. On Arch:
```sh
pacman -S --needed sway qt6-declarative qt6-shadertools qt6-wayland layer-shell-qt mesa libdrm libglvnd cmake
make install            # gridview and gridview-window into ~/.local/bin
```
In `~/.config/sway/config`:
```
exec ~/.local/bin/gridview-window
bindsym --no-repeat $mod+Tab exec ~/.local/bin/gridview toggle
```

Keys, flags, every command and the code layout: [docs/GUIDE.md](docs/GUIDE.md).

## License
[MIT](LICENSE)
