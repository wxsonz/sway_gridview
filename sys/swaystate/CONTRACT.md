# CONTRACT: sys/swaystate/

## Job
Ask sway for its state, or to do something, in our own types.

## Owns
Its reply and token buffers, for the length of one call.

## Publishes
- `swaystate_tree(&tree) -> t_err`: `get_tree`, parsed
- `swaystate_background(output, &bg) -> t_err`: the background sway's config
  gives `output` (`~/` from `$HOME`)
- `swaystate_run(command) -> t_err`: one command; `ERR_REFUSED` when sway
  says no
- Caps: a reply of up to `SWAYSTATE_REPLY_CAP` (8 MiB), parsed into up to
  `SWAYSTATE_TOKEN_CAP` tokens; past them, `ERR_NO_SPACE`

## Uses
`sys/swayipc`, `core/swaytext`, `lib/json`.

## Behaviours (tests/cli runs them against a headless sway)
- **B1** Without sway, each gives `ERR_NO_SWAY`.
- **B2** `swaystate_run("workspace number 4")` switches the headless sway.
- **B3** `swaystate_run("nonsense")` gives `ERR_REFUSED`.
