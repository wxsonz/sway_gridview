# tests/gui/stale.sh: gui/bridge's B16 against a headless sway: while the
# grid is closed, titles change nonstop until sway drops the capture
# connection the window keeps; the next open makes it again and gets its
# frame, and the window still quits. gui/bridge/CONTRACT.md
set -u
source "$GV_TESTLIB/hsway.sh"
fail=0
hsway_start
hsway_window main 1
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software GRIDVIEW_TRACE=1
"$GRIDVIEW_WINDOW" --animation-ms 200 2>"$HSWAY_DIR/window.log" &
wpid=$!
for i in $(seq 1 100); do
	[ -S "$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock" ] && break
	sleep 0.05
done
sleep 0.5
# four windows that set a 2000-character title nonstop, on workspace 2;
# the grid stays closed, so nobody reads their title events for 3 s
for n in 1 2 3 4; do
	hsway_window "flood$n" 2 's=$(printf %2000s); i=0; while :; do i=$((i+1)); printf "\033]0;%s%s\007" $i "$s"; done'
done
swaymsg -q 'workspace number 1'
sleep 3

# B16: the open reads sway and main's frame on a new connection
"$GRIDVIEW" toggle || { echo "FAIL: B16 toggle"; fail=1; }
for i in $(seq 1 150); do
	grep -q "sway read in" "$HSWAY_DIR/window.log" && break
	sleep 0.02
done
grep -q "1 frames, err 0, allowed 1" "$HSWAY_DIR/window.log" \
	|| { echo "FAIL: B16 open: $(grep 'sway read in' "$HSWAY_DIR/window.log")"; fail=1; }

# and quit still ends it: no job is left spinning on the worker
"$GRIDVIEW" quit
for i in $(seq 1 60); do kill -0 $wpid 2>/dev/null || break; sleep 0.05; done
kill -0 $wpid 2>/dev/null && { echo "FAIL: B16 quit"; kill -9 $wpid; fail=1; }
[ $fail -eq 0 ] || cat "$HSWAY_DIR/window.log"
exit $fail
