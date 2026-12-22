#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "sable_engine.h"

namespace sable {

constexpr uint16_t kPacketMagic = 0x5342;  // "SB"

struct ByteSpan {
  const uint8_t* data_ = nullptr;
  size_t size_ = 0;

  ByteSpan() = default;
  ByteSpan(const uint8_t* d, size_t s) : data_(d), size_(s) {}
  ByteSpan(const std::vector<uint8_t>& v) : data_(v.data()), size_(v.size()) {}

  const uint8_t* data() const { return data_; }
  size_t size() const { return size_; }
  const uint8_t* begin() const { return data_; }
  const uint8_t* end() const { return data_ + size_; }
};

// Larger frames are rejected; same limit as SableProtocol.kt.
constexpr uint32_t kMaxPayloadBytes = 1024u * 1024u;

#pragma pack(push, 1)
struct WireHeader {
  uint16_t magic;        // Big-endian 0x5342
  uint8_t type;          // sable_msg_type_t
  uint32_t payload_len;  // Big-endian byte length
  uint32_t crc32;        // Big-endian CRC32 of payload
};
#pragma pack(pop)

static_assert(sizeof(WireHeader) == 11, "WireHeader must be 11 bytes");

struct DecodedPacket {
  sable_msg_type_t type;
  std::vector<uint8_t> payload;
};

uint32_t computeCrc32(ByteSpan data);

std::vector<uint8_t> encodeFrame(sable_msg_type_t type, ByteSpan payload);

std::vector<std::vector<uint8_t>> chunkForBle(ByteSpan frame, uint16_t att_mtu);

class StreamParser {
 public:
  void push(ByteSpan bytes);
  std::vector<DecodedPacket> drain();
  void clear();

 private:
  std::vector<uint8_t> buffer_;
};

std::string escapeJson(const std::string& input);
std::string buildNotificationJson(const std::string& app_id, const std::string& title, const std::string& body,
                                  int64_t timestamp_sec);
std::string buildWatchConfigJson(const std::string& city1, const std::string& tz1, const std::string& city2,
                                 const std::string& tz2, const std::string& city3, const std::string& tz3,
                                 const std::string& next_event_title, int64_t next_event_start_sec);
std::string buildWifiHandoffJson(const std::string& ip, uint16_t port);

}  // namespace sable
