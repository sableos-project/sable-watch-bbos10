#include "sable_engine.h"

#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "health_store.hpp"
#include "protocol.hpp"
#include "sync_scheduler.hpp"

struct sable_engine {
  std::mutex mtx;
  sable::HealthStore store;
  sable::SyncScheduler scheduler;
  sable::StreamParser ble_parser;
  sable::StreamParser wifi_parser;
  sable::StreamParser spp_parser;

  sable_packet_cb on_packet = nullptr;
  sable_tx_cb on_tx = nullptr;
  void* user_data = nullptr;

  explicit sable_engine(const std::string& db_path) : store(db_path) {}

  sable::StreamParser& parserFor(sable_transport_t via) {
    if (via == SABLE_TRANSPORT_WIFI) return wifi_parser;
    if (via == SABLE_TRANSPORT_SPP) return spp_parser;
    return ble_parser;
  }
};

namespace {

// A frame ready to send, built under the engine lock and sent after it is
// released: writing to a dead socket makes Qt report the disconnect at once,
// which calls back into the engine.
struct Outgoing {
  sable_tx_cb cb = nullptr;
  void* user_data = nullptr;
  sable_transport_t via = SABLE_TRANSPORT_NONE;
  std::vector<std::vector<uint8_t>> writes;

  bool send() const {
    if (!cb || writes.empty()) return false;
    for (const auto& bytes : writes) {
      cb(via, bytes.data(), static_cast<uint32_t>(bytes.size()), user_data);
    }
    return true;
  }
};

std::vector<uint8_t> encodeJson(sable_msg_type_t type, const std::string& json) {
  return sable::encodeFrame(type, sable::ByteSpan(reinterpret_cast<const uint8_t*>(json.data()), json.size()));
}

// Call with the engine locked.
Outgoing prepare(const sable_engine_t& engine, sable_transport_t via, sable_msg_type_t type, const std::string& json) {
  Outgoing out;
  if (via == SABLE_TRANSPORT_NONE) return out;
  out.cb = engine.on_tx;
  out.user_data = engine.user_data;
  out.via = via;
  std::vector<uint8_t> frame = encodeJson(type, json);
  if (via == SABLE_TRANSPORT_BLE) {
    out.writes = sable::chunkForBle(frame, engine.scheduler.attMtu());
  } else {
    out.writes.push_back(std::move(frame));
  }
  return out;
}

}  // namespace

extern "C" {

sable_engine_t* sable_engine_create(const char* sqlite_db_path) {
  if (!sqlite_db_path) return nullptr;
  auto* eng = new sable_engine(sqlite_db_path);
  if (!eng->store.isOpen()) {
    delete eng;
    return nullptr;
  }
  return eng;
}

void sable_engine_destroy(sable_engine_t* engine) { delete engine; }

void sable_engine_set_callbacks(sable_engine_t* engine, sable_packet_cb on_packet, sable_tx_cb on_tx, void* user_data) {
  if (!engine) return;
  std::lock_guard<std::mutex> lock(engine->mtx);
  engine->on_packet = on_packet;
  engine->on_tx = on_tx;
  engine->user_data = user_data;
}

void sable_engine_set_ble_state(sable_engine_t* engine, bool connected, uint16_t att_mtu) {
  if (!engine) return;
  std::lock_guard<std::mutex> lock(engine->mtx);
  engine->scheduler.setBleState(connected, att_mtu);
  if (!connected) {
    engine->ble_parser.clear();
  }
}

void sable_engine_set_spp_state(sable_engine_t* engine, bool connected) {
  if (!engine) return;
  std::lock_guard<std::mutex> lock(engine->mtx);
  engine->scheduler.setSppState(connected);
  if (!connected) {
    engine->spp_parser.clear();
  }
}

void sable_engine_set_wifi_state(sable_engine_t* engine, bool tcp_client_connected, const char* local_ip) {
  if (!engine) return;
  std::lock_guard<std::mutex> lock(engine->mtx);
  engine->scheduler.setWifiState(tcp_client_connected, local_ip ? local_ip : "");
  if (!tcp_client_connected) {
    engine->wifi_parser.clear();
  }
}

void sable_engine_feed_rx(sable_engine_t* engine, sable_transport_t via, const uint8_t* data, size_t len) {
  if (!engine || !data || len == 0 || via == SABLE_TRANSPORT_NONE) return;

  std::vector<sable::DecodedPacket> decoded;
  sable_packet_cb cb = nullptr;
  void* ud = nullptr;

  {
    std::lock_guard<std::mutex> lock(engine->mtx);
    sable::StreamParser& parser = engine->parserFor(via);
    parser.push(sable::ByteSpan(data, len));
    decoded = parser.drain();

    for (const auto& pkt : decoded) {
      if (pkt.type == SABLE_MSG_HEALTH_BATCH && !pkt.payload.empty()) {
        std::string json(reinterpret_cast<const char*>(pkt.payload.data()), pkt.payload.size());
        engine->store.ingestHealthBatchJson(json);
      }
    }
    cb = engine->on_packet;
    ud = engine->user_data;
  }

  if (cb) {
    for (const auto& pkt : decoded) {
      cb(pkt.type, pkt.payload.data(), static_cast<uint32_t>(pkt.payload.size()), via, ud);
    }
  }
}

bool sable_engine_send_notification(sable_engine_t* engine, const char* app_id, const char* title, const char* body,
                                    int64_t timestamp_sec) {
  if (!engine || !app_id) return false;
  Outgoing out;
  {
    std::lock_guard<std::mutex> lock(engine->mtx);

    if (!engine->store.isAppAllowed(app_id)) {
      return false;  // Filtered out by user preferences
    }

    const sable_transport_t target = engine->scheduler.selectBestTransport();
    if (target == SABLE_TRANSPORT_NONE) return false;

    const std::string json = sable::buildNotificationJson(app_id, title ? title : "", body ? body : "", timestamp_sec);
    out = prepare(*engine, target, SABLE_MSG_NOTIFICATION, json);
  }
  return out.send();
}

bool sable_engine_send_watch_config(sable_engine_t* engine, const char* city1, const char* tz1, const char* city2,
                                    const char* tz2, const char* city3, const char* tz3, const char* next_event_title,
                                    int64_t next_event_start_sec) {
  if (!engine) return false;
  Outgoing out;
  {
    std::lock_guard<std::mutex> lock(engine->mtx);

    const sable_transport_t target = engine->scheduler.selectBestTransport();
    if (target == SABLE_TRANSPORT_NONE) return false;

    const std::string json = sable::buildWatchConfigJson(
        city1 ? city1 : "", tz1 ? tz1 : "", city2 ? city2 : "", tz2 ? tz2 : "", city3 ? city3 : "", tz3 ? tz3 : "",
        next_event_title ? next_event_title : "", next_event_start_sec);
    out = prepare(*engine, target, SABLE_MSG_WATCH_CONFIG, json);
  }
  return out.send();
}

bool sable_engine_trigger_wifi_handoff(sable_engine_t* engine) {
  if (!engine) return false;
  Outgoing out;
  {
    std::lock_guard<std::mutex> lock(engine->mtx);

    if (!engine->scheduler.canOfferWifiHandoff()) {
      return false;
    }
    const std::string json = sable::buildWifiHandoffJson(engine->scheduler.localIp(), SABLE_TCP_SYNC_PORT);
    out = prepare(*engine, engine->scheduler.selectBluetoothTransport(), SABLE_MSG_WIFI_HANDOFF, json);
  }
  return out.send();
}

uint32_t sable_discovery_reply(const uint8_t* datagram, size_t datagram_len, const char* local_ip, uint8_t* out,
                               uint32_t out_size) {
  if (!datagram || !out || datagram_len > 64) return 0;
  sable::StreamParser parser;
  parser.push(sable::ByteSpan(datagram, datagram_len));
  const std::vector<sable::DecodedPacket> packets = parser.drain();
  if (packets.size() != 1 || packets[0].type != SABLE_MSG_PING) return 0;

  const std::vector<uint8_t> reply =
      encodeJson(SABLE_MSG_WIFI_HANDOFF, sable::buildWifiHandoffJson(local_ip ? local_ip : "", SABLE_TCP_SYNC_PORT));
  if (reply.size() > out_size) return 0;
  std::memcpy(out, reply.data(), reply.size());
  return static_cast<uint32_t>(reply.size());
}

bool sable_engine_get_latest(sable_engine_t* engine, sable_health_latest_t* out_latest) {
  if (!engine || !out_latest) return false;
  std::lock_guard<std::mutex> lock(engine->mtx);
  return engine->store.getLatest(*out_latest);
}

bool sable_engine_get_days(sable_engine_t* engine, sable_day_t* out_days, int count) {
  if (!engine || !out_days || count < 1) return false;
  std::lock_guard<std::mutex> lock(engine->mtx);
  return engine->store.getDays(out_days, count);
}

char* sable_engine_export_health_json(sable_engine_t* engine, int limit) {
  if (!engine) return nullptr;
  std::lock_guard<std::mutex> lock(engine->mtx);
  const std::string json = engine->store.exportRecentJson(limit);
  char* copy = static_cast<char*>(std::malloc(json.size() + 1));
  if (copy) {
    std::memcpy(copy, json.c_str(), json.size() + 1);
  }
  return copy;
}

void sable_free_string(char* str) { std::free(str); }

bool sable_engine_set_app_filter(sable_engine_t* engine, const char* app_id, bool enabled) {
  if (!engine || !app_id) return false;
  std::lock_guard<std::mutex> lock(engine->mtx);
  return engine->store.setAppFilter(app_id, enabled);
}

bool sable_engine_is_app_allowed(sable_engine_t* engine, const char* app_id) {
  if (!engine || !app_id) return true;
  std::lock_guard<std::mutex> lock(engine->mtx);
  return engine->store.isAppAllowed(app_id);
}

}  // extern "C"
