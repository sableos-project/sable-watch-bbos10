// Host tests for the engine's C API. CHECK works in every build type;
// assert() would compile to nothing in the Release build CI uses.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "sable_engine.h"
#include "sqlite3.h"

#define CHECK(cond)                                                           \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      std::exit(1);                                                           \
    }                                                                         \
  } while (0)

namespace {

typedef std::vector<uint8_t> Bytes;

struct Vector {
  int type;
  std::string payload;
  Bytes frame;
};

struct Context {
  sable_engine_t* engine = nullptr;
  std::vector<Bytes> tx;
  sable_transport_t tx_via = SABLE_TRANSPORT_NONE;
  std::vector<std::pair<int, std::string>> rx;
  bool drop_wifi_on_tx = false;
};

void onTx(sable_transport_t via, const uint8_t* data, uint32_t len, void* user_data) {
  auto* ctx = static_cast<Context*>(user_data);
  ctx->tx_via = via;
  ctx->tx.emplace_back(data, data + len);
  // What QTcpSocket does when a write finds the peer gone.
  if (ctx->drop_wifi_on_tx) sable_engine_set_wifi_state(ctx->engine, false, "192.168.43.1");
}

void onPacket(sable_msg_type_t type, const uint8_t* payload, uint32_t len, sable_transport_t, void* user_data) {
  auto* ctx = static_cast<Context*>(user_data);
  ctx->rx.emplace_back(type, std::string(reinterpret_cast<const char*>(payload), len));
}

std::map<std::string, Vector> loadVectors() {
  std::map<std::string, Vector> out;
  std::ifstream file(SABLE_VECTORS);
  std::string line;
  while (std::getline(file, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream in(line);
    std::string name, type, payload, hex;
    std::getline(in, name, '\t');
    std::getline(in, type, '\t');
    std::getline(in, payload, '\t');
    std::getline(in, hex, '\t');
    Vector v;
    v.type = std::atoi(type.c_str());
    v.payload = payload;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
      v.frame.push_back(static_cast<uint8_t>(std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16)));
    }
    out[name] = v;
  }
  return out;
}

Bytes join(const std::vector<Bytes>& parts) {
  Bytes all;
  for (const Bytes& p : parts) all.insert(all.end(), p.begin(), p.end());
  return all;
}

void open(Context& ctx) {
  ctx.engine = sable_engine_create(":memory:");
  CHECK(ctx.engine != nullptr);
  sable_engine_set_callbacks(ctx.engine, onPacket, onTx, &ctx);
}

void testVectorsDecode(const std::map<std::string, Vector>& vectors) {
  CHECK(vectors.size() == 6);
  const sable_transport_t links[] = {SABLE_TRANSPORT_BLE, SABLE_TRANSPORT_SPP, SABLE_TRANSPORT_WIFI};
  for (sable_transport_t via : links) {
    Context ctx;
    open(ctx);
    // Noise first, then every frame one byte at a time.
    const uint8_t noise[] = {0x00, 0x53, 0x53};
    sable_engine_feed_rx(ctx.engine, via, noise, sizeof(noise));
    for (const auto& v : vectors) {
      for (uint8_t byte : v.second.frame) sable_engine_feed_rx(ctx.engine, via, &byte, 1);
    }
    CHECK(ctx.rx.size() == vectors.size());
    size_t i = 0;
    for (const auto& v : vectors) {
      CHECK(ctx.rx[i].first == v.second.type);
      CHECK(ctx.rx[i].second == v.second.payload);
      ++i;
    }
    sable_engine_destroy(ctx.engine);
  }
}

void testSend(const std::map<std::string, Vector>& vectors) {
  Context ctx;
  open(ctx);
  auto notify = [&ctx]() {
    ctx.tx.clear();
    return sable_engine_send_notification(ctx.engine, "sys.pim.messages", "Alice", "Hello \"BB10\"", 1766380000);
  };
  const Bytes& expected = vectors.at("notification").frame;

  CHECK(!notify());  // no link yet

  sable_engine_set_ble_state(ctx.engine, true, 23);
  CHECK(notify());
  CHECK(ctx.tx_via == SABLE_TRANSPORT_BLE);
  for (const Bytes& chunk : ctx.tx) CHECK(chunk.size() <= 20);
  CHECK(join(ctx.tx) == expected);

  sable_engine_set_spp_state(ctx.engine, true);
  CHECK(notify());
  CHECK(ctx.tx_via == SABLE_TRANSPORT_SPP);
  CHECK(ctx.tx.size() == 1 && ctx.tx[0] == expected);

  // No address to offer, then an offer over the best Bluetooth link.
  CHECK(!sable_engine_trigger_wifi_handoff(ctx.engine));
  sable_engine_set_wifi_state(ctx.engine, true, "192.168.43.1");
  ctx.tx.clear();
  CHECK(sable_engine_trigger_wifi_handoff(ctx.engine));
  CHECK(ctx.tx_via == SABLE_TRANSPORT_SPP);
  CHECK(join(ctx.tx) == vectors.at("wifi_handoff").frame);

  // The peer vanishes during a write: must not deadlock, next send falls back.
  ctx.drop_wifi_on_tx = true;
  CHECK(notify());
  CHECK(ctx.tx_via == SABLE_TRANSPORT_WIFI);
  ctx.drop_wifi_on_tx = false;
  CHECK(notify());
  CHECK(ctx.tx_via == SABLE_TRANSPORT_SPP);

  CHECK(sable_engine_set_app_filter(ctx.engine, "sys.pim.messages", false));
  CHECK(!sable_engine_is_app_allowed(ctx.engine, "sys.pim.messages"));
  CHECK(!notify());
  sable_engine_destroy(ctx.engine);
}

void testWatchConfig() {
  Context ctx;
  open(ctx);
  auto configure = [&ctx](const char* city, const char* event) {
    ctx.tx.clear();
    return sable_engine_send_watch_config(ctx.engine, city, "Europe/London", nullptr, nullptr, nullptr, nullptr, event,
                                          1766380000);
  };
  CHECK(!configure("London", "Lunch"));  // no link yet
  sable_engine_set_spp_state(ctx.engine, true);
  CHECK(configure("London", "Lunch"));
  CHECK(ctx.tx.size() == 1 && ctx.tx[0][2] == SABLE_MSG_WATCH_CONFIG);
  const std::string payload(ctx.tx[0].begin() + 11, ctx.tx[0].end());
  CHECK(payload ==
        "{\"cities\":[{\"name\":\"London\",\"tz\":\"Europe/London\"},{\"name\":\"\",\"tz\":\"\"},"
        "{\"name\":\"\",\"tz\":\"\"}],\"agenda\":{\"title\":\"Lunch\",\"start\":1766380000}}");
  CHECK(configure(nullptr, nullptr));
  sable_engine_destroy(ctx.engine);
}

// The app calls these with whatever it has, also when the database would not open.
void testMissingArguments() {
  sable_health_latest_t latest;
  sable_day_t day;
  CHECK(sable_engine_create(nullptr) == nullptr);
  CHECK(sable_engine_create("/no/such/folder/health.db") == nullptr);
  CHECK(!sable_engine_get_latest(nullptr, &latest));
  CHECK(!sable_engine_get_days(nullptr, &day, 1));
  CHECK(!sable_engine_send_notification(nullptr, "app", "title", "body", 0));
  CHECK(!sable_engine_send_watch_config(nullptr, "", "", "", "", "", "", "", 0));
  CHECK(!sable_engine_trigger_wifi_handoff(nullptr));

  Context ctx;
  open(ctx);
  sable_engine_set_spp_state(ctx.engine, true);
  CHECK(!sable_engine_get_latest(ctx.engine, nullptr));
  CHECK(!sable_engine_get_days(ctx.engine, nullptr, 1));
  CHECK(!sable_engine_send_notification(ctx.engine, nullptr, "title", "body", 0));
  CHECK(sable_engine_send_notification(ctx.engine, "app", nullptr, nullptr, 0));
  sable_engine_destroy(ctx.engine);
}

void testDiscovery(const std::map<std::string, Vector>& vectors) {
  uint8_t out[256];
  const Bytes& probe = vectors.at("probe").frame;
  const uint32_t len = sable_discovery_reply(probe.data(), probe.size(), "192.168.43.1", out, sizeof(out));
  CHECK(Bytes(out, out + len) == vectors.at("wifi_handoff").frame);
  CHECK(sable_discovery_reply(probe.data(), probe.size(), "192.168.43.1", out, 8) == 0);
  CHECK(sable_discovery_reply(probe.data(), probe.size() - 1, "192.168.43.1", out, sizeof(out)) == 0);
  const Bytes& other = vectors.at("quick_reply").frame;
  CHECK(sable_discovery_reply(other.data(), other.size(), "192.168.43.1", out, sizeof(out)) == 0);
}

// The sample the watch really sends must reach the store.
void testHealth(const std::map<std::string, Vector>& vectors) {
  Context ctx;
  open(ctx);
  const Bytes& frame = vectors.at("health").frame;
  sable_engine_feed_rx(ctx.engine, SABLE_TRANSPORT_WIFI, frame.data(), frame.size());
  const Bytes& heart_rates = vectors.at("heart_rates").frame;
  sable_engine_feed_rx(ctx.engine, SABLE_TRANSPORT_WIFI, heart_rates.data(), heart_rates.size());
  char* json = sable_engine_export_health_json(ctx.engine, 10);
  CHECK(json != nullptr);
  // Newest first. What the watch did not send stays unknown.
  CHECK(std::string(json) ==
        "[{\"ts\":1766380000,\"steps\":4520,\"hr\":0,\"sleep\":0,\"bat\":88,\"dist\":3210,\"cal\":1480,\"floors\":7,"
        "\"chg\":1},"
        "{\"ts\":1766379940,\"steps\":0,\"hr\":74,\"sleep\":0,\"bat\":-1,\"dist\":-1,\"cal\":-1,\"floors\":-1,\"chg\":-"
        "1},"
        "{\"ts\":1766379400,\"steps\":0,\"hr\":71,\"sleep\":0,\"bat\":-1,\"dist\":-1,\"cal\":-1,\"floors\":-1,\"chg\":-"
        "1}]");
  sable_free_string(json);

  sable_health_latest_t latest;
  CHECK(sable_engine_get_latest(ctx.engine, &latest));
  CHECK(latest.timestamp_sec == 1766380000);
  CHECK(latest.watch_battery_pct == 88);
  CHECK(latest.watch_charging == 1);
  sable_engine_destroy(ctx.engine);
}

void feedHealth(sable_engine_t* engine, const std::string& json) {
  // Frames come from the vectors above; build others with the same header.
  Bytes frame = {0x53, 0x42, SABLE_MSG_HEALTH_BATCH};
  uint32_t crc = 0xFFFFFFFFu;
  for (char c : json) {
    crc ^= static_cast<uint8_t>(c);
    for (int i = 0; i < 8; ++i) crc = (crc & 1u) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
  }
  for (uint32_t value : {static_cast<uint32_t>(json.size()), ~crc}) {
    for (int shift = 24; shift >= 0; shift -= 8) frame.push_back(static_cast<uint8_t>(value >> shift));
  }
  frame.insert(frame.end(), json.begin(), json.end());
  sable_engine_feed_rx(engine, SABLE_TRANSPORT_SPP, frame.data(), frame.size());
}

std::string sampleAt(int64_t ts, const std::string& fields) {
  return "[{\"ts\":" + std::to_string(ts) + "," + fields + "}]";
}

void testDays() {
  Context ctx;
  open(ctx);
  sable_health_latest_t latest;
  CHECK(sable_engine_get_latest(ctx.engine, &latest));
  CHECK(latest.timestamp_sec == 0 && latest.heart_rate_bpm == 0 && latest.watch_battery_pct == -1);

  sable_day_t days[7];
  CHECK(!sable_engine_get_days(ctx.engine, days, 0));
  CHECK(sable_engine_get_days(ctx.engine, days, 7));
  for (int i = 0; i < 7; ++i) {
    CHECK(!days[i].has_data);
    // 23 to 25 hours, whatever the clock change.
    if (i > 0) CHECK(days[i].start_sec - days[i - 1].start_sec >= 23 * 3600);
    if (i > 0) CHECK(days[i].start_sec - days[i - 1].start_sec <= 25 * 3600);
  }
  const int64_t today = days[6].start_sec;
  const int64_t yesterday = days[5].start_sec;

  // The last second of yesterday and the first of today are different days.
  feedHealth(ctx.engine, sampleAt(yesterday, "\"steps\":100,\"hr\":60,\"bat\":50"));
  feedHealth(ctx.engine, sampleAt(today - 1, "\"steps\":9000,\"hr\":0,\"dist\":7100,\"cal\":2310,\"floors\":11"));
  feedHealth(ctx.engine, sampleAt(today, "\"steps\":9000,\"hr\":58"));
  feedHealth(ctx.engine, sampleAt(today + 1, "\"steps\":20,\"hr\":121,\"dist\":15"));
  // No heart rate measured: must not count as zero. Nor may zero steps, which
  // a watch app that has just started sends.
  feedHealth(ctx.engine, sampleAt(today + 2, "\"steps\":0,\"hr\":0,\"chg\":0"));

  // Ignored: no time, and a batch cut short.
  feedHealth(ctx.engine, "[{\"steps\":99999}]");
  feedHealth(ctx.engine, "[{\"ts\":");

  CHECK(sable_engine_get_days(ctx.engine, days, 7));
  CHECK(!days[4].has_data);
  CHECK(days[5].has_data && days[5].steps == 9000 && days[5].distance_m == 7100);
  CHECK(days[5].calories_kcal == 2310 && days[5].floors == 11);
  CHECK(days[5].hr_min == 60 && days[5].hr_max == 60);
  CHECK(days[6].steps == 20 && days[6].distance_m == 15);
  CHECK(days[6].calories_kcal == -1);  // not reported today
  CHECK(days[6].hr_min == 58 && days[6].hr_avg == 90 && days[6].hr_max == 121);

  // A heart rate newer than the totals says nothing about charging.
  feedHealth(ctx.engine, sampleAt(today + 3, "\"hr\":80"));
  CHECK(sable_engine_get_latest(ctx.engine, &latest));
  CHECK(latest.watch_charging == 0 && latest.heart_rate_bpm == 80);
  // One that arrives late counts for its own day.
  feedHealth(ctx.engine, sampleAt(yesterday + 60, "\"hr\":140"));
  CHECK(sable_engine_get_latest(ctx.engine, &latest));
  CHECK(latest.heart_rate_bpm == 80);
  CHECK(sable_engine_get_days(ctx.engine, days, 7));
  CHECK(days[5].hr_max == 140 && days[5].steps == 9000);
  CHECK(days[6].hr_max == 121);
  CHECK(latest.timestamp_sec == today + 3);
  CHECK(latest.heart_rate_bpm == 80 && latest.heart_rate_sec == today + 3);
  CHECK(latest.watch_battery_pct == 50 && latest.watch_charging == 0);
  sable_engine_destroy(ctx.engine);
}

// A database made by 0.2.x keeps its readings.
void testMigration() {
  const char* path = "test_migration.db";
  std::remove(path);
  sqlite3* db = nullptr;
  CHECK(sqlite3_open(path, &db) == SQLITE_OK);
  CHECK(sqlite3_exec(db,
                     "CREATE TABLE health_samples (id INTEGER PRIMARY KEY AUTOINCREMENT, timestamp_sec INTEGER NOT "
                     "NULL UNIQUE, steps INTEGER NOT NULL DEFAULT 0, heart_rate_bpm INTEGER NOT NULL DEFAULT 0, "
                     "sleep_minutes INTEGER NOT NULL DEFAULT 0, watch_battery_pct INTEGER NOT NULL DEFAULT -1);"
                     "INSERT INTO health_samples (timestamp_sec, steps) VALUES (strftime('%s','now'), 1234);",
                     nullptr, nullptr, nullptr) == SQLITE_OK);
  sqlite3_close(db);
  for (int opened = 0; opened < 2; ++opened) {  // the second time there is nothing to add
    sable_engine_t* engine = sable_engine_create(path);
    CHECK(engine != nullptr);
    sable_day_t day;
    CHECK(sable_engine_get_days(engine, &day, 1));
    CHECK(day.steps == 1234 && day.distance_m == -1);
    sable_engine_destroy(engine);
  }
  std::remove(path);
}

}  // namespace

int main() {
  const std::map<std::string, Vector> vectors = loadVectors();
  testVectorsDecode(vectors);
  testSend(vectors);
  testWatchConfig();
  testMissingArguments();
  testDiscovery(vectors);
  testHealth(vectors);
  testDays();
  testMigration();
  std::printf("engine tests passed\n");
  return 0;
}
