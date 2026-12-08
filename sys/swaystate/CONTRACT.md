# CONTRACT: sys/swaystate/

## Job
Ask sway for its state, or to do something, in our own types.

## Owns
Its reply and token buffers, for the length of one call.

## Publishes
- `swaystate_tree(&tree) -> t_err`: `get_tree`, parsed
- `swaystate_background(output, &bg) -> t_err`: the background sway's config
  gives `output` (`~/` from `$HOME`), its `include`d files counted
- `swaystate_include(config, &out) -> t_err`: the config text with each
  `include <path>` line replaced by the files the path names (glob, `~`), in
  place; `out` is malloc'd, the caller frees it. A relative path is left
  out (sway reads it from the config's folder, which we don't know); a
  file that can't be read adds nothing. `ERR_NO_SPACE` past
  `SWAYSTATE_REPLY_CAP`
- `swaystate_run(command) -> t_err`: one command; `ERR_REFUSED` when sway
  says no
- Caps: a reply of up to `SWAYSTATE_REPLY_CAP` (8 MiB), parsed into up to
  `SWAYSTATE_TOKEN_CAP` tokens; past them, `ERR_NO_SPACE`

## Uses
`sys/swayipc`, `core/swaytext`, `lib/json`.

## Behaviours (tests/cli runs B1-B3 against a headless sway)
- **B1** Without sway, each gives `ERR_NO_SWAY`.
- **B2** `swaystate_run("workspace number 4")` switches the headless sway.
- **B3** `swaystate_run("nonsense")` gives `ERR_REFUSED`.
- **B4** (tests/sys/swaystate) An `include` line becomes its file's text in
  place, so a later `output * bg` in it wins over an earlier one in the
  config (huewire's colour over the config's own), and one before it loses;
  a glob takes every match; a missing file or a relative path adds
  nothing; other lines are kept as they were.
