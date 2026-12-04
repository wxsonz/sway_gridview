# CONTRACT: sys/exec/

## Job
Start other programs, or record that we would have (APP-8).

## Owns
The record file named by `GRIDVIEW_RECORD`, appended to only.

## Publishes
- `exec_run(argv, &status) -> t_err`: runs `argv[0]` from `PATH`, waits,
  gives its exit status (128 + signal when killed). `ERR_NOT_FOUND` when it
  can't be started
- `exec_spawn(argv) -> t_err`: starts it in a new session and doesn't wait
  (the daemon, started by `gridview toggle`)
- `exec_record(line) -> bool`: when `GRIDVIEW_RECORD` is set, appends
  `line` and a newline to that file and returns true; else false. Other
  `sys/` folders record their own outside effects through it

## Uses
POSIX `posix_spawnp`, `waitpid`.

## Behaviours (one test each)
- **B1** When `GRIDVIEW_RECORD` is set, then `exec_run` and `exec_spawn`
  start nothing and append `run: a b c` / `spawn: a b c`; status is 0.
- **B2** When it isn't set, then `exec_run(["sh","-c","exit 3"])` gives 3.
- **B3** When the program doesn't exist, then `ERR_NOT_FOUND`.
- **B4** `exec_record` is false and writes nothing when recording is off.

## Rules here
- Every process this project starts goes through here (APP-3): never
  `system()`, `popen()` or a homemade `fork`.
