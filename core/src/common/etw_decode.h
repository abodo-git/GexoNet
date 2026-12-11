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

/* Decodes a data-transfer event payload.
 *
 * IPv4 payload: PID u32, size u32, daddr u32, saddr u32, dport u16, sport u16,
 *               startime u32, endtime u32 (28 bytes)
 * IPv6 payload: PID u32, size u32, daddr 16, saddr 16, dport u16, sport u16,
 *               startime u32, endtime u32 (52 bytes)
 * Returns false on an unknown id, a short buffer, or a zero-byte transfer. */
bool decodeNetEvent(uint16_t event_id, const uint8_t* data, size_t len, NetEvent* out);

}  // namespace gx

#endif
