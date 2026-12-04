#!/bin/bash
# tests/data/make-tree.sh: remakes tests/data/tree.json, a real get_tree
# reply from a headless sway with two outputs, a bar, a tabbed workspace, a
# floating window, a scratchpad window and a named workspace. Run by hand
# when sway's tree format changes; core/swaytext's tests read the result.
set -e
here=$(cd "$(dirname "$0")" && pwd)
HSWAY_EXTRA='output HEADLESS-2 resolution 1280x720 position 1920 0
bar {
	status_command while date; do sleep 60; done
}'
export WLR_HEADLESS_OUTPUTS=2
source "$here/../lib/hsway.sh"
hsway_start
hsway_window main 1
swaymsg -q 'workspace number 2; layout tabbed'
hsway_window one 2
hsway_window two 2
hsway_window flo 3
swaymsg -q '[app_id=flo] floating enable, resize set 600 400, move position 100 100'
hsway_window web web
hsway_window side 7
swaymsg -q 'move workspace to output HEADLESS-2'
hsway_window scratch 4
swaymsg -q '[app_id=scratch] move scratchpad'
swaymsg -q 'workspace number 1; focus output HEADLESS-1'
sleep 0.5
swaymsg -t get_tree -r > "$here/tree.json"
swaymsg -t get_config -r > "$here/config.json"
echo "wrote $here/tree.json"
