#include "protocol.hpp"

#include <algorithm>
#include <cstdio>

namespace sable {

namespace {

uint16_t readBe16(const uint8_t* p) { return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]); }

uint32_t readBe32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

void writeBe16(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>((v >> 8) & 0xFF);
  p[1] = static_cast<uint8_t>(v & 0xFF);
}

void writeBe32(uint8_t* p, uint32_t v) {
  p[0] = static_cast<uint8_t>((v >> 24) & 0xFF);
  p[1] = static_cast<uint8_t>((v >> 16) & 0xFF);
  p[2] = static_cast<uint8_t>((v >> 8) & 0xFF);
  p[3] = static_cast<uint8_t>(v & 0xFF);
}

}  // namespace

uint32_t computeCrc32(ByteSpan data) {
  uint32_t crc = 0xFFFFFFFFu;
  for (uint8_t byte : data) {
    crc ^= byte;
    for (int i = 0; i < 8; ++i) {
      const uint32_t mask = -(crc & 1u);
      crc = (crc >> 1) ^ (0xEDB88320u & mask);
    }
  }
  return ~crc;
}

std::vector<uint8_t> encodeFrame(sable_msg_type_t type, ByteSpan payload) {
  const uint32_t len = static_cast<uint32_t>(payload.size());
  const uint32_t crc = computeCrc32(payload);

  std::vector<uint8_t> out(sizeof(WireHeader) + len);
  writeBe16(out.data(), kPacketMagic);
  out[2] = static_cast<uint8_t>(type);
  writeBe32(out.data() + 3, len);
  writeBe32(out.data() + 7, crc);

  if (len > 0) {
    std::copy(payload.begin(), payload.end(), out.begin() + sizeof(WireHeader));
  }
  return out;
}

std::vector<std::vector<uint8_t>> chunkForBle(ByteSpan frame, uint16_t att_mtu) {
  const size_t max_chunk = (att_mtu > 23) ? static_cast<size_t>(att_mtu - 3) : 20u;
  std::vector<std::vector<uint8_t>> chunks;
  chunks.reserve((frame.size() + max_chunk - 1) / max_chunk);

  for (size_t offset = 0; offset < frame.size(); offset += max_chunk) {
    const size_t count = std::min(max_chunk, frame.size() - offset);
    chunks.emplace_back(frame.begin() + offset, frame.begin() + offset + count);
  }
  return chunks;
}

void StreamParser::push(ByteSpan bytes) {
  buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
  // Prevent unbounded growth on corrupted streams (cap at 4 MB)
  constexpr size_t kMaxBufferBytes = 4u * 1024u * 1024u;
  if (buffer_.size() > kMaxBufferBytes) {
    buffer_.erase(buffer_.begin(), buffer_.end() - kMaxBufferBytes);
  }
}

std::vector<DecodedPacket> StreamParser::drain() {
  std::vector<DecodedPacket> packets;

  while (buffer_.size() >= sizeof(WireHeader)) {
    // Resynchronize to magic bytes 0x53 0x42 ("SB")
    if (readBe16(buffer_.data()) != kPacketMagic) {
      buffer_.erase(buffer_.begin());
      continue;
    }

    const uint8_t raw_type = buffer_[2];
    const uint32_t payload_len = readBe32(buffer_.data() + 3);
    const uint32_t expected_crc = readBe32(buffer_.data() + 7);

    if (payload_len > kMaxPayloadBytes) {
      buffer_.erase(buffer_.begin(), buffer_.begin() + 2);
      continue;
    }

    const size_t total_len = sizeof(WireHeader) + static_cast<size_t>(payload_len);
    if (buffer_.size() < total_len) {
      break;  // Wait for remaining bytes
    }

    ByteSpan payload_span(buffer_.data() + sizeof(WireHeader), payload_len);
    if (computeCrc32(payload_span) == expected_crc) {
      DecodedPacket pkt;
      pkt.type = static_cast<sable_msg_type_t>(raw_type);
      pkt.payload.assign(payload_span.begin(), payload_span.end());
      packets.push_back(std::move(pkt));
      buffer_.erase(buffer_.begin(), buffer_.begin() + total_len);
    } else {
      // CRC mismatch: advance past magic header to resync
      buffer_.erase(buffer_.begin(), buffer_.begin() + 2);
    }
  }

  return packets;
}

void StreamParser::clear() { buffer_.clear(); }

std::string escapeJson(const std::string& input) {
  std::string out;
  out.reserve(input.size() + 8);
  for (char c : input) {
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (static_cast<unsigned char>(c) >= 0x20) {
          out.push_back(c);
        }
        break;
    }
  }
  return out;
}

std::string buildNotificationJson(const std::string& app_id, const std::string& title, const std::string& body,
                                  int64_t timestamp_sec) {
  char ts_buf[32];
  std::snprintf(ts_buf, sizeof(ts_buf), "%lld", static_cast<long long>(timestamp_sec));
  return std::string("{\"app\":\"") + escapeJson(app_id) + "\",\"title\":\"" + escapeJson(title) + "\",\"body\":\"" +
         escapeJson(body) + "\",\"ts\":" + ts_buf + "}";
}

std::string buildWatchConfigJson(const std::string& city1, const std::string& tz1, const std::string& city2,
                                 const std::string& tz2, const std::string& city3, const std::string& tz3,
                                 const std::string& next_event_title, int64_t next_event_start_sec) {
  char ts_buf[32];
  std::snprintf(ts_buf, sizeof(ts_buf), "%lld", static_cast<long long>(next_event_start_sec));
  return std::string("{\"cities\":[") + "{\"name\":\"" + escapeJson(city1) + "\",\"tz\":\"" + escapeJson(tz1) + "\"}," +
         "{\"name\":\"" + escapeJson(city2) + "\",\"tz\":\"" + escapeJson(tz2) + "\"}," + "{\"name\":\"" +
         escapeJson(city3) + "\",\"tz\":\"" + escapeJson(tz3) + "\"}" + "],\"agenda\":{\"title\":\"" +
         escapeJson(next_event_title) + "\",\"start\":" + ts_buf + "}}";
}

std::string buildWifiHandoffJson(const std::string& ip, uint16_t port) {
  char port_buf[16];
  std::snprintf(port_buf, sizeof(port_buf), "%u", static_cast<unsigned int>(port));
  return std::string("{\"ip\":\"") + escapeJson(ip) + "\",\"port\":" + port_buf + "}";
}

}  // namespace sable
