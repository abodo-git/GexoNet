# Kernel-Network event ids

Provider: `Microsoft-Windows-Kernel-Network`, GUID `{7DD42A49-5329-4832-8DFD-43D979153A88}`.

| | TCP over IPv4 | TCP over IPv6 | UDP over IPv4 | UDP over IPv6 |
| --- | --- | --- | --- | --- |
| Data sent | 10 | 26 | 42 | 58 |
| Data received | 11 | 27 | 43 | 59 |

Keywords: `0x10` enables the IPv4 events, `0x20` the IPv6 ones.

Payload layout, confirmed from the provider manifest:

- IPv4: `PID` u32, `size` u32, `daddr` u32, `saddr` u32, `dport` u16, `sport` u16, `startime` u32, `endtime` u32 (28 bytes).
- IPv6: `PID` u32, `size` u32, `daddr` 16, `saddr` 16, `dport` u16, `sport` u16, `startime` u32, `endtime` u32 (52 bytes).

Everything else the provider emits (connection attempted, established, closed, retransmit, failed) is not a byte count and is rejected by `decodeNetEvent` rather than guessed at. `decodeNetEvent` also drops zero-byte transfers, which are pure ACKs and keep-alives.

## Confirming on a target machine

```
tools\dump-etw-manifest.cmd
```

writes `docs/etw-manifest.txt` with the live manifest from the machine being tested. M1 compares that against the table above on Windows 10 and Windows 11 before any number from the consumer is trusted.

Sources checked 11 Dec 2026: the provider manifest layout, https://detection.wiki/microsoft-windows-kernel-network/ and https://blog.costgraph.ai/etw-in-go/.
