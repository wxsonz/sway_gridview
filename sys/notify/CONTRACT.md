# CONTRACT: sys/notify/

## Job
Tell the programs that follow the grid what it just did.

## Owns
Nothing; it only sends.

## Publishes
- `notify_bar()`: after a switch or a move, `pkill -USR1 -x sway-status`,
  so the bar's "row R col C" updates at once (as `sway-grid` does)
- `notify_hud(is_visible, output)`: `POST /vis?grid=1|0&s=<output>` to
  audio-hud on 127.0.0.1:7787, so it keeps drawing while the grid shows it
  (kde_simplegrid's `tellAudioHud`). Fire and forget: nothing waits for an
  answer

## Uses
`sys/exec` (`exec_run`, `exec_record`).

## Behaviours (one test each)
- **B1** When recording, `notify_bar` records `run: pkill -USR1 -x
  sway-status`.
- **B2** When recording, `notify_hud(true, "eDP-2")` records
  `hud: POST /vis?grid=1&s=eDP-2` and opens no socket.
- **B3** When sway-status or audio-hud isn't running, nothing fails and
  nothing waits longer than 100 ms. (Not a test: unrecorded, it would
  signal the human's real bar and HUD; PROOF-9.)

## Rules here
- Both are optional extras: a missing program is never an error.
