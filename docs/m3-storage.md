# M3: local storage

11 Dec 2026. SQLite compiled into the core from the official amalgamation (3.55.0, vendored under `core/third_party/`), schema version 1, WAL mode, one transaction per write.

## Numbers, this machine

Test database: 30 days of minute rows for 6 programs, both directions.

```
518,400 minute rows inserted in 235 ms
topApps over 30 days            82.7 ms
hourly series, 1,440 buckets    32.4 ms
rollup rebuild over 30 days    327.3 ms
file size                        9.5 MB
```

That is about 0.32 MB per day for 6 active programs, so roughly 3 MB a day with 60 programs and a bit over 1 GB a year if every minute is kept forever. No retention limit is set, as decided. The number is here so the choice is visible rather than a surprise: daily-only history is a small fraction of that, and pruning minute detail is a setting that stays off by default.

```
gx_store_tests   8 cases, 179 checks, 0 failures
```

## What the tests prove

- A fresh file migrates to schema 1, and migrating again changes nothing.
- Apps are keyed by image path: the same program upserted twice keeps one row and one id, and a changed display name updates in place.
- Writing the same minute twice adds the bytes instead of overwriting or duplicating, so a late flush cannot lose or double count.
- Hour and day rollups equal the sum of their minute rows, and rebuilding them twice does not double the values.
- Data survives a close and reopen, and `PRAGMA integrity_check` is clean.
- Settings round trip, including overwrite.

## Not proven yet

- Behaviour when the process is killed mid-write. The design says WAL plus one transaction per minute bounds the loss at one minute, but the kill test from the plan (`TerminateProcess` 20 times) needs to run on Windows against the real writer thread.
- Retention and pruning, which are settings and not yet exposed.

## Design notes that matter later

- `samples_minute` is the only source of truth. Hour and day rows are rebuilt from it, so a crash in the middle of a rollup cannot corrupt history.
- Day boundaries take an offset so local days can be used; the writer currently passes 0 (UTC) and the UI work in M5 decides the display rule.
- `WITHOUT ROWID` on the sample tables, and the primary key is the query path: range scans on `ts_minute` are the only shape the dashboard and the widget use.
