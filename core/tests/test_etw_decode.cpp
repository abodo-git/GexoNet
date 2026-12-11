#include "common/etw_decode.h"
#include "test_util.h"

#include <cstring>
#include <vector>

using gx::Direction;
using gx::NetEvent;
using gx::NetFamily;
using gx::Transport;

namespace {

void putU16(std::vector<uint8_t>& b, size_t at, uint16_t v) {
  b[at] = static_cast<uint8_t>(v & 0xff);
  b[at + 1] = static_cast<uint8_t>((v >> 8) & 0xff);
}

void putU32(std::vector<uint8_t>& b, size_t at, uint32_t v) {
  b[at] = static_cast<uint8_t>(v & 0xff);
  b[at + 1] = static_cast<uint8_t>((v >> 8) & 0xff);
  b[at + 2] = static_cast<uint8_t>((v >> 16) & 0xff);
  b[at + 3] = static_cast<uint8_t>((v >> 24) & 0xff);
}

std::vector<uint8_t> payloadV4(uint32_t pid, uint32_t size, uint16_t dport, uint16_t sport) {
  std::vector<uint8_t> b(28, 0);
  putU32(b, 0, pid);
  putU32(b, 4, size);
  putU32(b, 8, 0x08080808);   /* daddr 8.8.8.8 */
  putU32(b, 12, 0xC0A80102);  /* saddr 192.168.1.2 */
  putU16(b, 16, dport);
  putU16(b, 18, sport);
  return b;
}

std::vector<uint8_t> payloadV6(uint32_t pid, uint32_t size, uint16_t dport, uint16_t sport) {
  std::vector<uint8_t> b(52, 0);
  putU32(b, 0, pid);
  putU32(b, 4, size);
  b[8] = 0x20; b[9] = 0x01;  /* remote address starts 2001:... */
  b[24] = 0xfe; b[25] = 0x80; /* local address starts fe80:... */
  putU16(b, 40, dport);
  putU16(b, 42, sport);
  return b;
}

}  // namespace

TEST(etw_decode_maps_every_data_event_id) {
  struct Expect {
    uint16_t id;
    NetFamily family;
    Transport transport;
    Direction dir;
  };
  const Expect table[] = {
      {10, NetFamily::V4, Transport::Tcp, Direction::Up},
      {11, NetFamily::V4, Transport::Tcp, Direction::Down},
      {26, NetFamily::V6, Transport::Tcp, Direction::Up},
      {27, NetFamily::V6, Transport::Tcp, Direction::Down},
      {42, NetFamily::V4, Transport::Udp, Direction::Up},
      {43, NetFamily::V4, Transport::Udp, Direction::Down},
      {58, NetFamily::V6, Transport::Udp, Direction::Up},
      {59, NetFamily::V6, Transport::Udp, Direction::Down},
  };
  for (const auto& e : table) {
    NetFamily f = NetFamily::V4;
    Transport t = Transport::Tcp;
    Direction d = Direction::Down;
    CHECK(gx::eventIdToShape(e.id, &f, &t, &d));
    CHECK(f == e.family);
    CHECK(t == e.transport);
    CHECK(d == e.dir);
  }
}

TEST(etw_decode_rejects_connection_and_retransmit_events) {
  const uint16_t not_data[] = {12, 13, 14, 15, 16, 17, 18, 28, 29, 30, 31, 34, 49};
  for (uint16_t id : not_data) {
    CHECK(!gx::eventIdToShape(id, nullptr, nullptr, nullptr));
    std::vector<uint8_t> buf(64, 0);
    CHECK(gx::decodeNetEvent(id, buf.data(), buf.size(), nullptr) == gx::DecodeResult::NotData);
  }
}

TEST(etw_decode_reads_ipv4_payload) {
  auto buf = payloadV4(4242, 1460, 443, 51515);
  NetEvent e;
  CHECK(gx::decodeNetEvent(10, buf.data(), buf.size(), &e) == gx::DecodeResult::Ok);
  CHECK_EQ(e.pid, static_cast<uint32_t>(4242));
  CHECK_EQ(e.size, static_cast<uint32_t>(1460));
  CHECK_EQ(e.dport, static_cast<uint16_t>(443));
  CHECK_EQ(e.sport, static_cast<uint16_t>(51515));
  CHECK_EQ(static_cast<int>(e.remote_addr[0]), 8);
  CHECK_EQ(static_cast<int>(e.local_addr[0]), 192);
  CHECK_EQ(static_cast<int>(e.local_addr[3]), 2); /* 192.168.1.2, network order */
  CHECK(e.dir == Direction::Up);
  CHECK(e.family == NetFamily::V4);
}

TEST(etw_decode_reads_ipv6_payload) {
  auto buf = payloadV6(99, 512, 53, 50000);
  NetEvent e;
  CHECK(gx::decodeNetEvent(59, buf.data(), buf.size(), &e) == gx::DecodeResult::Ok);
  CHECK_EQ(e.pid, static_cast<uint32_t>(99));
  CHECK_EQ(e.size, static_cast<uint32_t>(512));
  CHECK_EQ(e.dport, static_cast<uint16_t>(53));
  CHECK_EQ(static_cast<int>(e.remote_addr[0]), 0x20);
  CHECK_EQ(static_cast<int>(e.local_addr[0]), 0xfe);
  CHECK(e.dir == Direction::Down);
  CHECK(e.family == NetFamily::V6);
}

TEST(etw_decode_rejects_short_buffers) {
  auto buf = payloadV4(1, 100, 80, 1234);
  NetEvent e;
  CHECK(gx::decodeNetEvent(10, buf.data(), 20, &e) == gx::DecodeResult::Malformed);
  auto buf6 = payloadV6(1, 100, 80, 1234);
  CHECK(gx::decodeNetEvent(26, buf6.data(), 40, &e) == gx::DecodeResult::Malformed);
}

TEST(etw_decode_marks_zero_byte_transfers_as_skipped_not_failed) {
  auto buf = payloadV4(1, 0, 80, 1234);
  NetEvent e;
  CHECK(gx::decodeNetEvent(10, buf.data(), buf.size(), &e) == gx::DecodeResult::Empty);
}
