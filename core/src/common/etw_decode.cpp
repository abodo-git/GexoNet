#include "common/etw_decode.h"

#include <cstring>

namespace gx {

namespace {

constexpr size_t kPayloadV4 = 28;
constexpr size_t kPayloadV6 = 52;

uint16_t readU16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

uint32_t readU32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

}  // namespace

bool eventIdToShape(uint16_t event_id, NetFamily* family, Transport* transport,
                    Direction* dir) {
  switch (event_id) {
    case 10: if (family) *family = NetFamily::V4; if (transport) *transport = Transport::Tcp; if (dir) *dir = Direction::Up; return true;
    case 11: if (family) *family = NetFamily::V4; if (transport) *transport = Transport::Tcp; if (dir) *dir = Direction::Down; return true;
    case 26: if (family) *family = NetFamily::V6; if (transport) *transport = Transport::Tcp; if (dir) *dir = Direction::Up; return true;
    case 27: if (family) *family = NetFamily::V6; if (transport) *transport = Transport::Tcp; if (dir) *dir = Direction::Down; return true;
    case 42: if (family) *family = NetFamily::V4; if (transport) *transport = Transport::Udp; if (dir) *dir = Direction::Up; return true;
    case 43: if (family) *family = NetFamily::V4; if (transport) *transport = Transport::Udp; if (dir) *dir = Direction::Down; return true;
    case 58: if (family) *family = NetFamily::V6; if (transport) *transport = Transport::Udp; if (dir) *dir = Direction::Up; return true;
    case 59: if (family) *family = NetFamily::V6; if (transport) *transport = Transport::Udp; if (dir) *dir = Direction::Down; return true;
    default: return false;
  }
}

DecodeResult decodeNetEvent(uint16_t event_id, const uint8_t* data, size_t len,
                            NetEvent* out) {
  NetFamily family = NetFamily::V4;
  Transport transport = Transport::Tcp;
  Direction dir = Direction::Down;
  /* The id decides first: a connection event is NotData whatever else is wrong. */
  if (!eventIdToShape(event_id, &family, &transport, &dir)) return DecodeResult::NotData;
  if (!out || !data) return DecodeResult::Malformed;

  if (family == NetFamily::V4) {
    if (len < kPayloadV4) return DecodeResult::Malformed;
    out->pid = readU32(data + 0);
    out->size = readU32(data + 4);
    /* The manifest types these as UInt32, so the field is a host-order
     * integer on x64. Store the address as network-order octets, which is
     * what everything downstream expects. */
    const uint32_t daddr = readU32(data + 8);
    const uint32_t saddr = readU32(data + 12);
    out->remote_addr[0] = static_cast<uint8_t>((daddr >> 24) & 0xff);
    out->remote_addr[1] = static_cast<uint8_t>((daddr >> 16) & 0xff);
    out->remote_addr[2] = static_cast<uint8_t>((daddr >> 8) & 0xff);
    out->remote_addr[3] = static_cast<uint8_t>(daddr & 0xff);
    out->local_addr[0] = static_cast<uint8_t>((saddr >> 24) & 0xff);
    out->local_addr[1] = static_cast<uint8_t>((saddr >> 16) & 0xff);
    out->local_addr[2] = static_cast<uint8_t>((saddr >> 8) & 0xff);
    out->local_addr[3] = static_cast<uint8_t>(saddr & 0xff);
    out->dport = readU16(data + 16);
    out->sport = readU16(data + 18);
  } else {
    if (len < kPayloadV6) return DecodeResult::Malformed;
    out->pid = readU32(data + 0);
    out->size = readU32(data + 4);
    std::memcpy(out->remote_addr, data + 8, 16);
    std::memcpy(out->local_addr, data + 24, 16);
    out->dport = readU16(data + 40);
    out->sport = readU16(data + 42);
  }

  if (out->size == 0) return DecodeResult::Empty; /* pure ACKs, keep-alives */
  out->family = family;
  out->transport = transport;
  out->dir = dir;
  return DecodeResult::Ok;
}

}  // namespace gx
