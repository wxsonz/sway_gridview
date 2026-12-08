# tests/cli/cli.sh: cli's B1-B7 and sys/swaystate's B1-B3, against a
# headless sway (tests/lib/hsway.sh). cli/CONTRACT.md
set -u
source "$GV_TESTLIB/hsway.sh"
fail=0
check() { if eval "$2"; then :; else echo "FAIL: $1"; fail=1; fi; }
# the con_id of the window with app_id $1, as layout --json gives it
con_of() { "$GRIDVIEW" layout --json | grep -o "{\"con_id\": [0-9]*, \"app_id\": \"$1\"" | grep -o '[0-9]*' | head -1; }

# B6 before sway exists
( unset SWAYSOCK; "$GRIDVIEW" layout >/dev/null 2>&1 ); check "B6 no sway: 3" '[ $? -eq 3 ]'
hsway_start
"$GRIDVIEW" switch 0 2>/dev/null; check "B6 workspace 0: 2" '[ $? -eq 2 ]'
"$GRIDVIEW" layout --rows 0 2>/dev/null; check "B6 bad flag: 2" '[ $? -eq 2 ]'

hsway_window main 1
swaymsg -q 'workspace number 2; layout tabbed'
hsway_window one 2
hsway_window two 2
swaymsg -q 'workspace number 1'
sleep 0.3

# B1
json=$("$GRIDVIEW" layout --json)
check "B1 exit 0" '[ -n "$json" ]'
check "B1 output" 'echo "$json" | grep -q "^{\"output\": \"HEADLESS-1\", \"screen\": {\"x\": 0, \"y\": 0, \"w\": 1920, \"h\": 1080}"'
check "B1 25 tiles" '[ $(echo "$json" | grep -o "\"workspace\": " | wc -l) -eq 25 ]'
check "B1 focus 0" 'echo "$json" | grep -q "\"focus\": 0,"'
check "B1 tabbed is one stack" 'echo "$json" | grep -o "{\"workspace\": 2,.*{\"workspace\": 3" | grep -q "\"stacks\": \[{\"x\""'
check "B1 text" '[ "$("$GRIDVIEW" layout | sed -n 2p)" = "tile 2 workspace 2 windows 2 stacks 1" ]'

# B2 (and swaystate B2)
"$GRIDVIEW" switch 4
check "B2 on 4" 'swaymsg -t get_workspaces -r | tr -d " \n" | grep -q "\"name\":\"4\"[^}]*\"focused\":true"'
check "B2 bar pinged" 'grep -q "^run: pkill -USR1 -x sway-status$" "$GRIDVIEW_RECORD"'

# B3
one=$(con_of one)
"$GRIDVIEW" focus "$one"
check "B3 one focused" 'swaymsg -t get_tree -r | tr -d " \n" | grep -q "\"id\":$one,[^{]*\"focused\":true"'

# B4
"$GRIDVIEW" move "$one" 6
check "B4 on 6" '"$GRIDVIEW" layout | sed -n 6p | grep -q "windows 1"'

# B5
swaymsg -q 'workspace number 1'
two=$(con_of two)
"$GRIDVIEW" capture "$two" "$HSWAY_DIR/two.ppm"
check "B5 capture exit 0" '[ $? -eq 0 ]'
check "B5 PPM header" 'head -c 20 "$HSWAY_DIR/two.ppm" | grep -aq "^P6"'
check "B5 not one flat colour" '[ $(tail -c +20 "$HSWAY_DIR/two.ppm" | od -An -tx1 -v | tr -s " " "\n" | sort -u | wc -l) -gt 3 ]'

# swaystate B3
"$GRIDVIEW" move "$one" 99 2>/dev/null; check "B6 move to 99: 2" '[ $? -eq 2 ]'

# B8 (workspace 2 holds two, and one more for the count)
hsway_window three 2
swaymsg -q 'workspace number 1'
"$GRIDVIEW" move-tile 2 8
check "B8 exit 0" '[ $? -eq 0 ]'
check "B8 both on 8" '"$GRIDVIEW" layout | sed -n 8p | grep -q "windows 2"'
check "B8 none left on 2" '"$GRIDVIEW" layout | sed -n 2p | grep -q "windows 0"'
"$GRIDVIEW" move-tile 3 9 2>/dev/null; check "B8 empty: 1" '[ $? -eq 1 ]'

# B9 (sway-grid's verbs)
swaymsg -q 'workspace number 1'
"$GRIDVIEW" go left
check "B9 go left from 1: stays" '[ "$("$GRIDVIEW" where)" = "row 1 col 1" ]'
"$GRIDVIEW" go right
check "B9 go right: 2" '[ "$("$GRIDVIEW" where)" = "row 1 col 2" ]'
hsway_window carry 2
"$GRIDVIEW" move down
check "B9 move down: on 7" '[ "$("$GRIDVIEW" where)" = "row 2 col 2" ] && "$GRIDVIEW" layout | sed -n 7p | grep -q "windows 1"'
"$GRIDVIEW" go sideways 2>/dev/null; check "B9 bad way: 2" '[ $? -eq 2 ]'

# B7
GRIDVIEW_WINDOW=/x/gridview-window "$GRIDVIEW" toggle --rows 3
check "B7 spawn recorded" 'grep -q "^spawn: /x/gridview-window --rows 3$" "$GRIDVIEW_RECORD"'

exit $fail
