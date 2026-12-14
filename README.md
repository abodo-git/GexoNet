# GexoNet

A Windows program that measures, manages and records internet usage: which programs and services use the connection and how much, a small resizable rectangle on the desktop showing recent usage, current speed and the top program right now, per-program firewall control, and daily and monthly limit alerts. Arabic and English.

**Status: working build.** A Windows core that reads per-process network traffic from
ETW, a Flutter window over it through FFI, and an installer built in CI. The plan is in
[PLAN.md](PLAN.md); what is measured and how is in [docs/](docs/).

## Planned shape

- **UI**: Flutter (Dart), so the same interface can run on a phone or another OS later.
- **Windows core**: C++17, behind a versioned C ABI called from Dart over FFI.
- **Measurement**: an ETW consumer on `Microsoft-Windows-Kernel-Network` for per-process bytes, plus adapter counters (`GetIfTable2`) for exact totals and live speed.
- **Management**: per-program firewall rules through the Windows Firewall API. Needs administrator. No kernel driver, no driver signing.
- **Storage**: local SQLite, no automatic deletion.
- **Platforms**: Windows 10 and Windows 11, x64.

## What v1 does not do

Actual speed throttling. Firewall rules allow or block, they cannot slow a program down; shaping needs a signed kernel driver and a separate design. See section 11 of the plan.

## Open items

- The reference image for the widget layout has not arrived yet; the layout in the plan is derived from the description until it does.
- The repository name and its private visibility are a proposal and can change.

## Building and testing

```
cmake -S core -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/gx_tests        # measurement logic
./build/gx_store_tests  # storage
./build/gx_abi_tests    # the C ABI the UI will call
```

On Windows use `-G "Visual Studio 17 2022" -A x64` and run the same three binaries from `build\Release`. `gx_probe.exe --seconds 60` prints per-process bytes, the adapter delta, lost events, CPU and working set, which is how the measurement gate is checked; `tools/check_gate.py` compares that report against a known payload size.

CI runs the three suites on Linux and on Windows, and a Windows job produces the measurement numbers.

## The two published plan pages

The engineering page (https://files.instinct.com/599mrtibox00) and the interface page (https://files.instinct.com/jsf7lcj5cjto) are hosted Files. Their sources are in this repository, under `docs/pages/engineering` and `docs/pages/interface`, and `docs/pages/HANDOVER.md` records how each one is built and published, with the file IDs and the operation numbering. Edit the page here and publish from this source; do not rebuild it somewhere else.
