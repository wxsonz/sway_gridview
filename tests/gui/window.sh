# tests/gui/window.sh: gui/bridge's B1, B2, B4, B11 and B12 against a
# headless sway: the window opens on toggle, its first frame matches the
# desktop under it, every window has a picture from the start, a changing
# window stays live in its tile, it closes on toggle, a closed window's
# picture is gone at the next open, a second one refuses, quit ends it. The look and feel of the zoom stays the
# human's check (PROOF-10). gui/bridge/CONTRACT.md
set -u
source "$GV_TESTLIB/hsway.sh"
command -v grim >/dev/null && command -v magick >/dev/null \
	|| { echo "skipped: needs grim and magick"; exit 77; }
fail=0
# the share of colour samples that differ between two pictures, 0..1;
# 3 decimals, as a whole number of thousandths
differ()
{
	magick "$1" "$2" -compose difference -composite -threshold 0 \
		-format '%[fx:round(mean*1000)]' info:
}
# how many pixels differ between two pictures (a small change, in count)
differ_px()
{
	magick "$1" "$2" -compose difference -composite -threshold 0 \
		-format '%[fx:round(mean*w*h)]' info:
}
hsway_start
hsway_window main 1
hsway_window side 1
hsway_window other 2
# B11: a window that redraws 10 times a second, on hidden workspace 3
hsway_window ticker 3 'while :; do date +%s.%N; sleep 0.1; done'
swaymsg -q 'workspace number 1'
sleep 0.3
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software GRIDVIEW_TRACE=1
"$GRIDVIEW_WINDOW" --animation-ms 2000 2>"$HSWAY_DIR/window.log" &
wpid=$!
for i in $(seq 1 100); do
	[ -S "$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock" ] && break
	sleep 0.05
done
grim "$HSWAY_DIR/before.png"

# B4: a second window refuses
"$GRIDVIEW_WINDOW" 2>/dev/null; [ $? -eq 3 ] || { echo "FAIL: B4 second"; fail=1; }

# B1: open; the first frame is the desktop (only sway's borders differ)
"$GRIDVIEW" toggle || { echo "FAIL: B1 toggle"; fail=1; }
for i in $(seq 1 100); do
	grep -q "first frame" "$HSWAY_DIR/window.log" && break
	sleep 0.02
done
grim "$HSWAY_DIR/first.png"
diff=$(differ "$HSWAY_DIR/before.png" "$HSWAY_DIR/first.png")
[ "${diff:-1000}" -lt 50 ] || { echo "FAIL: B1 first frame differs: $diff/1000"; fail=1; }
# only workspace 1's two windows are copied before the zoom
grep -q "2 frames, err 0, allowed 1" "$HSWAY_DIR/window.log" || { echo "FAIL: B1 read"; fail=1; }
grep -q "^hud: POST /vis?grid=1&s=HEADLESS-1$" "$GRIDVIEW_RECORD" || { echo "FAIL: B2 hud on"; fail=1; }
# B12: the other two have the pictures copied when the window started
grep -q "open: 4 windows pictured at the start" "$HSWAY_DIR/window.log" \
	|| { echo "FAIL: B12 first open: $(grep pictured "$HSWAY_DIR/window.log")"; fail=1; }

# B1: at rest the grid differs from the desktop
sleep 2.2
grim "$HSWAY_DIR/open.png"
diff=$(differ "$HSWAY_DIR/before.png" "$HSWAY_DIR/open.png")
[ "${diff:-0}" -gt 500 ] || { echo "FAIL: B1 grid not drawn: $diff/1000"; fail=1; }

# B11: at rest nothing moves but the ticker's tile, which keeps changing
sleep 0.5
grim "$HSWAY_DIR/open2.png"
px=$(differ_px "$HSWAY_DIR/open.png" "$HSWAY_DIR/open2.png")
[ "${px:-0}" -gt 20 ] || { echo "FAIL: B11 the grid stood still: $px px"; fail=1; }

# B2: toggle closes; after the zoom back the desktop is as it was
"$GRIDVIEW" toggle
sleep 2.3
grim "$HSWAY_DIR/after.png"
grep -q "close: [1-9][0-9]* live frames while open" "$HSWAY_DIR/window.log" \
	|| { echo "FAIL: B11 trace: $(grep close: "$HSWAY_DIR/window.log")"; fail=1; }
diff=$(differ "$HSWAY_DIR/before.png" "$HSWAY_DIR/after.png")
[ "${diff:-1000}" -eq 0 ] || { echo "FAIL: B2 overlay left: $diff/1000"; fail=1; }
grep -q "^hud: POST /vis?grid=0&s=HEADLESS-1$" "$GRIDVIEW_RECORD" || { echo "FAIL: B2 hud off"; fail=1; }

# B12: a window closed between opens has no picture at the next
swaymsg -q '[app_id=other] kill'
sleep 0.3
"$GRIDVIEW" toggle
for i in $(seq 1 100); do
	[ "$(grep -c pictured "$HSWAY_DIR/window.log")" -ge 2 ] && break
	sleep 0.02
done
grep pictured "$HSWAY_DIR/window.log" | tail -1 | grep -q "open: 3 windows" \
	|| { echo "FAIL: B12 gone: $(grep pictured "$HSWAY_DIR/window.log" | tail -1)"; fail=1; }

# B4: quit
"$GRIDVIEW" quit
for i in $(seq 1 40); do kill -0 $wpid 2>/dev/null || break; sleep 0.05; done
kill -0 $wpid 2>/dev/null && { echo "FAIL: B4 quit"; kill $wpid; fail=1; }
[ $fail -eq 0 ] || { cat "$HSWAY_DIR/window.log"; cp "$HSWAY_DIR"/*.png "${GV_KEEP:-/nonexistent}" 2>/dev/null; }
exit $fail
