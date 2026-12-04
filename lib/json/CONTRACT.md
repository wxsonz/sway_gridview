# CONTRACT: lib/json/

## Job
Turn JSON text into a flat array of tokens the caller can walk.

## Owns
Nothing outside the caller's `t_json` (text, token array, count).

## Publishes
- `json_parse(json) -> t_json_err`: tokenizes `json->text` (`len` bytes) into
  `json->tokens` (`cap` of them); `json->count` is how many were used
- `json_get(json, object, key) -> index | -1`: the value of `key` in an object
- `json_at(json, array, n) -> index | -1`: the n-th element of an array
- `json_string(json, at, out, cap) -> t_json_err`: a string, unescaped, NUL-ended
- `json_number(json, at, &out) -> t_json_err`: a number, read without the locale
- `t_json_token`: `kind`, `start`/`end` (byte offsets; a string's are inside
  its quotes), `size` (members or elements), `next` (the index after this
  value and everything inside it, so siblings are `i = tokens[i].next`)

## Uses
Only the C library.

## Behaviours (one test each)
- **B1** When the text is one JSON value with space around it, then
  `JSON_OK`, and every value has one token in document order.
- **B2** When the text is not JSON (trailing comma, bare word, a control byte
  in a string, a bad escape, `01`, text after the value), then `JSON_BAD`.
- **B3** When there are more values than `cap`, or nesting deeper than
  `JSON_DEPTH_CAP`, then `JSON_FULL`; nothing is written past the array.
- **B4** When a string has escapes (`\n`, `\"`, `é`, a surrogate pair),
  then `json_string` gives their UTF-8 bytes.
- **B5** When `out` is too small, then `json_string` gives `JSON_FULL` and
  a NUL-ended prefix.
- **B6** When the locale uses a decimal comma, then `json_number` still
  reads `1.5` as 1.5.

## Rules here
- No project code: no `core/` or `sys/` includes. No `malloc`.
