# tests/sys/capture/gpu.sh: sys/capture's B5: under sway's GPU renderer,
# which offers windows only as XBGR8888, a window still gives a frame, with
# red and blue the right way round. Skips (77) where there is no render
# node, as in CI. sys/capture/CONTRACT.md
set -u
node=$(ls /dev/dri/renderD* 2>/dev/null | head -1)
[ -n "$node" ] && [ -r "$node" ] || { echo "skipped: no render node"; exit 77; }
source "$GV_TESTLIB/hsway.sh"
export HSWAY_RENDERER=gles2 WLR_RENDER_DRM_DEVICE=$node
fail=0
check() { eval "$2" || { echo "FAIL: $1"; fail=1; }; }
hsway_start
# a red terminal
swaymsg -q "exec foot -a red -o colors-dark.background=c03020 sh -c 'exec sleep 600'"
for i in $(seq 1 100); do
	swaymsg -t get_tree -r | grep -q '"app_id": "red"' && break
	sleep 0.05
done
sleep 0.3
id=$("$GRIDVIEW" layout --json | grep -o '{"con_id": [0-9]*, "app_id": "red"' \
	| grep -o '[0-9]*')
"$GRIDVIEW" capture "$id" "$HSWAY_DIR/red.ppm"
check "B5 a frame" '[ $? -eq 0 ]'
# the PPM's pixel at (200, 200), as R G B: past its 3-line header
w=$(sed -n 2p "$HSWAY_DIR/red.ppm" | cut -d' ' -f1)
skip=$(head -3 "$HSWAY_DIR/red.ppm" | wc -c)
px=$(tail -c +$((skip + 1 + (200 * w + 200) * 3)) "$HSWAY_DIR/red.ppm" \
	| head -c 3 | od -An -tu1)
read -r red green blue <<< "$px"
check "B5 red first: got R=${red:-?} G=${green:-?} B=${blue:-?}" \
	'[ "${red:-0}" -gt 150 ] && [ "${blue:-255}" -lt 80 ]'
exit $fail
