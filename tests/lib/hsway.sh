# tests/lib/hsway.sh: sourced by tests. hsway_start starts a headless sway
# (pixman renderer unless HSWAY_RENDERER says, one 1920x1080 output) with HOME and every XDG folder in
# a new temp folder, and points SWAYSOCK and WAYLAND_DISPLAY at it, so a
# test never reaches the human's session (APP-8). Removed on exit.
# Skips the test (exit 77) when sway can't start here.

hsway_start()
{
	local i sock
	HSWAY_DIR=$(mktemp -d "${TMPDIR:-/tmp}/gv-test.XXXXXX")
	mkdir -p "$HSWAY_DIR/home" "$HSWAY_DIR/config" "$HSWAY_DIR/data" \
		"$HSWAY_DIR/cache" "$HSWAY_DIR/state" "$HSWAY_DIR/run"
	chmod 700 "$HSWAY_DIR/run"
	export HOME=$HSWAY_DIR/home XDG_CONFIG_HOME=$HSWAY_DIR/config \
		XDG_DATA_HOME=$HSWAY_DIR/data XDG_CACHE_HOME=$HSWAY_DIR/cache \
		XDG_STATE_HOME=$HSWAY_DIR/state XDG_RUNTIME_DIR=$HSWAY_DIR/run
	export GRIDVIEW_RECORD=$HSWAY_DIR/record
	unset WAYLAND_DISPLAY DISPLAY SWAYSOCK I3SOCK
	cat > "$HSWAY_DIR/sway.conf" <<-EOF
		output HEADLESS-1 resolution 1920x1080
		output * bg #1f1f28 solid_color
		default_border pixel 2
		${HSWAY_EXTRA:-}
	EOF
	command -v sway >/dev/null || { echo "skipped: no sway"; exit 77; }
	WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 \
		WLR_RENDERER=${HSWAY_RENDERER:-pixman} \
		sway -c "$HSWAY_DIR/sway.conf" >"$HSWAY_DIR/sway.log" 2>&1 &
	HSWAY_PID=$!
	trap hsway_stop EXIT
	for i in $(seq 1 100); do
		sock=$(ls "$XDG_RUNTIME_DIR"/sway-ipc.* 2>/dev/null | head -1)
		[ -n "$sock" ] && [ -S "$sock" ] && break
		sleep 0.05
	done
	[ -n "$sock" ] || { echo "skipped: headless sway did not start";
		cat "$HSWAY_DIR/sway.log"; exit 77; }
	export SWAYSOCK=$sock
	export WAYLAND_DISPLAY=$(cd "$XDG_RUNTIME_DIR" && ls | grep -E '^wayland-[0-9]+$' | head -1)
}

hsway_stop()
{
	[ -n "${HSWAY_PID:-}" ] && kill "$HSWAY_PID" 2>/dev/null && wait "$HSWAY_PID" 2>/dev/null
	[ -n "${HSWAY_DIR:-}" ] && rm -rf "$HSWAY_DIR"
	HSWAY_PID= HSWAY_DIR=
}

# hsway_window <app_id> <workspace> [command]: opens a foot window there,
# titled, showing its app_id or running command (no single quotes in it),
# and waits until sway shows it; the workspace stays focused
hsway_window()
{
	local i ws="workspace $2"
	case $2 in *[!0-9]*) ;; *) ws="workspace number $2" ;; esac
	swaymsg -q "$ws; exec foot -a $1 -T $1 -o font=monospace:size=10 sh -c '${3:-echo $1 window; exec sleep 600}'"
	for i in $(seq 1 100); do
		swaymsg -t get_tree -r | grep -q "\"app_id\": \"$1\"" && return 0
		sleep 0.05
	done
	echo "hsway: window $1 never appeared"; return 1
}

# hsway_toplevel <app_id>: the window's foreign_toplevel_identifier, which
# sys/capture follows; sway writes it after app_id in the same object
hsway_toplevel()
{
	swaymsg -t get_tree -r | tr -d ' \n' \
		| grep -o "\"app_id\":\"$1\",[^}]*\"foreign_toplevel_identifier\":\"[^\"]*\"" \
		| grep -o 'foreign_toplevel_identifier":"[^"]*' | cut -d'"' -f3 | head -1
}
