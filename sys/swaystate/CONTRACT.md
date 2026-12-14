# CONTRACT: sys/swaystate/

## Job
Ask sway for its state, or to do something, in our own types.

## Owns
Its reply and token buffers, for the length of one call.

## Publishes
- `swaystate_tree(&tree) -> t_err`: `get_tree`, parsed
- `swaystate_run(command) -> t_err`: one command; `ERR_REFUSED` when sway
  says no. Made of `swaystate_connect(&fd)` (can wait on a busy sway),
  `swaystate_send(fd, command)` (on its way, sway runs it as it arrives; a
  short write to a fresh connection, which doesn't wait; closes `fd` on an
  error) and `swaystate_finish(fd)` (its answer, as `swaystate_run`'s;
  closes `fd`), each `-> t_err`, for a caller that sends at a chosen
  moment
- Caps: a reply of up to `SWAYSTATE_REPLY_CAP` (8 MiB), parsed into up to
  `SWAYSTATE_TOKEN_CAP` tokens; past them, `ERR_NO_SPACE`

## Uses
`sys/swayipc`, `core/swaytext`, `lib/json`.

## Behaviours (tests/cli runs B1-B3 against a headless sway)
- **B1** Without sway, each gives `ERR_NO_SWAY`.
- **B2** `swaystate_run("workspace number 4")` switches the headless sway.
- **B3** `swaystate_run("nonsense")` gives `ERR_REFUSED`.
- B4 was the config's `include` lines read in, for the background; gone
  with decisions/007.
