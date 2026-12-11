#!/usr/bin/env python3
"""Compares a gx_probe JSON report against the M1 gate.

Reads the probe output, finds the process that did the download, and checks:

  1. the downloader's attributed bytes are within tolerance of the payload size
  2. the adapter delta is at least the attributed total (it can only be more,
     because other traffic on the machine is counted there and not here)
  3. no ETW events were lost
  4. the decode failure count is zero

Prints every number it used, so a failure is readable rather than a verdict.
Exit codes: 0 pass, 1 gate failed, 2 the probe could not measure at all.
"""

import argparse
import json
import sys


def human(n):
    for unit in ("B", "KB", "MB", "GB"):
        if abs(n) < 1000 or unit == "GB":
            return f"{n:.1f} {unit}"
        n /= 1000.0
    return f"{n:.1f} GB"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("report")
    ap.add_argument("--expect-bytes", type=int, required=True)
    ap.add_argument("--tolerance", type=float, default=0.02)
    ap.add_argument("--process-hint", default="curl")
    args = ap.parse_args()

    with open(args.report, "r", encoding="utf-8") as fh:
        data = json.load(fh)

    etw = data.get("etw", {})
    if not etw.get("started"):
        print(f"ETW session did not start: {etw.get('error') or 'no reason reported'}")
        print("Nothing was measured. This is usually a missing administrator token.")
        return 2

    print(f"window: {data.get('seconds'):.1f}s")
    print(f"etw: {etw.get('events')} events, {human(etw.get('bytes', 0))}, "
          f"lost {etw.get('lost')}, decode failures {etw.get('decode_failures')}, "
          f"zero-byte transfers skipped {etw.get('skipped_empty')}")
    adapter = data.get("adapter", {})
    print(f"adapter: rx {human(adapter.get('rx_delta', 0))} tx {human(adapter.get('tx_delta', 0))} "
          f"over {adapter.get('interfaces')} interfaces")
    attributed = data.get("attributed", {})
    print(f"attributed: down {human(attributed.get('down', 0))} up {human(attributed.get('up', 0))}")
    print(f"cpu: {data.get('cpu_ms')} ms, working set {data.get('working_set_kb')} KB")

    processes = data.get("processes", [])
    hint = args.process_hint.lower()

    def matches(p):
        return hint in (p.get("name") or "").lower() or hint in (p.get("path") or "").lower()

    hinted = [p for p in processes if matches(p)]
    if hinted:
        target = max(hinted, key=lambda p: p.get("down", 0))
    elif processes:
        target = max(processes, key=lambda p: p.get("down", 0))
    else:
        print("No per-process rows at all.")
        return 1

    print(f"download process: pid {target['pid']} '{target.get('name')}' "
          f"down {human(target.get('down', 0))}")

    failures = []
    expected = args.expect_bytes
    got = target.get("down", 0)
    error = abs(got - expected) / expected if expected else 1.0
    verdict = "within" if error <= args.tolerance else "OUTSIDE"
    print(f"accuracy: {got} bytes against {expected} expected, {error * 100:.2f}% {verdict} "
          f"the {args.tolerance * 100:.0f}% gate")
    if error > args.tolerance:
        failures.append(f"attributed bytes are {error * 100:.2f}% off the payload size")

    if adapter.get("rx_delta", 0) < attributed.get("down", 0):
        failures.append("adapter delta is smaller than the attributed total, which cannot happen")
    if etw.get("lost", 0) != 0:
        failures.append(f"{etw['lost']} ETW events were lost")
    if etw.get("decode_failures", 0) != 0:
        failures.append(f"{etw['decode_failures']} data events failed to decode")

    if failures:
        print("\nFAILED:")
        for f in failures:
            print(f"  - {f}")
        return 1

    print("\nGate passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
