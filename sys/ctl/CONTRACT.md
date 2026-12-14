# CONTRACT: sys/ctl/

## Job
Carry one-line commands from `gridview` to the running window.

## Owns
The socket `$XDG_RUNTIME_DIR/gridview-<wayland display>.sock`, and the lock
file beside it (`.sock.lock`, left in place), held only while `ctl_listen`
or `ctl_close` runs so windows starting at once take turns.

## Publishes
- `ctl_listen(&fd) -> t_err`: makes the socket and listens; `ERR_REFUSED`
  when another window already answers there (a stale socket is replaced)
- `ctl_accept(fd, line, cap) -> t_err`: one client's line, its newline
  taken off; the client gets `ok\n`
- `ctl_send(line) -> t_err`: sends `line\n`, waits for `ok`;
  `ERR_NO_DAEMON` when nothing listens
- `ctl_close(fd)`: stops listening and removes the socket
- `ctl_is_listening() -> bool`: does a window listen now (its probe is an
  empty line to that window, as B6's)
- The lines: `toggle`, `open`, `close`, `quit`, `slide <workspace> [<dx> <dy>]`

## Uses
`$XDG_RUNTIME_DIR`, `$WAYLAND_DISPLAY`.

## Behaviours (one test each)
- **B1** A line sent reaches `ctl_accept` as it was sent, and `ctl_send`
  gets `ERR_OK`.
- **B2** With nobody listening, `ctl_send` gives `ERR_NO_DAEMON`.
- **B3** A second `ctl_listen` while the first listens gives `ERR_REFUSED`;
  after `ctl_close`, a new one works.
- **B4** Without `XDG_RUNTIME_DIR`, every call gives `ERR_NOT_FOUND`.
- **B5** A line longer than `cap - 1` is cut to `cap - 1` bytes; the rest
  (up to 4096 bytes) is read and dropped, and the client still gets `ok`.
- **B6** A client that connects and leaves without a word (another
  window's `ctl_listen` probe) gives an empty line; the listener lives on.
- **B7** Several windows calling `ctl_listen` at once: exactly one listens,
  the others get `ERR_REFUSED`.
- **B8** `ctl_is_listening` is true while a window listens, false before
  and after its `ctl_close`.
