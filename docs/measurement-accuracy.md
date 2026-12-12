# Measurement accuracy and attribution

What the numbers on screen are built from, and where they can be wrong.

## The path a byte takes

1. ETW (`Microsoft-Windows-Kernel-Network`) delivers per-transfer events.
2. `etw_decode` turns each into (timestamp, pid, direction, bytes).
3. The pid is mapped to an app row through `process_map` and the pid registry,
   so a program is named once and its bytes are attributed to that name.
4. `Aggregator` folds events into minute rows: one row per app, direction and
   minute. Events for a minute that has already been drained are counted as
   *late* rather than misfiled.
5. Every five seconds the closed minutes are drained and written to SQLite
   (`samples_minute`, upsert-accumulate), then the hour and day rollups are
   rebuilt for the last two hours.
6. The live figures come from `RateWindow`: speed is a 3-second average, the
   program figure a 10-second average.

## Counters the window can show

| Counter | Means | Shown as |
| --- | --- | --- |
| `lost_events` | ETW dropped events (session overflow) | degraded line |
| `decode_failures` | an event arrived that could not be parsed | degraded line |
| `late_events`, `late_bytes` | events for an already-written minute | degraded line |
| `persist_failures` | flushes whose write failed | not-saved line |
| `unsaved_bytes` | bytes in memory waiting for a retry | not-saved line |
| `discarded_bytes` | bytes given up on after two hours of failures | degraded line |

## The rule a failed write follows

Rows are taken out of live state before the write. If the write fails (disk
full, file locked, database not open), they go back into the aggregator, the
next flush retries them, and `persist_failures` goes up. A minute is only given
up on after two hours of failures, and its bytes are then counted in
`discarded_bytes` rather than forgotten.

Before this rule, a failed write ended those rows: the live figures kept
counting while the saved total fell behind, and nothing said so.

Exactly once, not twice. `writeMinuteRows` wraps the whole batch in
`BEGIN IMMEDIATE` ... `COMMIT` and rolls back on any error, so a failed attempt
leaves nothing behind and the retry writes the same rows once. Two tests prove
it against a real SQLite file in the temp directory, with a real failure: a
second connection holds the write lock, so the first write returns false the way
a locked disk does.

- `db_write_fails_while_another_connection_holds_the_write_lock`
- `db_pending_rows_from_a_failed_flush_are_stored_exactly_once` (drain, fail,
  put back, retry, then the total is 700 down plus 300 up once, not twice)

Both run in `gx_store_tests`, which CI runs on Windows as well as Linux, against
a disposable database in the temp directory. The app's own history is never
touched by them.

## Known gaps, not yet measured on a real machine

- Loopback and local-only traffic: whether ETW counts it here, and whether
  Windows' own data-usage screen does, is unverified on a device.
- PID reuse for very short-lived processes: the registry guards against it, but
  a fast pid recycle has not been exercised.
- A late event for a minute already written is counted and reported, not folded
  back into that minute.
- The M1 gate compares per-process bytes against the adapter delta on Windows;
  that is the only end-to-end check of attribution so far.
