#ifndef GX_COMMON_ETW_DECODE_H
#define GX_COMMON_ETW_DECODE_H

#include <cstddef>
#include <cstdint>

#include "common/bytes.h"

namespace gx {

enum class NetFamily : uint8_t { V4 = 0, V6 = 1 };
enum class Transport : uint8_t { Tcp = 0, Udp = 1 };

/* One network data transfer as the kernel reports it. */
struct NetEvent {
  uint32_t pid = 0;
  uint32_t size = 0; /* bytes in this transfer */
  uint16_t sport = 0;
  uint16_t dport = 0;
  uint8_t local_addr[16] = {0};
  uint8_t remote_addr[16] = {0};
  NetFamily family = NetFamily::V4;
  Transport transport = Transport::Tcp;
  Direction dir = Direction::Down;
};

/* Maps a Microsoft-Windows-Kernel-Network event id to its shape.
 *
 * Ids are from the provider manifest (wevtutil gp Microsoft-Windows-Kernel-Network
 * /ge /gm): TCPv4 10 sent / 11 received, TCPv6 26/27, UDPv4 42/43, UDPv6 58/59.
 * Everything else in the provider is a connection or retransmit event and is
 * not a byte count, so it is rejected here rather than guessed at. */
bool eventIdToShape(uint16_t event_id, NetFamily* family, Transport* transport, Direction* dir);

/* What came out of one event.
 *
 * Empty is a real transfer with no payload (a pure ACK, a keep-alive): it is
 * skipped on purpose, not a failure. Malformed is a buffer that did not match
 * the manifest layout, which is the only case worth counting as a defect. */
enum class DecodeResult { Ok, NotData, Empty, Malformed };

/* Decodes a data-transfer event payload.
 *
 * IPv4 payload: PID u32, size u32, daddr u32, saddr u32, dport u16, sport u16,
 *               startime u32, endtime u32 (28 bytes)
 * IPv6 payload: PID u32, size u32, daddr 16, saddr 16, dport u16, sport u16,
 *               startime u32, endtime u32 (52 bytes)
 * Returns NotData for an unknown id, Malformed for a short buffer, Empty for
 * a zero-byte transfer, and Ok when a byte count was read. */
DecodeResult decodeNetEvent(uint16_t event_id, const uint8_t* data, size_t len,
                            NetEvent* out);

}  // namespace gx

#endif
