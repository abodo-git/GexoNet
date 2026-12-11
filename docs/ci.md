# CI

Three jobs in `.github/workflows/ci.yml`, all of them tests: nothing here builds a release, an installer or a package.

| Job | What it proves |
| --- | --- |
| `linux-tests` | The measurement logic, the storage layer and the C ABI build and pass on gcc |
| `windows-tests` | The same three suites build under MSVC and pass on Windows, which is the first real compile of the Windows layer (ETW consumer, adapter sampler, process map) |
| `windows-gate` | The measurement gate: a fixed 100 MB download is timed while `gx_probe` samples, then `tools/check_gate.py` compares the numbers |

## The gate, in the plan's terms

The plan asks for a 1 GB download within 2% of the adapter delta, zero lost events at 100 Mbps for 30 minutes, and CPU and working set figures. What a hosted runner can do honestly is the same shape at a smaller size: 100 MB instead of 1 GB, and a window of about 75 seconds instead of 30 minutes. A shared runner does not hold a steady 100 Mbps, so the sustained-rate part still needs a real machine; the accuracy and the loss counters do not.

`check_gate.py` fails on any of:

- the downloader's attributed bytes off the payload size by more than 2%
- an adapter delta smaller than the attributed total, which cannot happen
- any lost ETW event
- any data event that failed to decode

## Reading a failure

`ETW session did not start: ...` means the runner could not start a kernel session, usually because the process was not elevated. That is a fact about the runner, not about the code, and the script says so instead of reporting a pass. If it happens, the gate numbers move to a real Windows machine and everything else in CI still counts.
