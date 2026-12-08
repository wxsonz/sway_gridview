# tests/sys/capture/gpu.sh: sys/capture's B5 and B9 under sway's GPU
# renderer: a window in shm (offered only as XBGR8888) has red and blue the
# right way round; with the GPU preferred it comes as dmabufs whose pixels
# are its shm frame's, again and again as it changes. Skips (77) where there
# is no render node, as in CI. sys/capture/CONTRACT.md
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

# B9: the red terminal on the GPU: read back, the same colours as in shm
# (each of 64 samples within 8 a channel; a sample on the cursor may differ)
redid=$(hsway_toplevel red)
"$CAPGPU" "$redid" "$node" 300 >"$HSWAY_DIR/gpu.txt"
check "B9 GPU frames (exit $?)" 'grep -q "^gpu " "$HSWAY_DIR/gpu.txt"'
far=$(awk '/^shm /{for(i=4;i<=NF;i++)s[i]=$i} /^gpu /&&!done{done=1;
	for(i=4;i<=NF;i++){split(s[i],a,",");split($i,b,",");
	for(c=1;c<=3;c++){d=a[c]-b[c];if(d<0)d=-d;if(d>8){n++;break}}}}
	END{print n+0}' "$HSWAY_DIR/gpu.txt")
size_shm=$(awk '/^shm /{print $2"x"$3}' "$HSWAY_DIR/gpu.txt")
size_gpu=$(awk '/^gpu /{print $2"x"$3; exit}' "$HSWAY_DIR/gpu.txt")
check "B9 size: shm $size_shm, gpu $size_gpu" '[ "$size_shm" = "$size_gpu" ]'
check "B9 colours: $far of 64 samples differ" '[ "${far:-64}" -le 2 ]'
# B9: a window that keeps changing gives GPU frame after frame
hsway_window ticker 2 'while :; do date +%s.%N; sleep 0.1; done'
"$CAPGPU" "$(hsway_toplevel ticker)" "$node" 1500 >"$HSWAY_DIR/ticker.txt"
n=$(grep -c '^gpu ' "$HSWAY_DIR/ticker.txt")
check "B9 ticker gave $n GPU frames" '[ "$n" -ge 5 ]'
exit $fail
