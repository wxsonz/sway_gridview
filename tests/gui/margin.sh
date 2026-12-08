# tests/gui/margin.sh: gui/bridge's B14. A window that draws a see-through
# border of its own up and to the left (tests/lib/shadowed, as Zen's popup)
# fills its tile's thumbnail, with no black band where the border was: with
# frames in memory under Qt's software renderer, and, where there is a
# render node, with GPU frames under sway's GPU renderer.
# gui/bridge/CONTRACT.md
set -u
command -v grim >/dev/null && command -v magick >/dev/null \
	|| { echo "skipped: needs grim and magick"; exit 77; }
source "$GV_TESTLIB/hsway.sh"
node=$(ls /dev/dri/renderD* 2>/dev/null | head -1)
fail=0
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
	sleep 1.2
	grim "$png"
	"$GRIDVIEW" quit
	for i in $(seq 1 40); do kill -0 $wpid 2>/dev/null || break; sleep 0.05; done
}
# check NAME PNG: workspace 3's tile (row 1, column 3 of the 5 x 5 grid on
# 1920 x 1080) has the red window and no black in it (the empty border
# would be black: 84/1000 of the tile before the cut)
check()
{
	local tile black red
	tile=$(mktemp "$HSWAY_DIR/tile.XXXXXX.png")
	magick "$2" -crop 384x216+768+0 +repage "$tile"
	black=$(magick "$tile" -fx 'max(max(r,g),b) < 0.05 ? 1 : 0' \
		-format '%[fx:round(mean*1000)]' info:)
	red=$(magick "$tile" -fuzz 12% -fill white -opaque '#c03020' \
		-fill black +opaque white -format '%[fx:round(mean*1000)]' info:)
	[ "${red:-0}" -gt 300 ] || { echo "FAIL: B14 $1: the window isn't drawn: $red/1000"; fail=1; }
	[ "${black:-1000}" -lt 5 ] || { echo "FAIL: B14 $1: a black band: $black/1000"; fail=1; }
}
# run RENDERER NAME [ENV...]: a headless sway on RENDERER, the window on
# hidden workspace 3, the grid's picture checked
run()
{
	local renderer=$1 name=$2
	shift 2
	HSWAY_RENDERER=$renderer hsway_start
	swaymsg -q "workspace number 3; exec $SHADOWED shadowed 120 90 0 0"
	for i in $(seq 1 100); do
		swaymsg -t get_tree -r | grep -q '"app_id": "shadowed"' && break
		sleep 0.05
	done
	hsway_window main 1
	sleep 0.3
	QT_QPA_PLATFORM=wayland GRIDVIEW_TRACE=1 QT_FORCE_STDERR_LOGGING=1 \
		grid "$HSWAY_DIR/$name.png" "$@"
	check "$name" "$HSWAY_DIR/$name.png"
	if [ "$name" = gpu ]; then
		grep -q "open: 1 of the frames on the GPU" "$HSWAY_DIR/window.log" \
			|| { echo "FAIL: B14 gpu: the frames weren't on the GPU"; fail=1; }
		grep -q "didn't import" "$HSWAY_DIR/window.log" \
			&& { echo "FAIL: B14 gpu: an import failed"; fail=1; }
	fi
	[ $fail -eq 0 ] || { cat "$HSWAY_DIR/window.log";
		cp "$HSWAY_DIR"/*.png "${GV_KEEP:-/nonexistent}" 2>/dev/null; }
	hsway_stop
}

run pixman memory QT_QUICK_BACKEND=software
if [ -n "$node" ] && [ -r "$node" ]; then
	WLR_RENDER_DRM_DEVICE=$node run gles2 gpu
else
	echo "no render node: the GPU frames not checked"
fi
exit $fail
