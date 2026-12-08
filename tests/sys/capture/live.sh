# tests/sys/capture/live.sh: sys/capture's B6-B9 through tests/lib's
# capfollow, against a headless sway (pixman): windows followed while they
# change, stay still, are resized, aren't asked yet, or with the GPU
# preferred where sway offers no dmabuf. sys/capture/CONTRACT.md
set -u
source "$GV_TESTLIB/hsway.sh"
fail=0
hsway_start
# a window that redraws 10 times a second, on a hidden workspace
hsway_window ticker 2 'while :; do date +%s.%N; sleep 0.1; done'
hsway_window still 1
tick=$(hsway_toplevel ticker)
still=$(hsway_toplevel still)
[ -n "$tick" ] && [ -n "$still" ] || { echo "FAIL: no toplevel ids"; exit 1; }

# B6: the hidden ticker gives frame after frame (about 15 in 1.5 s); the
# still window its first frame and nothing more
n=$("$CAPFOLLOW" "$tick" 1500 | grep -c '^frame')
[ "$n" -ge 5 ] || { echo "FAIL: B6 ticker gave $n frames"; fail=1; }
n=$("$CAPFOLLOW" "$still" 1500 | grep -c '^frame')
[ "$n" -eq 1 ] || { echo "FAIL: B6 still window gave $n frames"; fail=1; }

# B7: resized while followed, its next frame has the new size
( sleep 0.7; swaymsg -q '[app_id=still] floating enable, resize set 500 300' ) &
rpid=$!
"$CAPFOLLOW" "$still" 2000 >"$HSWAY_DIR/resize.txt"
# only the resize: a bare wait would wait for the headless sway too
wait $rpid
first=$(head -1 "$HSWAY_DIR/resize.txt" | cut -d' ' -f2)
last=$(tail -1 "$HSWAY_DIR/resize.txt" | cut -d' ' -f2)
# tiled alone it was the whole output wide; floating, 500 less its borders
[ "${last:-0}" -lt "${first:-0}" ] && [ "$last" -gt 400 ] && [ "$last" -le 500 ] \
	|| { echo "FAIL: B7 frames: $(tr '\n' ' ' <"$HSWAY_DIR/resize.txt")"; fail=1; }

# B8: not asked at watch, nothing comes in 500 ms; asked, its first frame
"$CAPFOLLOW" "$still" 700 later >"$HSWAY_DIR/later.txt"
[ "$(head -1 "$HSWAY_DIR/later.txt")" = asked ] \
	&& grep -q '^frame ' "$HSWAY_DIR/later.txt" \
	|| { echo "FAIL: B8 later: $(tr '\n' ' ' <"$HSWAY_DIR/later.txt")"; fail=1; }

# B9: pixman offers no dmabuf, so the GPU preferred still gives shm frames
"$CAPFOLLOW" "$tick" 600 gpu >"$HSWAY_DIR/pixman-gpu.txt"
[ "$(grep -c ' shm$' "$HSWAY_DIR/pixman-gpu.txt")" -ge 1 ] \
	&& ! grep -q ' gpu$' "$HSWAY_DIR/pixman-gpu.txt" \
	|| { echo "FAIL: B9 pixman: $(tr '\n' ' ' <"$HSWAY_DIR/pixman-gpu.txt")"; fail=1; }
exit $fail
