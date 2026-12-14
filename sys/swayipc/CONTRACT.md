# CONTRACT: sys/swayipc/

## Job
Send one request to sway over its IPC socket and read the reply.

## Owns
Only the `t_reply` the caller passes in.

## Publishes
- `swayipc_request(type, payload, &reply) -> t_err`: one i3-ipc message to
  `$SWAYSOCK`, the reply's JSON text NUL-ended in `reply.text` (`reply.cap`
  bytes, the NUL included), its length in `reply.len`
- `swayipc_connect(&fd)`, `swayipc_send(fd, type, payload)` and
  `swayipc_receive(fd, &reply)`, each `-> t_err`: the same in three steps,
  so the caller can connect on one thread and send at a chosen moment on
  another; `receive` closes `fd`, and so does a failed `send` (nothing to
  receive then)
- `SWAYIPC_RUN_COMMAND` (0), `SWAYIPC_GET_TREE` (4)

## Uses
`$SWAYSOCK`, a Unix socket.

## Behaviours (tests/cli runs them against a headless sway)
- **B1** When `SWAYSOCK` isn't set or nothing answers there, then
  `ERR_NO_SWAY`.
- **B2** When the reply is longer than `cap - 1`, then `ERR_NO_SPACE`; the
  rest of the reply is read and dropped.
- **B3** When sway doesn't answer within 2 s, then `ERR_IO`.

## Rules here
- One connection per request: sway's socket is local and the grid asks a
  few times per open, so there is nothing to keep.
