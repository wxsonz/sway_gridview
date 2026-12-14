# tests/gui/gpu.sh: gui/bridge's B13 under sway's GPU renderer, with Qt
# drawing in OpenGL: the frames come on the GPU, and the grid at rest looks
# as it does with them in memory (GRIDVIEW_NO_GPU_FRAMES); and gui/qml's
# B11, which needs shaders: a see-through window given --window-opacity
# shows the wallpaper through it; and bridge B18-B19. Skips (77) where
# there is no render node, as in CI. gui/bridge/CONTRACT.md, gui/qml/CONTRACT.md
set -u
node=$(ls /dev/dri/renderD* 2>/dev/null | head -1)
[ -n "$node" ] && [ -r "$node" ] || { echo "skipped: no render node"; exit 77; }
command -v grim >/dev/null && command -v magick >/dev/null \
	|| { echo "skipped: needs grim and magick"; exit 77; }
source "$GV_TESTLIB/hsway.sh"
export HSWAY_RENDERER=gles2 WLR_RENDER_DRM_DEVICE=$node
fail=0
# the share of colour samples whose difference is over 10%, in thousandths
differ()
{
	magick "$1" "$2" -compose difference -composite -threshold 10% \
		-format '%[fx:round(mean*1000)]' info:
}
# grid PNG [ENV...]: a window with that environment, opened; at rest, the
# grid's picture in PNG; then quit
grid()
{
	local png=$1
	shift
	env "$@" "$GRIDVIEW_WINDOW" --animation-ms 100 ${FLAGS:-} \
		2>>"$HSWAY_DIR/window.log" &
	wpid=$!
	for i in $(seq 1 100); do
		[ -S "$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock" ] && break
		sleep 0.05
	done
	"$GRIDVIEW" toggle
	sleep 1
	grim "$png"
	"$GRIDVIEW" quit
	for i in $(seq 1 40); do kill -0 $wpid 2>/dev/null || break; sleep 0.05; done
}

hsway_start
swaymsg -q "workspace number 1; exec foot -a red -o colors-dark.background=c03020 sh -c 'ls -l /; exec sleep 600'"
hsway_window green 2 'ls -la /usr; sleep 600'
hsway_window third 7
swaymsg -q 'workspace number 1'
sleep 0.5
export QT_QPA_PLATFORM=wayland GRIDVIEW_TRACE=1 QT_FORCE_STDERR_LOGGING=1

grid "$HSWAY_DIR/gpu.png"
grep -q "open: 1 of the frames on the GPU" "$HSWAY_DIR/window.log" \
	|| { echo "FAIL: B13 no GPU frames: $(grep 'GPU' "$HSWAY_DIR/window.log")"; fail=1; }
grep -q "didn't import" "$HSWAY_DIR/window.log" \
	&& { echo "FAIL: B13 an import failed"; fail=1; }
grid "$HSWAY_DIR/shm.png" GRIDVIEW_NO_GPU_FRAMES=1
grep -q "open: 0 of the frames on the GPU" "$HSWAY_DIR/window.log" \
	|| { echo "FAIL: B13 GRIDVIEW_NO_GPU_FRAMES ignored"; fail=1; }
# the same grid: only scaling and mipmaps may differ, a little
diff=$(differ "$HSWAY_DIR/gpu.png" "$HSWAY_DIR/shm.png")
[ "${diff:-1000}" -lt 10 ] || { echo "FAIL: B13 GPU and memory grids differ: $diff/1000"; fail=1; }
# and it is a grid, not two blank screens alike
red=$(magick "$HSWAY_DIR/gpu.png" -fuzz 12% -fill white -opaque '#c03020' \
	-fill black +opaque white -format '%[fx:round(mean*1000)]' info:)
[ "${red:-0}" -gt 2 ] || { echo "FAIL: B13 the red window isn't drawn: $red/1000"; fail=1; }

# qml B11: a terminal 30% opaque black on 3, over a green wallpaper; at
# rest its thumbnail's middle is the wallpaper (darkened by the tile's
# tint) through it, as on the desktop; without the flag, black
swaymsg -q 'output * bg #00ff00 solid_color'
swaymsg -q "workspace number 3; exec foot -a glass -T glass -o colors-dark.alpha=0.3 -o colors-dark.background=000000 sh -c 'exec sleep 600'"
for i in $(seq 1 100); do
	swaymsg -t get_tree -r | grep -q '"app_id": "glass"' && break
	sleep 0.05
done
swaymsg -q 'workspace number 1'
sleep 0.5
at=$("$GRIDVIEW" layout --json | jq -r '.tiles[2] as $t | $t.windows[0].slot
	| "\(($t.rect.x + .x + .w / 2) | floor) \(($t.rect.y + .y + .h / 2) | floor)"')
green() { magick "$1" -crop "1x1+${at% *}+${at#* }" -format '%[fx:round(p{0,0}.g*255)]' info:; }
FLAGS="--window-opacity glass=30" grid "$HSWAY_DIR/glass.png"
grid "$HSWAY_DIR/solid.png"
g=$(green "$HSWAY_DIR/glass.png")
[ "${g:-0}" -gt 90 ] || { echo "FAIL: qml B11 no wallpaper through the window: green $g"; fail=1; }
g=$(green "$HSWAY_DIR/solid.png")
[ "${g:-255}" -lt 20 ] || { echo "FAIL: qml B11 see-through without the flag: green $g"; fail=1; }

# bridge B18: the overlay's last frame and the windows it covered never
# share a frame. A slide from 3 to 4, two such windows: green 179 at the
# middle of the screen throughout; the overlay over the window, 126
swaymsg -q "workspace number 4; exec foot -a glass -T glass4 -o colors-dark.alpha=0.3 -o colors-dark.background=000000 sh -c 'exec sleep 600'"
for i in $(seq 1 100); do
	swaymsg -t get_tree -r | grep -q '"name": "glass4"' && break
	sleep 0.05
done
swaymsg -q 'workspace number 3'
"$GRIDVIEW_WINDOW" --window-opacity glass=30 2>>"$HSWAY_DIR/window.log" &
wpid=$!
for i in $(seq 1 100); do
	[ -S "$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock" ] && break
	sleep 0.05
done
sleep 1
mid=$(swaymsg -t get_outputs -r | jq -r '.[0].rect | "\(.width / 2 | floor),\(.height / 2 | floor) 1x1"')
low=255
( sleep 0.1; "$GRIDVIEW" go right ) &
go=$!
for i in $(seq 1 60); do
	g=$(grim -g "$mid" -t ppm - | tail -c 2 | od -An -tu1 -N1 | tr -d ' ')
	[ "${g:-0}" -lt "$low" ] && low=$g
done
wait $go
"$GRIDVIEW" quit
for i in $(seq 1 40); do kill -0 $wpid 2>/dev/null || break; sleep 0.05; done
[ "$low" -gt 170 ] || { echo "FAIL: bridge B18 the overlay and the windows in one frame: green $low"; fail=1; }

# bridge B19: a closed grid holds no frame textures; the next open finds
# none left from the one before
: >"$HSWAY_DIR/b19.log"
GRIDVIEW_TRACE=1 "$GRIDVIEW_WINDOW" --animation-ms 100 2>>"$HSWAY_DIR/b19.log" &
wpid=$!
for i in $(seq 1 100); do
	[ -S "$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock" ] && break
	sleep 0.05
done
"$GRIDVIEW" toggle; sleep 1; "$GRIDVIEW" toggle; sleep 1
"$GRIDVIEW" toggle; sleep 1
"$GRIDVIEW" quit
for i in $(seq 1 40); do kill -0 $wpid 2>/dev/null || break; sleep 0.05; done
cat "$HSWAY_DIR/b19.log" >>"$HSWAY_DIR/window.log"
kept=$(grep 'frame textures kept' "$HSWAY_DIR/b19.log" | sed -n 2p)
[ "$kept" = "open: 0 frame textures kept from before" ] \
	|| { echo "FAIL: bridge B19 textures kept while closed: ${kept:-no trace}"; fail=1; }
[ $fail -eq 0 ] || { cat "$HSWAY_DIR/window.log"; cp "$HSWAY_DIR"/*.png "${GV_KEEP:-/nonexistent}" 2>/dev/null; }
exit $fail
