# tests/gui/slide.sh: gui/bridge's B17 and cli's B10 against a headless
# sway: `go` with the window running slides (the overlay shows, the
# picture moves, sway switches behind it, the overlay hides), presses add
# up, a `go` mid-slide turns it, and with --animation-ms 0 `go` just
# switches.
# gui/bridge/CONTRACT.md, decisions/006
set -u
source "$GV_TESTLIB/hsway.sh"
for tool in grim magick; do
	command -v $tool >/dev/null || { echo "skipped: needs $tool"; exit 77; }
done
fail=0
differ()
{
	magick "$1" "$2" -compose difference -composite -threshold 0 \
		-format '%[fx:round(mean*1000)]' info:
}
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
where_is() { [ "$("$GRIDVIEW" where)" = "$1" ]; }

hsway_start
log="$HSWAY_DIR/window.log"
hsway_window one 1
hsway_window two 2
hsway_window three 3
swaymsg -q 'workspace number 1'
sleep 0.3
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software GRIDVIEW_TRACE=1 \
	QT_FORCE_STDERR_LOGGING=1
sock="$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock"

# B17: a 2.25 s slide (0.75 x 3000) from 1 to 2: sway on the hidden
# workspace behind the overlay once it shows (B18), the picture moving
# part-way, switched and hidden at the end
start_window 3000
sleep 0.5
grim "$HSWAY_DIR/before.png"
"$GRIDVIEW" go right || { echo "FAIL: B10 go right"; fail=1; }
wait_log "slide: first frame" 1 || { echo "FAIL: B17 never shown"; fail=1; }
sleep 0.2
[ "$(swaymsg -t get_workspaces -r | jq -r '.[] | select(.focused).name')" = gridview ] \
	|| { echo "FAIL: B18 sway not on gridview mid-slide"; fail=1; }
sleep 0.2
grim "$HSWAY_DIR/mid.png"
wait_log "slide: done" 1 || { echo "FAIL: B17 never ended"; fail=1; }
sleep 0.3
where_is "row 1 col 2" || { echo "FAIL: B17 sway didn't switch"; fail=1; }
grim "$HSWAY_DIR/after.png"
d1=$(differ "$HSWAY_DIR/before.png" "$HSWAY_DIR/mid.png")
d2=$(differ "$HSWAY_DIR/mid.png" "$HSWAY_DIR/after.png")
[ "${d1:-0}" -gt 5 ] && [ "${d2:-0}" -gt 5 ] \
	|| { echo "FAIL: B17 mid-slide is neither end: $d1 $d2 /1000"; fail=1; }

# B17: two presses at once (the second while the first is still read)
# add up: 2 to 4, one slide
"$GRIDVIEW" go right; "$GRIDVIEW" go right
wait_log "slide: done" 2 || { echo "FAIL: B17 two presses never ended"; fail=1; }
sleep 0.2
where_is "row 1 col 4" || { echo "FAIL: B17 two presses not on 4"; fail=1; }

# B17: a turn mid-slide (4 down to 9, then left from 9 to 8) ends on 8,
# one slide
"$GRIDVIEW" go down
wait_log "slide: first frame" 3 || { echo "FAIL: B17 turn never shown"; fail=1; }
sleep 0.4
"$GRIDVIEW" go left
wait_log "slide: done" 3 || { echo "FAIL: B17 turn never ended"; fail=1; }
sleep 0.2
where_is "row 2 col 3" || { echo "FAIL: B17 turned slide not on 8"; fail=1; }
grep -q "slide: turned to 8" "$log" || { echo "FAIL: B17 no turn"; fail=1; }
[ "$(grep -c "slide: done" "$log")" -eq 3 ] \
	|| { echo "FAIL: B17 a slide ended more than once"; fail=1; }
"$GRIDVIEW" quit
wait $wpid

# B17: --animation-ms 0: go switches with no slide
start_window 0
"$GRIDVIEW" go left
sleep 0.5
where_is "row 2 col 2" || { echo "FAIL: B17 plain go"; fail=1; }
[ "$(grep -c "slide: first frame" "$log")" -eq 3 ] \
	|| { echo "FAIL: B17 slid with --animation-ms 0"; fail=1; }
"$GRIDVIEW" quit
wait $wpid

[ $fail -eq 0 ] || cat "$log"
exit $fail
