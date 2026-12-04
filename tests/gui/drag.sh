# tests/gui/drag.sh: dragging in the window, with a pointer (tests/lib/
# vpointer) against a headless sway: gui/qml B6 and B7, gui/bridge B5 and
# B6. Where things land is checked in sway's tree, through `gridview layout`.
# gui/qml/CONTRACT.md, gui/bridge/CONTRACT.md
set -u
source "$GV_TESTLIB/hsway.sh"
fail=0
check() { eval "$2" || { echo "FAIL: $1"; fail=1; }; }

# tile_point N FX FY: the point at fractions FX, FY of tile N, on screen
tile_point()
{
	local r
	r=$(grep -o "\"workspace\": $1, \"rect\": {[^}]*}" "$HSWAY_DIR/layout.json" \
		| grep -o '[0-9.]*' | tail -4 | tr '\n' ' ')
	set -- $r "$2" "$3"
	awk -v x="$1" -v y="$2" -v w="$3" -v h="$4" -v fx="$5" -v fy="$6" \
		'BEGIN { printf "%d %d\n", x + w * fx, y + h * fy }'
}
windows_on() { "$GRIDVIEW" layout | sed -n "${1}p" | grep -o 'windows [0-9]*'; }

hsway_start
hsway_window main 1
hsway_window side 1
hsway_window three 3
swaymsg -q 'workspace number 1'
export QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software GRIDVIEW_TRACE=1
"$GRIDVIEW_WINDOW" --animation-ms 100 2>"$HSWAY_DIR/window.log" &
for i in $(seq 1 100); do
	[ -S "$XDG_RUNTIME_DIR/gridview-$WAYLAND_DISPLAY.sock" ] && break
	sleep 0.05
done
"$GRIDVIEW" layout --json > "$HSWAY_DIR/layout.json"
"$GRIDVIEW" open
sleep 0.5

# qml B6, bridge B5: side (the right half of tile 1) onto tile 5
read sx sy < <(tile_point 1 0.75 0.45)
read tx ty < <(tile_point 5 0.5 0.5)
"$VPOINTER" move $sx $sy wait 100 press wait 50 glide $tx $ty 20 wait 200 \
	release wait 50
sleep 0.5
check "B6 side on 5" '[ "$(windows_on 5)" = "windows 1" ]'
check "B6 main left on 1" '[ "$(windows_on 1)" = "windows 1" ]'
check "B5 the bar pinged" 'grep -q "^run: pkill -USR1 -x sway-status$" "$GRIDVIEW_RECORD"'
check "B5 the grid stays open" '! grep -q "grid=0" "$GRIDVIEW_RECORD"'

# qml B7: tile 3 by its empty top-left corner onto tile 9
read ex ey < <(tile_point 3 0.04 0.06)
read nx ny < <(tile_point 9 0.5 0.5)
"$VPOINTER" move $ex $ey wait 100 press wait 50 glide $nx $ny 20 wait 200 \
	release wait 50
sleep 0.5
check "B7 three on 9" '[ "$(windows_on 9)" = "windows 1" ]'
check "B7 none left on 3" '[ "$(windows_on 3)" = "windows 0" ]'

# qml B6: let go over nowhere (the gap under the grid), it stays
read gx gy < <(tile_point 5 0.5 1.02)
read sx sy < <(tile_point 5 0.5 0.45)
"$VPOINTER" move $sx $sy wait 100 press wait 50 glide $gx $gy 10 wait 100 \
	release wait 50
sleep 0.4
check "B6 let go between tiles: still on 5" '[ "$(windows_on 5)" = "windows 1" ]'

# bridge B6: a press that wobbles past the drag threshold and comes back
# near its start is a click: main gets the focus and the grid closes
read mx my < <(tile_point 1 0.5 0.45)
"$VPOINTER" move $mx $my wait 100 press wait 50 glide $((mx + 14)) $my 5 \
	glide $((mx + 4)) $my 3 wait 50 release wait 50
sleep 0.5
check "B6 wobble is a click: grid closed" 'grep -q "grid=0" "$GRIDVIEW_RECORD"'
main=$(grep -o '{"con_id": [0-9]*, "app_id": "main"' "$HSWAY_DIR/layout.json" \
	| grep -o '[0-9]*')
check "B6 main focused" 'swaymsg -t get_tree -r | tr -d " \n" | grep -q "\"id\":$main,[^{]*\"focused\":true"'

"$GRIDVIEW" quit
[ $fail -eq 0 ] || { cat "$HSWAY_DIR/window.log"; cat "$GRIDVIEW_RECORD"; }
exit $fail
