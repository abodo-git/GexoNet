# GexoNet: detailed plan

A Windows program that measures, manages and records internet usage: which programs and services use the connection and how much, with a small resizable rectangle on screen that shows recent usage, current speed and the top program right now.

This document is the plan. No application code exists yet. It records the decisions taken, the parts to build, the order to build them in, and the tests for each part.

---

## 1. Status and open items

**Decided with the user (11 Dec 2026):**

| Topic | Decision |
| --- | --- |
| UI stack | Flutter, so the app can run on a phone or another OS later |
| Target OS | Windows 10 now, Windows 11 also |
| Elevation | Running as administrator at startup is acceptable |
| Management | Per-program firewall control plus daily and monthly limit alerts, plus extended options |
| Storage | Local only, no retention limit |
| Widget contents | Recent-minutes usage like the reference image but better formatted, current download and upload speed, top program right now |
| Languages | Arabic and English |
| Throttling | Not part of v1. See section 11. |

**Open items, recorded here rather than resolved:**

1. **Widget look.** The reference image arrived on 11 Dec and is described in section 9, together with the formatting rules agreed with him. He may still adjust the look, so section 9 keeps every layout value in one small settings object, and the final look is confirmed with him before M6 closes.
2. **Repository name and visibility.** Settled: the name stays `GexoNet`, and he decided on 11 Dec to make the repository public so CI has free runner minutes. It was published after a scan of the working tree and every commit found no credential, key or secret to rotate.

---

## 2. What the product does

Three jobs, in the user's words: measure, manage, track.

1. **Measure.** Per-program and per-service byte counts, download and upload, live. Exact totals from the network adapter so the numbers always reconcile with what the OS and the provider report.
2. **Manage.** Per-program firewall rules: block or allow a program's traffic. Daily and monthly limits per program or overall, with alerts, and optionally a block when a limit is reached.
3. **Track.** Local history in SQLite with no retention limit: per minute, per hour, per day, per month, per program, per remote endpoint.
4. **Show.** A small resizable rectangle on screen, in always-on-top mode or sitting on the desktop, with recent-minutes usage, current speed and the top program.

---

## 3. Goals and non-goals

### v1 goals

- Accurate per-process download and upload byte counts, live and historical.
- Adapter-exact totals for the whole machine, plus current download and upload speed.
- Per-program firewall rules (block/allow) that survive reboot and can be reverted in one click.
- Daily and monthly limits with warnings, for the total and for individual programs.
- Local SQLite storage, no automatic deletion.
- Widget overlay with both placement modes, resizable, position remembered.
- Arabic and English UI, RTL correct.
- Autostart as administrator, single instance, tray icon.

### Explicit non-goals for v1

- **Actual speed throttling** (limiting a program to 500 KB/s, for example). Firewall rules can block or allow, not shape. See section 11 for what shaping would need.
- Per-connection or per-website inspection (decrypting TLS, SNI capture, DNS correlation). v1 stores remote endpoints, not page contents.
- Cloud sync, accounts, telemetry, remote dashboards.
- macOS and Linux. Android and iOS are a later phase, and the architecture keeps that door open (section 5.5).
- Kernel drivers and driver signing.

---

## 4. Platform and runtime constraints

| Constraint | Detail | Consequence |
| --- | --- | --- |
| Administrator | Starting an ETW real-time session on a kernel provider needs administrator rights (`SeSystemProfilePrivilege`), and Windows Firewall changes need administrator | The app requests elevation. A shortcut in the Startup folder cannot elevate silently, so autostart goes through Task Scheduler with "Run with highest privileges" |
| Windows 10 and 11 | Both ship `Microsoft-Windows-Kernel-Network` and the IP Helper and firewall APIs used here | One binary for both. Test on 10 22H2 and 11 23H2/24H2 |
| Flutter on Windows | Flutter's Windows target requires Windows 10 or later, x64 (arm64 is possible but a separate build) | x64 first. arm64 is a build-target decision for M10 |
| Two languages | Flutter/Dart for UI, native C++ for the Windows core, connected over FFI | Two toolchains in one repo: Flutter SDK plus Visual Studio with the C++ workload |
| Installer | MSIX packages run as the user and cannot request elevation the classic way | Classic installer (Inno Setup or WiX) with `requestedExecutionLevel=requireAdministrator`. MSIX stays a later option, likely paired with a service split |

---

## 5. Architecture

### 5.1 Shape

```
+--------------------------------------------------------------+
|  GexoNet.exe  (elevated, single instance, tray)              |
|                                                              |
|  +---------------------------+   +------------------------+  |
|  | Flutter UI (Dart)         |   | Native core (C++17)    |  |
|  |  - dashboard              |   |  - ETW consumer        |  |
|  |  - apps / rules / limits  |FFI|  - adapter sampler     |  |
|  |  - settings               |<->|  - firewall manager    |  |
|  |  - widget window          |   |  - SQLite writer       |  |
|  +---------------------------+   |  - limit evaluator     |  |
|                                  +------------------------+  |
+--------------------------------------------------------------+
```

One process, elevated, in v1. The Dart side owns everything the user sees. The C++ side owns everything the kernel and the OS APIs touch. They talk over a small C ABI.

### 5.2 Why one process in v1

A separate Windows service (LocalSystem) plus a non-elevated UI is the cleaner long-term shape, because measurement then continues when the UI is closed, and the UI does not need administrator rights. It also costs: a service, an IPC protocol, a second installer step, and a permission model between the two.

For v1 the app is elevated anyway and runs from login, so a single process gets the same result with much less machinery. The core is written so it can be moved behind a service later without touching the Dart UI: the FFI surface is defined as a request/event protocol, and a service transport can implement the same protocol. That split is a v2 decision, recorded in section 18.

### 5.3 Native core language

C++17 with MSVC, built as a DLL (`gexonet_core.dll`) with a versioned C ABI.

Why C++ here: the ETW consumer, the IP Helper calls and the firewall COM objects are all Win32 and COM, so C++ talks to them with no interop layer. No runtime to install, a small DLL, and a stable C ABI that Dart FFI consumes directly. Rust (`windows` crate) is a reasonable alternative with memory safety as the win; the cost is a second toolchain and more FFI plumbing. The plan uses C++ and records Rust as the alternative if the user prefers it.

### 5.4 FFI surface

Small and versioned. Everything crossing the boundary is either a fixed struct or a UTF-8 JSON string the core frees with `gexonet_free_string`.

```
uint32_t gexonet_abi_version(void);

int32_t  gexonet_start(const char* config_json, GxEventCallback cb, void* user);
void     gexonet_stop(void);

char*    gexonet_request(const char* method, const char* params_json);  // returns JSON
char*    gexonet_query(const char* method, const char* params_json);    // read-only JSON

void     gexonet_free_string(char* s);
```

- `gexonet_request` methods: `rules.set`, `rules.clear`, `limits.upsert`, `limits.delete`, `settings.update`, `history.purge`, `firewall.revert_all`.
- `gexonet_query` methods: `snapshot.live`, `apps.list`, `history.series`, `history.by_app`, `history.by_endpoint`, `rules.list`, `limits.list`, `db.stats`.
- Events pushed from core to Dart: `tick` (once per second, live speeds and top app), `limit.reached`, `rule.changed`, `core.error`. Delivery uses `NativeCallable.listener` (Dart side) so the callback can be invoked from the core's worker threads.

Threading: one ETW consumer thread, one sampler thread (1 Hz), one DB writer thread, one firewall worker. The Dart side never blocks on core I/O; every call is a short JSON round trip, and slow work is queued.

### 5.5 Keeping the phone/other-OS door open

The Dart UI talks to an abstract `NetworkCore` interface in Dart, with two planned implementations:

- `WindowsFfiCore`: the FFI bridge described above.
- A later `MobileCore`: Android `NetworkStatsManager`, iOS `NetworkStatistics`, no firewall.

Nothing in the UI layer touches Windows directly. That is the payoff for choosing Flutter, and it is a hard rule in code review.

---

## 6. Measurement design

This is the part that decides whether the product is believable, so it gets the most design and the strictest tests.

### 6.1 Per-program bytes: ETW consumer

Provider: `Microsoft-Windows-Kernel-Network` (GUID `7dd42a49-5329-4832-8dfd-43d979153a88`).

- Real-time session, `EVENT_TRACE_REAL_TIME_MODE`, buffer 64 KB with at least 8 buffers, flush timer 1 s, session name `GexoNet-KernelNetwork`.
- `OpenTrace` + `ProcessTrace` on a dedicated thread with `EVENT_TRACE_LOGFILEW`.
- Each data event carries `PID`, `size` (the byte count), `saddr`, `daddr`, `sport`, `dport`, `startime` and `endtime`. TCP and UDP over IPv4 and IPv6 each have their own event IDs, confirmed against the provider manifest on 11 Dec 2026:

  | | TCP over IPv4 | TCP over IPv6 | UDP over IPv4 | UDP over IPv6 |
  | --- | --- | --- | --- | --- |
  | Data sent | 10 | 26 | 42 | 58 |
  | Data received | 11 | 27 | 43 | 59 |

  Keyword `0x10` enables the IPv4 events and `0x20` the IPv6 ones. A wrong ID silently under-counts, so M1 still validates these counts against the adapter totals before anything else is built on them.
- Sources checked: the provider GUID `{7DD42A49-5329-4832-8DFD-43D979153A88}` and event field layout from the provider manifest (`wevtutil gp Microsoft-Windows-Kernel-Network /ge /gm`), the event table at https://detection.wiki/microsoft-windows-kernel-network/ and https://blog.costgraph.ai/etw-in-go/
- Counters: events seen, events lost (`EventsLost` from `ControlTrace`), buffer overruns. Lost events are surfaced in diagnostics and shown as a warning when non-zero, because a silent undercount is worse than a visible gap.

**Attribution caveats, all documented in the UI help:**

- Some traffic arrives with PID 4 (System) or another system process: server-side SMB, some driver-originated traffic, NAT, and VPN client internals. It is counted, and it is shown as `System` rather than hidden or guessed onto another program.
- A connection's bytes belong to the process that owned the socket, so a program that spawns a child process (browsers do this constantly) shows up as several processes. The app groups child processes under the parent app where the parent can be identified (see 6.3).
- Bytes that never leave the machine (loopback) are excluded from the total by default and counted separately, with a setting to include them.

### 6.2 Exact totals and live speed: adapter counters

`GetIfTable2` / `GetIfEntry2` (IP Helper API), polled at 1 Hz, gives per-interface `InOctets` and `OutOctets` (exact 64-bit counters maintained by the stack), plus `InBandwidth`/`OutBandwidth` for link capacity.

- Total download/upload = sum over active interfaces, excluding loopback and tunnel duplicates by default. VPN interfaces are shown as their own row and excluded from the physical total to avoid double counting; this is a setting.
- Current speed = delta of octets over the sample interval. Displayed with a short exponential moving average (about 3 s) so the number is readable, with the raw value available on the dashboard.
- Reconciliation: the sum of per-program bytes is compared with the adapter delta. A persistent gap is expected (PID 4 traffic, tunnel overhead, IPv6 tunnels), and the dashboard shows both numbers, labeled "attributed" and "total". That is honest by construction and is also the accuracy test in M1.

### 6.3 PID to program

- Resolve the image path once per PID with `QueryFullProcessImageNameW` (`PROCESS_QUERY_LIMITED_INFORMATION`), cache it keyed by PID **and process creation time**, so PID reuse cannot attach old bytes to a new program.
- Display name: file description and company from the version resource, falling back to the file name. For packaged apps, `GetPackageFullName` and the package display name, so a Store app reads as its app name.
- Process exit detection: a wait handle per tracked PID, plus a periodic reconciliation sweep, so bytes are flushed and the PID retired cleanly.
- Grouping: process tree walk (`NtQueryInformationProcess` parent PID plus creation-time sanity check) to group helper processes under a parent app, with the grouping rule visible and overridable per program.

### 6.4 Service-level attribution

The user asked which programs *and services* consume the connection. Without TLS inspection, the honest signals are:

- Remote IP and port per flow, from the ETW payload.
- **Hostnames from DNS lookups**: a second ETW consumer on `Microsoft-Windows-DNS-Client` (`{1C95126E-7EEA-49A9-A3FE-A378B03DDB4D}`) records the name each process resolved, which maps a remote IP back to the name the program actually asked for. That is a better signal than reverse DNS. It is still a hint, not a measurement: one IP can serve many names (CDNs), and a program using DNS over HTTPS bypasses it. When DNS gives nothing, fall back to cached reverse DNS.
- A small built-in table for well-known endpoints (Windows Update, OneDrive, Steam CDN, Discord, YouTube ranges) as a display hint, clearly labeled as a hint, never as a measurement.
- Per-endpoint byte totals rolled up per day, so "this program used 4 GB, of which 3.1 GB went to that host" is answerable.

This is stated in the plan and in the app's help so nobody expects per-website accuracy that would require breaking TLS.

### 6.5 Aggregation pipeline

```
ETW events (per second, in memory)
   -> per (app, direction) accumulator
   -> minute rows written by the DB writer thread (batched, one transaction per minute)
   -> hourly and daily rollups computed from minute rows
   -> monthly totals as a view over daily rows
```

Minute rows are the source of truth for the dashboard and the widget. Rollups keep long-range queries fast without deleting anything.

---

## 7. Storage design

SQLite (amalgamation compiled into the core, WAL mode, `synchronous=NORMAL`), at `%LOCALAPPDATA%\GexoNet\gexonet.db`.

No retention limit by default: nothing is deleted automatically. Size stays manageable because minute rows are compact and long ranges read rollups.

```sql
apps(id INTEGER PRIMARY KEY, exe_path TEXT, display_name TEXT, company TEXT,
     package_id TEXT, parent_app_id INTEGER, first_seen INTEGER, is_system INTEGER)

samples_minute(ts_minute INTEGER, app_id INTEGER, direction INTEGER,  -- 0=down 1=up
               bytes INTEGER, packets INTEGER,
               PRIMARY KEY (ts_minute, app_id, direction)) WITHOUT ROWID

samples_hour(ts_hour INTEGER, app_id INTEGER, direction INTEGER, bytes INTEGER,
             PRIMARY KEY (ts_hour, app_id, direction)) WITHOUT ROWID

samples_day(ts_day INTEGER, app_id INTEGER, direction INTEGER, bytes INTEGER,
            PRIMARY KEY (ts_day, app_id, direction)) WITHOUT ROWID

totals_minute(ts_minute INTEGER, iface_id TEXT, direction INTEGER, bytes INTEGER,
              PRIMARY KEY (ts_minute, iface_id, direction)) WITHOUT ROWID

endpoints_day(ts_day INTEGER, app_id INTEGER, host TEXT, port INTEGER,
              direction INTEGER, bytes INTEGER,
              PRIMARY KEY (ts_day, app_id, host, port, direction)) WITHOUT ROWID

limits(id INTEGER PRIMARY KEY, scope TEXT, scope_id INTEGER,   -- total | app
       period TEXT,                                            -- day | month
       bytes INTEGER, warn_percent INTEGER,
       on_reach TEXT,                                          -- none | alert | block
       anchor_day INTEGER, enabled INTEGER)

limit_events(id INTEGER PRIMARY KEY, limit_id INTEGER, period_start INTEGER,
             bytes_used INTEGER, kind TEXT, fired_at INTEGER)

rules(id INTEGER PRIMARY KEY, app_id INTEGER, direction INTEGER, action TEXT,
      fw_rule_name TEXT, source TEXT, created_at INTEGER)

settings(key TEXT PRIMARY KEY, value TEXT)
```

Notes:

- `settings` holds the schema version, language, unit style (IEC vs SI), widget geometry, autostart flag, limit defaults, and the loopback/VPN toggles.
- Sizes measured in M3, not guessed: a rough estimate is 40 active programs at minute granularity, about 100k rows per day, a few MB per month, and a daily-only history that is small enough to keep for years. M3 measures the real figure and puts it in the README.
- Rollups are rebuilt idempotently, so a crash mid-rollup cannot corrupt history.
- Crash safety: WAL plus one transaction per minute means at most one minute of granular data is at risk, and the adapter totals can backfill the gap.
- Optional pruning exists as a setting (keep minute detail for N months), off by default.

---

## 8. Firewall management

Per-program block and allow, through the Windows Firewall COM API (`INetFwPolicy2`, `INetFwRules`, `INetFwRule`, `netfw.h`). No kernel driver, no driver signing. Needs administrator, which the app already has.

Rule shape per managed program and direction:

| Property | Value |
| --- | --- |
| Name | `GexoNet\|<app_id>\|<direction>` |
| Grouping | `GexoNet` (one group, so every rule is findable and removable) |
| Program | full image path |
| Direction | in or out |
| Action | block or allow |
| Protocol | any |
| Profiles | all (domain, private, public) by default, per-profile override in settings |
| Edge traversal | block |

Behaviour:

- **Block** adds a block rule for that path and direction. If the machine's default outbound policy is allow (the normal case), the block rule is enough. If the default is block, an allow rule is needed to unblock, and the app reads `INetFwPolicy2` default policy to decide which to write.
- **Unblock** removes GexoNet rules for that program.
- **Revert all** removes the whole `GexoNet` group in one call, and is available from Settings and from a command-line switch, so the user is never stuck with a blocked network and a broken app.
- Rules are recorded in `rules` and in a plain-text journal under `%PROGRAMDATA%\GexoNet\rules.log`, so an uninstall can clean up even if the database is gone.
- Every rule write is verified by reading it back from `INetFwRules`.

Caveats to state in the UI:

- An established connection may keep working until it closes; a block applies to new connections. (Verify in M7; if Windows drops established flows, say so instead.)
- Packaged (Store) apps are identified by package SID, not by image path alone; M7 covers this case explicitly.
- Blocking shared Windows components (for example `svchost.exe`) can break DNS or Windows Update. The app warns before a rule that targets a system component, and refuses to write a rule that would block its own process.

---

## 9. Widget overlay

A second window, frameless, resizable, with remembered position and size per monitor and DPI.

Placement modes:

- **Always on top**: `SetWindowPos(HWND_TOPMOST)` plus `WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW`, so it never takes focus and never shows in Alt-Tab or the taskbar.
- **On the desktop**: parent the window to the desktop's `WorkerW`/`Progman` host, so it sits behind normal windows and stays with the desktop, the way desktop gadgets used to.
- Optional **click-through** (`WS_EX_TRANSPARENT|WS_EX_LAYERED`).

### Fullscreen: the rectangle gets out of the way

Decided with the user on 12 Dec, and it replaces the earlier "stay on top of everything" reading: the rectangle must **not** be visible over anything fullscreen. Not a game, not a video, nothing.

- `SHQueryUserNotificationState` reports `QUNS_RUNNING_D3D_FULL_SCREEN` and `QUNS_PRESENTATION_MODE` for exclusive fullscreen and presentation mode.
- Borderless fullscreen, which most games and players actually use, is not announced by that API, so it needs the second check: the foreground window covers its monitor's full bounds and is not the shell, the desktop, or us.
- Either way the widget **hides rather than closes**, and comes back when the state clears, with the same geometry and the same modes.
- Hiding is a setting and the default. He can turn it off if he ever wants the rectangle over a video.
- **Hiding never stops the measurement.** The ETW consumer and the adapter sampler are independent of the window, so the dashboard shows the traffic that happened while the rectangle was away. A meter that stops counting when it is hidden would be lying about exactly the hours it was not watching.

### Contents

Three things, from his description and the reference image:

1. **Columns over the last minutes**: a column chart of the last N minutes (default 2, matching the reference's roughly two minutes of bars), one column per bucket (default 5 s), download and upload distinguishable, time labels every 30 seconds as in the reference, and one y axis in Mbps with a few round numbers and the unit written once. Peak and total shown next to it, the way the reference puts a maximum and the two live figures in a footer line.
2. **Live download and upload**, as the largest figures in the widget, with the unit adapting (Kbps, Mbps).
3. **The top program right now**: name plus its current rate over the same window, updating about once per second.

### The reference image and what "better formatted" means

The image is a screenshot of another network monitor's column style display: a red title over the chart, a grey framed panel labelled "All Connections", red bars with a yellow and green stretch at the right, a y axis from 17.8 to 98.9 mbps, time labels at 8:40:06, 8:40:36 and 8:41:06, and a footer reading "(Max: 157.1 mbps) Down: 1.8 mbps Up: 83.8 mbps".

He wants that data, better formatted. The rules agreed with him:

- No frame, no title bar, no bevels, no shadows. The widget is the chart.
- One axis, few numbers, the unit written once.
- Clear hierarchy: the live figure large, the total and the maximum smaller beside it.
- A fixed colour per direction, the same on every screen: the download colour in the widget, the dashboard and the app detail are one value, and upload has its own.
- The axis flips with the reading direction, so in Arabic the chart runs right to left like the rest of the UI.
- The reason is not decoration: the chart has to stay readable inside a small rectangle on his screen without opening anything.

Bucket size, window length, axis ticks and font scale live in one small settings object, so the look can change without touching the chart code. He may still adjust it.

Sizes: a compact mode (roughly 220x120 logical px) and an expanded mode, both user-resizable within sensible bounds, with a minimum size that still renders the chart without clipping.

Implementation note: Flutter's multi-window support is still experimental, so the plan is a second `FlutterEngine` hosted in a natively created window (via `window_manager`-style plugin code or a small custom plugin), with a documented fallback of a single always-on-top compact window if the second-window path proves unstable in M6.

The reference image is described above and the rules derived from it are already in code (`app/lib/chart/minute_buckets.dart` and the layout settings object). What stays open is his reaction to the result, not the start of the work: he may still adjust the look, and the final look is confirmed with him as the widget lands.

---

## 10. Limits and alerts

- Limit scopes: whole machine, or one program.
- Periods: daily (resets at local midnight, DST-safe) and monthly (resets on a configurable anchor day, default 1, for billing cycles that do not start on the 1st).
- Thresholds: warning at a percentage (default 80%), reached at 100%. Each fires once per period, tracked in `limit_events` so a restart does not re-alert.
- On reach: `alert`, or `block` (writes firewall rules through the same path as section 8, marked with source `limit`), or `none`.
- Delivery: in-app banner, widget colour change, and a Windows toast through the WinRT toast API called from the core (avoids depending on a Flutter notification plugin that may lag on Windows).
- A limit's evaluation runs off the minute rollup, so it is at most a minute late, which is right for a data cap.
- Reset behaviour after a block: automatic at the next period start, plus a manual "resume now".

---

## 11. Throttling: why it is separate

Firewall rules allow or block. They cannot make a program slower. Actual speed limiting needs one of:

- A WFP callout driver (kernel-mode, needs signing and careful review), which is the only way to shape arbitrary traffic per process reliably.
- An NDIS lightweight filter driver, same signing and risk problem.
- Policy-based QoS, which is oriented at domain/GPO scenarios and does not give per-program rate limits on a home machine in a usable way.
- A local proxy that a program is forced through, which requires the program's cooperation and breaks on apps that ignore proxy settings.

So v1 blocks and alerts. Rate limiting is a separate capability with its own design, its own signing and driver work, and its own risk of destabilising networking. It is recorded as a later phase, not promised here.

---

## 12. Arabic and English

- `flutter gen-l10n` with `lib/l10n/app_en.arb` and `lib/l10n/app_ar.arb`. No hardcoded user-facing strings; a lint check in CI fails the build on a missing key.
- RTL by `Directionality` from the locale, with icons that flip marked explicitly and numbers, file paths and process names that must not flip.
- Fonts bundled: a Latin UI face plus an Arabic face (IBM Plex Sans Arabic or Noto Naskh Arabic), so rendering does not depend on what the machine has installed.
- Numerals: option for Western (0-9) or Arabic-Indic (٠-٩), default Western, since byte counts and speeds read better that way.
- Language switches without restart. Language defaults to the Windows UI language on first run.
- Screens are checked in both directions at every milestone that adds a screen, not at the end.

---

## 13. Screens and shell

- **Dashboard**: live download/upload speed, today and this month totals, a per-program table (bytes, current rate, share) sortable, and a timeline chart for a chosen range.
- **Program detail**: daily and monthly history, hourly chart, top endpoints, current firewall state, limits for that program.
- **Rules**: every program seen, with allowed/blocked state, a search box, and a revert-all action.
- **Limits**: list and editor for daily and monthly limits, with remaining-budget display.
- **Settings**: language, units, autostart, widget placement and click-through, loopback/VPN toggles, retention option, diagnostics export.
- **Tray**: show/hide widget, open window, pause collection, quit. Single instance enforced with a named mutex; a second launch focuses the first.

---

## 14. Repository layout (target)

```
GexoNet/
  README.md
  PLAN.md
  docs/            architecture notes, measured numbers, screenshots
  app/             Flutter app
    lib/           ui, core interface, ffi bridge, l10n
    windows/       runner, plugin glue for the widget window
    test/          widget and unit tests
  core/            native Windows core
    include/gexonet_core.h
    src/           etw/, sampler/, firewall/, store/, api/
    tests/         native tests
    CMakeLists.txt
  tools/           manifest dump script, traffic generator for tests, build scripts
```

---

## 15. Milestones, in order

Each milestone ends with a runnable thing, its own tests passing, and a short note in `docs/` recording what was measured.

### M0 Plan and repository
This document, the README, and the repository. No code.
**Done when**: the repo holds the plan and the user has seen it.

### M1 ETW core spike (native console app)
Real-time ETW session, per-PID byte counters, printed to a console.
**Tests**
- Dump the provider manifest on Windows 10 and 11 and confirm the event IDs in section 6.1 match on both; record them in `docs/etw-ids.md`.
- Download a known-size payload with one program; per-program bytes within 2% of the payload, with the adapter delta only sanity-checked as at least the attributed total. CI does this at 50 MB on every push.
- Compare with Task Manager's per-app network column during a 10-minute mixed run, on a real machine.
- Events-lost counter must stay at 0 under a 100 Mbps load for 30 minutes. **Where that load comes from is decided in `docs/soak.md`**: a sender on the local network or in a virtual machine drives the same ETW path, so the soak does not need the user's internet connection. A wide-area soak would move about 22.5 GB and is only run with his explicit agreement, with the volume stated first.
- CPU under 1% at idle traffic, under 3% at 100 Mbps; working set under 30 MB for the core alone.
**Done when**: the numbers reconcile and the IDs are documented.

### M2 Adapter sampler and speed
`GetIfTable2` sampling, per-interface totals, live speed with smoothing, VPN and loopback handling.
**Tests**
- Speed reading against Task Manager's network graph during a sustained download (within 5%).
- Wi-Fi, Ethernet, USB tethering and a VPN adapter each identified and labeled correctly.
- Interface hot-plug (unplug Wi-Fi, plug Ethernet) without a crash or a stuck speed reading.
- 24-hour soak with the speed series checked for drift against adapter totals.

### M3 Storage
Schema, migrations, writer thread, rollups, query API.
**Tests**
- Migration from an empty DB and from each prior schema version.
- Kill the process mid-write (`TerminateProcess`) 20 times; reopen and verify no corruption and at most one minute lost.
- Seed 30 days of synthetic data; verify dashboard queries under 50 ms and month-range queries under 200 ms.
- Measure real bytes-per-day and record the figure in `docs/storage.md`.
- Rollup rebuild produces identical results to a fresh computation.

### M4 Flutter shell and FFI bridge
Flutter app that starts the core, receives ticks, and shows raw numbers.
**Tests**
- Dart unit tests against a fake core, plus integration tests against the real DLL.
- Callback lifetime: hot restart, engine restart, and app exit do not crash or leak (checked with the Dart VM service and a handle count).
- 8-hour soak: handle count, memory and thread count flat.
- ABI version mismatch is refused with a clear message rather than undefined behaviour.

### M5 Dashboard and program views
Real screens on real data.
**Tests**
- Screen values cross-checked against direct SQL queries on the same database.
- Both languages, both directions, at 100% and 150% scaling.
- Empty states, one-day data, and a year of data all render without clipping.

### M6 Widget overlay
Second window, both placement modes, resizing, live content.
**Tests**
- Always-on-top stays above a maximized window and a full-screen video.
- Desktop mode stays behind normal windows and survives an Explorer restart.
- Click-through verified by clicking what is underneath it.
- Multi-monitor with mixed DPI: position, size and text scale restored correctly after restart.
- Resize to the minimum size without clipping; chart and labels reflow.
- 24-hour soak at 1 Hz updates: CPU under 2%, no growth in memory or GDI/USER handles.
- Layout checked against the user's reference image before the milestone closes.

### M7 Firewall management
Rule create/remove/verify, revert-all, safety guards.
**Tests**
- A test executable is blocked and allowed again; `netstat` and a real request confirm the effect.
- Established-connection behaviour documented with evidence.
- Revert-all restores the machine with no leftover `GexoNet` rules (verified with `netsh advfirewall firewall show rule name=all`).
- Non-admin run path: the app refuses with a clear message instead of failing halfway.
- Uninstall removes every rule, even after the database is deleted (journal path).
- Store-app (package SID) blocking covered by one explicit test.
- Self-protection: the app cannot block itself or the loopback DNS path it needs.

### M8 Limits and alerts
Limits, evaluation, alerts, optional block on reach.
**Tests**
- Time-travel tests with an injected clock: warning at 80%, reached at 100%, exactly once per period.
- Monthly anchor day 15 and day 1 both reset correctly; DST transition day does not double-fire.
- Toast delivery on Windows 10 and 11 with notifications disabled and enabled.
- Block-on-reach writes and later removes the right rules.
- Restart mid-period does not re-alert.

### M9 Arabic and English pass
Full string coverage, RTL, fonts, numerals.
**Tests**
- CI fails on any missing ARB key; a grep for user-facing literals in `lib/` returns nothing.
- Every screen screenshotted in Arabic and English at 100% and 150% scaling.
- Mixed content (Arabic label, Latin path, numbers) renders without reordering errors.

### M10 Packaging, elevation, autostart
Installer, admin manifest, Task Scheduler autostart, per-user data location, upgrade path.
**Tests**
- Clean Windows 10 and 11 VM: install, autostart, UAC prompt, run, uninstall, no leftovers in Program Files, ProgramData or the firewall.
- Upgrade over a running version preserves history and settings.
- SmartScreen behaviour recorded; code signing recommended and priced as an option.
- Installer refuses to run on an unsupported OS with a clear message.

### M11 Hardening and v1.0
Performance budget enforced, error paths reviewed, diagnostics export, docs.
**Tests**
- Full regression run on both OS versions.
- 72-hour soak with the widget up: no crash, no handle growth, DB integrity check clean.
- Elevated-surface review: every FFI entry point validated, no shell or path injection, no unvalidated input reaching a firewall call.
- Diagnostics export contains no secrets and no hostnames beyond what the user chooses.

---

## 16. Test strategy across the whole product

| Level | What it covers | Tooling |
| --- | --- | --- |
| Native unit | ETW payload parsing, PID cache, rollup math, limit evaluation, rule naming | a small C++ test binary, run in CI |
| Dart unit | formatting, localization, chart math, view models | `flutter test` |
| Integration | FFI round trips, DB queries, rule writes on a test machine | Dart integration tests plus a PowerShell harness |
| End-to-end | install, autostart, measure, block, alert, uninstall | scripted on a VM snapshot |
| Performance | CPU, memory, handles, DB latency, event loss | recorded per milestone in `docs/perf.md` |
| Accuracy | per-program bytes vs adapter totals, speed vs Task Manager | the traffic generator in `tools/`, fixed-size transfers |

The traffic generator is a small script (curl or a socket flooder) that produces a known number of bytes over TCP and UDP so accuracy tests are repeatable rather than eyeballed.

---

## 17. Performance and resource budget

| Metric | Target | Enforced at |
| --- | --- | --- |
| CPU, idle traffic, widget hidden | under 0.5% | M4 |
| CPU, widget visible, 1 Hz updates | under 2% | M6 |
| CPU, 100 Mbps sustained | under 4% | M1 |
| Working set, whole app | under 150 MB (Flutter engine plus core) | M6 |
| ETW events lost | 0 at 100 Mbps for 30 min, driven from a LAN peer or a VM (see `docs/soak.md`) | M1 |
| Dashboard query | under 50 ms | M3 |
| Cold start to first data | under 3 s | M4 |

---

## 18. Risks and decisions still open

| Risk | Impact | Mitigation |
| --- | --- | --- |
| ETW attribution gaps (PID 4, drivers) | Per-program numbers look low next to the total | Show both numbers, label the gap, document it. Never silently redistribute |
| Elevation everywhere | Any bug is a bug with admin rights | Small FFI surface, input validation, no shell execution, no network calls |
| Second Flutter window instability | Widget may be flaky | Fallback: single always-on-top compact window (M6) |
| Flutter desktop maturity for tray/notifications | Missing platform features | Use the native core for tray and toasts instead of thin plugins |
| Firewall rules left behind | User's network broken after uninstall | Journal outside the DB, revert-all, uninstall cleanup, tested in M7 |
| SQLite growth over years | Large DB | Rollups keep it small, pruning available but off by default |
| Arabic layout issues found late | Rework at the end | Both languages checked at every screen milestone |

Decisions to confirm with the user when they come up:

1. Single elevated process in v1, or the service split now (section 5.2). Plan: single process.
2. Native core language: C++ (plan) or Rust.
3. Installer: classic elevated installer (plan) versus MSIX with a service.
4. arm64 Windows build: needed or not.
5. Code signing certificate: purchase or live with SmartScreen warnings.

---

## 19. Glossary

- **ETW**: Event Tracing for Windows. The OS's built-in event pipeline; `Microsoft-Windows-Kernel-Network` emits a small event for every network data transfer, including the process ID and the byte count.
- **FFI**: Foreign Function Interface. Dart's `dart:ffi` calls into a C ABI, which is how Flutter talks to the native core.
- **WFP**: Windows Filtering Platform, the kernel framework the firewall is built on. Firewall rules are WFP filters created through a user-mode API.
- **Adapter counters**: the octet counters the network stack keeps per interface, exposed through the IP Helper API.
- **Rollup**: a pre-aggregated row (hour or day) computed from finer rows, so long ranges stay fast.
