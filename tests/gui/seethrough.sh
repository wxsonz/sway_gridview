# tests/gui/seethrough.sh: gui/bridge's B18 (and B2, B3, B17's ends)
# against a headless sway: while the grid or a slide is up sway shows the
# empty workspace "gridview" and the output's own background shows through
# the overlay; at the end sway is where it should be, with a window that
# opened meanwhile, and "gridview" is gone; quit while up sends sway back.
# gui/bridge/CONTRACT.md, decisions/007
set -u
source "$GV_TESTLIB/hsway.sh"
for tool in grim magick swaybg; do
	command -v $tool >/dev/null || { echo "skipped: needs $tool"; exit 77; }
done
fail=0
start_window()
{
	"$GRIDVIEW_WINDOW" --animation-ms "$1" 2>>"$log" &
	wpid=$!
	for i in $(seq 1 100); do
		[ -S "$sock" ] && break
		sleep 0.05
	done
}
# wait_log TEXT N: until the log has TEXT N times (6 s at most)
wait_log()
{
	for i in $(seq 1 300); do
		[ "$(grep -c "$1" "$log")" -ge "$2" ] && return 0
		sleep 0.02
	done
	return 1
}
focused() { swaymsg -t get_workspaces -r | jq -r '.[] | select(.focused).name'; }
names() { swaymsg -t get_workspaces -r | jq -r '[.[].name] | join(" ")'; }
# the colour at the output's left edge, between the screen's edge and the
# first column of tiles
edge() { magick "$1" -crop 1x1+4+540 -format '%[hex:p{0,0}]' info:; }

hsway_start
log="$HSWAY_DIR/window.log"
hsway_window one 1
hsway_window two 2
swaymsg -q 'workspace number 1'
# swaybg now draws green, while sway's config (all gridview could read)
# still says #1f1f28: only a see-through overlay shows green
swaymsg -q 'output * bg #00ff00 solid_color'
sleep 0.5
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software GRIDVIEW_TRACE=1 \
	QT_FORCE_STDERR_LOGGING=1
sock="$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock"
start_window 1000

# B18: the grid up: sway on "gridview", the wallpaper through the overlay
"$GRIDVIEW" open
wait_log "open: first frame" 1 || { echo "FAIL: B1 never shown"; fail=1; }
sleep 1.3
[ "$(focused)" = gridview ] || { echo "FAIL: B18 grid not on gridview: $(focused)"; fail=1; }
grim "$HSWAY_DIR/grid.png"
case $(edge "$HSWAY_DIR/grid.png") in
	00FF00*) ;;
	*) echo "FAIL: B18 the wallpaper doesn't show: $(edge "$HSWAY_DIR/grid.png")"; fail=1 ;;
esac

# B18: a window that opens while the grid is up comes back with sway
swaymsg -q "exec foot -a late -T late sh -c 'exec sleep 600'"
for i in $(seq 1 100); do
	swaymsg -t get_tree -r | grep -q '"app_id": "late"' && break
	sleep 0.05
done

# B2: Esc's close: back on 1, the late window too, "gridview" gone
"$GRIDVIEW" close
sleep 1.5
[ "$(focused)" = 1 ] || { echo "FAIL: B2 not back on 1: $(focused)"; fail=1; }
late_ws=$(swaymsg -t get_tree -r | jq -r '.. | objects | select(.type? == "workspace")
	| select([.. | objects | select(.app_id? == "late")] | length > 0) | .name')
[ "$late_ws" = 1 ] || { echo "FAIL: B18 the late window is on '$late_ws'"; fail=1; }
case " $(names) " in
	*" gridview "*) echo "FAIL: B18 gridview left behind: $(names)"; fail=1 ;;
esac

# B17, B18: a slide: on "gridview" mid-way, green between the desktops'
# edges at the start, on 2 at the end
"$GRIDVIEW" go right
wait_log "slide: first frame" 1 || { echo "FAIL: B17 never shown"; fail=1; }
sleep 0.3
[ "$(focused)" = gridview ] || { echo "FAIL: B18 slide not on gridview: $(focused)"; fail=1; }
wait_log "slide: done" 1 || { echo "FAIL: B17 never ended"; fail=1; }
sleep 0.3
[ "$(focused)" = 2 ] || { echo "FAIL: B17 slide not on 2: $(focused)"; fail=1; }

# B3: a tile picked in the grid: sway goes there at the zoom's end
"$GRIDVIEW" open
wait_log "open: first frame" 2 || { echo "FAIL: B1 second open"; fail=1; }
sleep 1.3
"$GRIDVIEW" switch 7
sleep 1.5
[ "$(focused)" = 7 ] || { echo "FAIL: B17 switch with the grid open: $(focused)"; fail=1; }

# B18: quit with the grid up sends sway back first
"$GRIDVIEW" open
wait_log "open: first frame" 3 || { echo "FAIL: B1 third open"; fail=1; }
sleep 1.3
"$GRIDVIEW" quit
wait $wpid
[ "$(focused)" = 7 ] || { echo "FAIL: B18 quit left sway on $(focused)"; fail=1; }

[ $fail -eq 0 ] || cat "$log"
exit $fail
