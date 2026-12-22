#pragma once

#include <cstdint>
#include <string>

#include "sable_engine.h"

struct sqlite3;

namespace sable {

class HealthStore {
 public:
  explicit HealthStore(const std::string& db_path);
  ~HealthStore();

  HealthStore(const HealthStore&) = delete;
  HealthStore& operator=(const HealthStore&) = delete;

  bool isOpen() const { return db_ != nullptr; }

  // Ingests a HEALTH_BATCH JSON payload from the Galaxy Watch 7
  bool ingestHealthBatchJson(const std::string& json_payload);

  bool getLatest(sable_health_latest_t& out) const;
  bool getDays(sable_day_t* out, int count) const;
  std::string exportRecentJson(int limit) const;

  // Gadgetbridge-style per-app notification filter
  bool setAppFilter(const std::string& app_id, bool enabled);
  bool isAppAllowed(const std::string& app_id) const;

 private:
  // One reading as the watch sends it. The totals count from midnight.
  struct Sample {
    int64_t ts = 0;
    int64_t steps = 0;
    int64_t hr = 0;
    int64_t sleep = 0;
    int64_t bat = -1;
    int64_t dist = -1;
    int64_t cal = -1;
    int64_t floors = -1;
    int64_t chg = -1;
  };

  sqlite3* db_ = nullptr;
  bool initSchema();
  bool insertSample(const Sample& sample);
};

}  // namespace sable
