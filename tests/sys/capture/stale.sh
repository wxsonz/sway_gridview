# tests/sys/capture/stale.sh: sys/capture's B10 through tests/lib's
# capfollow, against a headless sway (pixman): a connection left unread
# while titles change nonstop, which sway then drops in the middle of a
# message, gives ERR_IO at once; a new connection works.
# sys/capture/CONTRACT.md
set -u
source "$GV_TESTLIB/hsway.sh"
fail=0
hsway_start
hsway_window target 1
# four windows that set a 2000-character title nonstop: title events pile
# up for every client that follows the toplevels and doesn't read
for n in 1 2 3 4; do
	hsway_window "flood$n" 2 's=$(printf %2000s); i=0; while :; do i=$((i+1)); printf "\033]0;%s%s\007" $i "$s"; done'
done
id=$(hsway_toplevel target)
[ -n "$id" ] || { echo "FAIL: no toplevel id"; exit 1; }

# B10: unread for 3 s, the connection is dropped at the watch's first
# request; watch or pump says io, where libwayland's round trip spun forever
start=$(date +%s%N)
timeout 15 "$CAPFOLLOW" "$id" 3000 stale >"$HSWAY_DIR/stale.txt"
code=$?
ms=$((($(date +%s%N) - start) / 1000000))
got=$(tr '\n' ' ' <"$HSWAY_DIR/stale.txt")
if [ $code -ne 0 ]; then
	echo "FAIL: B10 stale connection hung (exit $code after $ms ms): $got"; fail=1
elif ! grep -q ' io$' "$HSWAY_DIR/stale.txt"; then
	echo "FAIL: B10 sway didn't drop the unread connection: $got"; fail=1
fi
# a new connection follows the window again
"$CAPFOLLOW" "$id" 300 | grep -q '^frame ' \
	|| { echo "FAIL: B10 a new connection gave no frame"; fail=1; }
exit $fail
