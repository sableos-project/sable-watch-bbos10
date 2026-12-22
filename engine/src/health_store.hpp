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

  // Inserts a single sample directly
  bool insertSample(int64_t timestamp_sec, int32_t steps, int32_t heart_rate_bpm, int32_t sleep_minutes,
                    int32_t watch_battery_pct);

  bool getTodaySummary(sable_health_summary_t& out) const;
  std::string exportRecentJson(int limit) const;

  // Gadgetbridge-style per-app notification filter
  bool setAppFilter(const std::string& app_id, bool enabled);
  bool isAppAllowed(const std::string& app_id) const;

 private:
  sqlite3* db_ = nullptr;
  bool initSchema();
};

}  // namespace sable
