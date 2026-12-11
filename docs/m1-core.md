# M1: measurement core

11 Dec 2026. First slice of the native core: the portable measurement logic, the Windows consumer and sampler, and the C ABI, with the tests that run anywhere.

## What is in the tree

| Path | What it is |
| --- | --- |
| `core/src/common/etw_decode.*` | event id to shape, payload decode for TCP/UDP over IPv4 and IPv6 |
| `core/src/common/aggregator.*` | folds transfers into minute rows per app and direction, with late-event accounting |
| `core/src/common/pid_registry.*` | process instance to app id, keyed by pid plus creation time |
| `core/src/common/rate_window.*` | per-second ring for live speed and the top program right now |
| `core/src/win/etw_consumer.*` | real-time `Microsoft-Windows-Kernel-Network` session, Windows only |
| `core/src/win/adapter_sampler.*` | `GetIfTable2` octet counters per interface, Windows only |
| `core/src/win/process_map.*` | pid to image path, creation time, version strings, package id, Windows only |
| `core/src/api/api.cpp` | the C ABI from `core/include/gexonet_core.h` |

## Numbers, this machine

```
gx_tests       21 cases, 124 checks, 0 failures
gx_abi_tests    5 cases,  11 checks, 0 failures
```

Build: gcc 11.4, `-Wall -Wextra`, zero warnings. Host: Linux x86-64, 1 vCPU. The Windows files compile here only through their non-Windows branches, which is what `gx_abi_tests` exercises.

## What the tests prove

- Every data-transfer event id maps to the right family, transport and direction, and the connection, retransmit and failure ids are rejected rather than counted as bytes.
- IPv4 and IPv6 payloads decode to pid, size, ports and addresses; short buffers, unknown ids and zero-byte transfers are refused.
- Minute bucketing sums per app and direction, keeps the open minute live, drains only closed minutes, and counts late events instead of misfiling them.
- A reused pid is treated as a new process, so one program's history cannot leak into another's.
- Rates slide with time, the top program is picked over a window, ties resolve to the lower app id so the widget does not flicker, and pruning bounds memory (600 seconds to 60).
- The ABI reports its version, fails cleanly when the platform cannot sample, returns the JSON fields the UI reads, and stops idempotently.

## What is not proven yet, and needs a Windows machine

- Starting the ETW session, event delivery and the lost-event counter.
- Adapter counters, and live speed against Task Manager.
- Process naming from version resources and packaged apps.
- The M1 gate from the plan: a 1 GB download within 2% of the adapter delta, zero lost events at 100 Mbps for 30 minutes, CPU and working set numbers.

## Running it

```
cmake -S core -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/gx_tests
./build/gx_abi_tests
```

On Windows: `cmake -S core -B build -G "Visual Studio 17 2022" -A x64`, build, then the same two test binaries, and run `tools\dump-etw-manifest.cmd` to compare the live manifest against `docs/etw-ids.md`.
