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
- A late event for a minute already written is counted and reported, and its
  bytes are filed into the oldest minute still open rather than dropped; they
  are not folded back into the minute they belong to.
- The M1 gate compares per-process bytes against the adapter delta on Windows;
  that is the only end-to-end check of attribution so far.

## Time: the rule that five defects came from

A single offset applied to a range, or a current offset applied to a past
instant, is wrong whenever the offset has moved. Egypt moves twice a year, so
this is not a hypothetical here.

The five, all fixed and each with a test that fails without the fix:

1. The week window and "yesterday" were computed by subtracting 86,400 seconds
   from a local midnight, which is 23:00 or 01:00 rather than midnight on the
   two days a year a day is not 24 hours long. Measured in Cairo on 2026-04-25:
   an hour early. Days are counted on the calendar now.
2. A budget's period start was converted to UTC with today's offset instead of
   the offset in force at that period's own midnight, so on a change day a daily
   budget counted an hour of the day before.
3. The seven-day chart bucketed days by dividing by 86,400 in SQL, and the app
   then worked out the seven column starts by adding 86,400 six times. Both are
   wrong on a 25-hour day: the chart printed Thursday twice. Days are local
   calendar days now, each boundary resolved with that day's offset, in the core
   and in the app.
4. A clock that goes backwards (a daylight-saving change or a hand-set clock)
   made every event look late, and late bytes used to be dropped: an hour of
   traffic could vanish. They are filed into the oldest minute still open.
5. Sleep and resume were checked and are correct: the open minute is flushed
   once, nothing is invented for the gap, and the first event after waking lands
   in its own minute.

One thing that looks like a defect and is not: the 24-hour axis can show five
hours between its last two labels. The window is 24 hours of *data*, and the
labels are the wall clock at each six-hour point, so a change inside the window
makes one step five hours of clock time.

The core tests run twice in CI, once in UTC and once with TZ=Africa/Cairo,
because in UTC none of this can fail.
