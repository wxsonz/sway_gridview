# tests/sys/capture/capture.sh: sys/capture's B1 and B2 through
# `gridview capture`, against a headless sway. sys/capture/CONTRACT.md
set -u
source "$GV_TESTLIB/hsway.sh"
fail=0
hsway_start
hsway_window hidden 2
hsway_window shown 1
id=$("$GRIDVIEW" layout --json | grep -o '{"con_id": [0-9]*, "app_id": "hidden"' | grep -o '[0-9]*' | head -1)
# B1: the window on hidden workspace 2, at its size
"$GRIDVIEW" capture "$id" "$HSWAY_DIR/h.ppm" || { echo "FAIL: B1 capture"; fail=1; }
size=$(head -2 "$HSWAY_DIR/h.ppm" | tail -1)
w=$(swaymsg -t get_tree -r | tr -d ' \n' | grep -o "\"id\":$id,[^{]*.*" | grep -o '"window_rect":{[^}]*}' | head -1 | grep -o '"width":[0-9]*' | cut -d: -f2)
[ "${size%% *}" = "$w" ] || { echo "FAIL: B1 width $size vs $w"; fail=1; }
# B2: a window that closed gives no frame
swaymsg -q "[con_id=$id] kill"; sleep 0.3
"$GRIDVIEW" capture "$id" "$HSWAY_DIR/gone.ppm" 2>/dev/null && { echo "FAIL: B2 gone"; fail=1; }
exit $fail
