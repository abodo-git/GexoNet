# The soak: where 100 Mbps comes from

The plan asks for zero lost events at 100 Mbps for 30 minutes, and CPU and memory at that rate. Before anyone runs that on the user's connection, this works out what the test actually needs.

## What the soak has to prove

Four things, none of which depend on where the traffic goes:

1. The ETW consumer keeps up: no lost events, no decode failures.
2. Attribution stays accurate while the rate is high, not just for a 50 MB burst.
3. CPU and working set stay inside the budget over a long run.
4. The minute rows keep landing in SQLite without a stall or a growing queue.

## Why a local sender is the same test

`Microsoft-Windows-Kernel-Network` reports a transfer per socket, with the pid and the byte count. The provider does not know or care whether the peer is across the internet or on the same switch: the same event is emitted for a LAN transfer, the same decoder runs, the same aggregation, the same database write. A 30-minute 100 Mbps transfer from a machine on the same network exercises the identical code path at the identical rate.

Adapter counters behave the same way: a LAN transfer increments the physical interface's octet counters, so the reconciliation between attributed bytes and adapter delta is still real.

## What a local sender does not cover

- **The ISP path and the physical driver's offload behaviour.** A virtual switch or a second machine on the same NIC exercises the driver, but a virtual adapter does not. RSS, large-send offload and driver-specific quirks are the part a local test may miss.
- **VPN and tunnel behaviour.** Those are separate cases already covered by their own unit tests and by a short manual check.
- **Loopback does not count.** Windows routes traffic addressed to the machine's own LAN address over the loopback path, so a sender on the same host would produce no adapter counters and no wire traffic. The peer has to be a different host. Loopback traffic is excluded from totals by design anyway.

## The volume, in plain numbers

100 Mbps for 30 minutes is 12.5 MB/s for 1,800 seconds: **22.5 GB**. The 1 GB attribution check adds 1 GB, so a wide-area soak moves about **23.5 GB** through the user's connection. On a metered line that is a real cost, and it is his data, not the project's.

## Options, cheapest first

| Where the sender runs | External data | What it covers |
| --- | --- | --- |
| A virtual machine on his machine, talking to the host over a virtual switch | 0 bytes | The whole soak: rate, loss, CPU, memory, storage. Misses physical driver behaviour |
| A second device on his LAN (another PC, a phone with a hotspot, a Raspberry Pi) | 0 bytes | The same, and through the real NIC driver |
| A cloud VM as sender | His download allowance only | The same, and through the ISP path if he wants that too |
| A wide-area soak from an internet host | About 23.5 GB | Everything, including the ISP path |

The default is the first two. A wide-area soak is opt-in, and the number above is stated to him before he is asked, not after.

## What CI already produces

The hosted runner does the small version on every push: 50 MB downloaded, per-process bytes within 0.15% of the payload, zero lost events, zero decode failures, 46 ms of CPU and 7,312 KB of working set over 90 seconds. What it cannot do is hold a rate, which is exactly the part the local soak covers.
