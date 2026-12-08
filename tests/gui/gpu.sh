# tests/gui/gpu.sh: gui/bridge's B13 under sway's GPU renderer, with Qt
# drawing in OpenGL: the frames come on the GPU, and the grid at rest looks
# as it does with them in memory (GRIDVIEW_NO_GPU_FRAMES). Skips (77) where
# there is no render node, as in CI. gui/bridge/CONTRACT.md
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
	env "$@" "$GRIDVIEW_WINDOW" --animation-ms 100 2>>"$HSWAY_DIR/window.log" &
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
[ $fail -eq 0 ] || { cat "$HSWAY_DIR/window.log"; cp "$HSWAY_DIR"/*.png "${GV_KEEP:-/nonexistent}" 2>/dev/null; }
exit $fail
