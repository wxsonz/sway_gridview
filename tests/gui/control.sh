# tests/gui/control.sh: gui/bridge's B9 and B10 against a headless sway: a
# client that connects to the control socket and says nothing doesn't stop
# the zoom from moving, and quit in the middle of an open ends cleanly.
# gui/bridge/CONTRACT.md
set -u
source "$GV_TESTLIB/hsway.sh"
for tool in grim magick socat; do
	command -v $tool >/dev/null || { echo "skipped: needs $tool"; exit 77; }
done
fail=0
# the share of colour samples that differ between two pictures, in
# thousandths
differ()
{
	magick "$1" "$2" -compose difference -composite -threshold 0 \
		-format '%[fx:round(mean*1000)]' info:
}
# start_window MS: a window with that zoom time, waited for until it listens
start_window()
{
	"$GRIDVIEW_WINDOW" --animation-ms "$1" 2>>"$HSWAY_DIR/window.log" &
	wpid=$!
	for i in $(seq 1 100); do
		[ -S "$sock" ] && break
		sleep 0.05
	done
}
# stopped: the window ended within 4 s; its exit status in $code
stopped()
{
	for i in $(seq 1 80); do kill -0 $wpid 2>/dev/null || break; sleep 0.05; done
	kill -0 $wpid 2>/dev/null && { kill $wpid; return 1; }
	wait $wpid
	code=$?
	return 0
}

hsway_start
hsway_window main 1
hsway_window other 2
swaymsg -q 'workspace number 1'
sleep 0.3
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software GRIDVIEW_TRACE=1 \
	QT_FORCE_STDERR_LOGGING=1
sock="$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock"

# B9: during a 3 s zoom a client connects and stays silent for 2 s (the
# window gives up on its line after 1 s, then drains for 1 s more); two
# pictures 0.4 s apart still differ, so the GUI thread kept drawing
start_window 3000
"$GRIDVIEW" toggle || { echo "FAIL: B9 toggle"; fail=1; }
for i in $(seq 1 100); do
	grep -q "first frame" "$HSWAY_DIR/window.log" && break
	sleep 0.02
done
sleep 0.2
sleep 2 | socat - UNIX-CONNECT:"$sock" >/dev/null &
spid=$!
sleep 0.3
grim "$HSWAY_DIR/a.png"
sleep 0.4
grim "$HSWAY_DIR/b.png"
diff=$(differ "$HSWAY_DIR/a.png" "$HSWAY_DIR/b.png")
[ "${diff:-0}" -gt 5 ] || { echo "FAIL: B9 the zoom stood still: $diff/1000"; fail=1; }
wait $spid
# the silent client cost the window nothing: it still takes commands
"$GRIDVIEW" quit || { echo "FAIL: B9 quit after the silent client"; fail=1; }
# cli B11: nothing listens once quit has returned
[ -S "$sock" ] && { echo "FAIL: cli B11 the socket outlived quit"; fail=1; }
stopped || { echo "FAIL: B9 quit"; fail=1; }

# B10: quit right behind toggle, while the open is still reading sway and
# capturing: the window waits for that read, then ends with 0
start_window 300
"$GRIDVIEW" toggle && "$GRIDVIEW" quit
if stopped; then
	[ $code -eq 0 ] || { echo "FAIL: B10 exit $code"; fail=1; }
else
	echo "FAIL: B10 quit hung"; fail=1
fi
grep -E "QThread|QObject|QSocketNotifier" "$HSWAY_DIR/window.log" \
	&& { echo "FAIL: B10 Qt warned at exit"; fail=1; }

[ $fail -eq 0 ] || cat "$HSWAY_DIR/window.log"
exit $fail
