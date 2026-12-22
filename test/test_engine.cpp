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
  CHECK(vectors.size() == 5);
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
  char* json = sable_engine_export_health_json(ctx.engine, 10);
  CHECK(json != nullptr);
  CHECK(vectors.at("health").payload == json);
  sable_free_string(json);

  // Today's totals: the highest step count and the latest heart rate.
  sable_health_summary_t summary;
  std::memset(&summary, 0, sizeof(summary));
  CHECK(sable_engine_get_today_summary(ctx.engine, &summary));
  CHECK(summary.watch_battery_pct == 88);
  sable_engine_destroy(ctx.engine);
}

}  // namespace

int main() {
  const std::map<std::string, Vector> vectors = loadVectors();
  testVectorsDecode(vectors);
  testSend(vectors);
  testDiscovery(vectors);
  testHealth(vectors);
  std::printf("engine tests passed\n");
  return 0;
}
