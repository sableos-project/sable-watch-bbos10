#include "health_store.hpp"

#include <sqlite3.h>

#include <cstdio>
#include <ctime>

namespace sable {

namespace {

// Extracts integer field value from simple flat/array JSON objects
bool extractIntField(const std::string& obj, const std::string& key, int64_t& out_val) {
  const std::string needle = "\"" + key + "\"";
  size_t pos = obj.find(needle);
  if (pos == std::string::npos) return false;
  pos = obj.find(':', pos + needle.size());
  if (pos == std::string::npos) return false;
  ++pos;
  while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t' || obj[pos] == '\n')) {
    ++pos;
  }
  if (pos >= obj.size()) return false;
  bool neg = false;
  if (obj[pos] == '-') {
    neg = true;
    ++pos;
  } else if (obj[pos] == '+') {
    ++pos;
  }
  if (pos >= obj.size() || obj[pos] < '0' || obj[pos] > '9') return false;
  int64_t val = 0;
  while (pos < obj.size() && obj[pos] >= '0' && obj[pos] <= '9') {
    val = val * 10 + (obj[pos] - '0');
    ++pos;
  }
  out_val = neg ? -val : val;
  return true;
}

}  // namespace

HealthStore::HealthStore(const std::string& db_path) {
  if (sqlite3_open(db_path.c_str(), &db_) != SQLITE_OK) {
    if (db_) {
      sqlite3_close(db_);
      db_ = nullptr;
    }
    return;
  }
  // The service writes while the UI process reads the same file.
  sqlite3_busy_timeout(db_, 2000);
  sqlite3_exec(db_, "PRAGMA journal_mode=WAL;", nullptr, nullptr, nullptr);
  sqlite3_exec(db_, "PRAGMA synchronous=NORMAL;", nullptr, nullptr, nullptr);
  if (!initSchema()) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

HealthStore::~HealthStore() {
  if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

bool HealthStore::initSchema() {
  const char* kSchemaSql = R"SQL(
        CREATE TABLE IF NOT EXISTS health_samples (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            timestamp_sec INTEGER NOT NULL UNIQUE,
            steps INTEGER NOT NULL DEFAULT 0,
            heart_rate_bpm INTEGER NOT NULL DEFAULT 0,
            sleep_minutes INTEGER NOT NULL DEFAULT 0,
            watch_battery_pct INTEGER NOT NULL DEFAULT -1
        );
        CREATE INDEX IF NOT EXISTS idx_health_ts ON health_samples(timestamp_sec DESC);

        CREATE TABLE IF NOT EXISTS app_filters (
            app_id TEXT PRIMARY KEY,
            enabled INTEGER NOT NULL DEFAULT 1
        );
    )SQL";

  return sqlite3_exec(db_, kSchemaSql, nullptr, nullptr, nullptr) == SQLITE_OK;
}

bool HealthStore::insertSample(int64_t timestamp_sec, int32_t steps, int32_t heart_rate_bpm, int32_t sleep_minutes,
                               int32_t watch_battery_pct) {
  if (!db_) return false;

  const char* kSql = R"SQL(
        INSERT INTO health_samples (timestamp_sec, steps, heart_rate_bpm, sleep_minutes, watch_battery_pct)
        VALUES (?1, ?2, ?3, ?4, ?5)
        ON CONFLICT(timestamp_sec) DO UPDATE SET
            steps = MAX(steps, excluded.steps),
            heart_rate_bpm = CASE WHEN excluded.heart_rate_bpm > 0 THEN excluded.heart_rate_bpm ELSE heart_rate_bpm END,
            sleep_minutes = MAX(sleep_minutes, excluded.sleep_minutes),
            watch_battery_pct = CASE WHEN excluded.watch_battery_pct >= 0 THEN excluded.watch_battery_pct ELSE watch_battery_pct END;
    )SQL";

  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, kSql, -1, &stmt, nullptr) != SQLITE_OK) {
    return false;
  }

  sqlite3_bind_int64(stmt, 1, timestamp_sec);
  sqlite3_bind_int(stmt, 2, steps);
  sqlite3_bind_int(stmt, 3, heart_rate_bpm);
  sqlite3_bind_int(stmt, 4, sleep_minutes);
  sqlite3_bind_int(stmt, 5, watch_battery_pct);

  const bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
  sqlite3_finalize(stmt);
  return ok;
}

bool HealthStore::ingestHealthBatchJson(const std::string& json_payload) {
  if (!db_ || json_payload.empty()) return false;

  sqlite3_exec(db_, "BEGIN TRANSACTION;", nullptr, nullptr, nullptr);

  size_t pos = 0;
  int inserted = 0;
  while ((pos = json_payload.find('{', pos)) != std::string::npos) {
    const size_t end = json_payload.find('}', pos);
    if (end == std::string::npos) break;

    const std::string obj = json_payload.substr(pos, end - pos + 1);
    pos = end + 1;

    int64_t ts = 0;
    if (!extractIntField(obj, "ts", ts) || ts <= 0) {
      continue;
    }

    int64_t steps = 0, hr = 0, sleep_m = 0, bat = -1;
    extractIntField(obj, "steps", steps);
    extractIntField(obj, "hr", hr);
    extractIntField(obj, "sleep", sleep_m);
    extractIntField(obj, "bat", bat);

    if (insertSample(ts, static_cast<int32_t>(steps), static_cast<int32_t>(hr), static_cast<int32_t>(sleep_m),
                     static_cast<int32_t>(bat))) {
      ++inserted;
    }
  }

  sqlite3_exec(db_, "COMMIT;", nullptr, nullptr, nullptr);
  return inserted > 0;
}

bool HealthStore::getTodaySummary(sable_health_summary_t& out) const {
  if (!db_) return false;

  const std::time_t now = std::time(nullptr);
  std::tm local_tm{};
  localtime_r(&now, &local_tm);
  local_tm.tm_hour = 0;
  local_tm.tm_min = 0;
  local_tm.tm_sec = 0;
  const int64_t start_of_day = static_cast<int64_t>(std::mktime(&local_tm));

  const char* kSql = R"SQL(
        SELECT
            COALESCE(MAX(timestamp_sec), 0),
            COALESCE(MAX(steps), 0),
            COALESCE((SELECT heart_rate_bpm FROM health_samples WHERE timestamp_sec >= ?1 AND heart_rate_bpm > 0 ORDER BY timestamp_sec DESC LIMIT 1), 0),
            COALESCE(MAX(sleep_minutes), 0),
            COALESCE((SELECT watch_battery_pct FROM health_samples WHERE watch_battery_pct >= 0 ORDER BY timestamp_sec DESC LIMIT 1), -1)
        FROM health_samples
        WHERE timestamp_sec >= ?1;
    )SQL";

  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, kSql, -1, &stmt, nullptr) != SQLITE_OK) {
    return false;
  }

  sqlite3_bind_int64(stmt, 1, start_of_day);
  bool ok = false;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    out.timestamp_sec = sqlite3_column_int64(stmt, 0);
    out.steps = sqlite3_column_int(stmt, 1);
    out.heart_rate_bpm = sqlite3_column_int(stmt, 2);
    out.sleep_minutes = sqlite3_column_int(stmt, 3);
    out.watch_battery_pct = sqlite3_column_int(stmt, 4);
    ok = true;
  }
  sqlite3_finalize(stmt);
  return ok;
}

std::string HealthStore::exportRecentJson(int limit) const {
  if (!db_) return "[]";
  if (limit <= 0) limit = 50;

  const char* kSql = R"SQL(
        SELECT timestamp_sec, steps, heart_rate_bpm, sleep_minutes, watch_battery_pct
        FROM health_samples
        ORDER BY timestamp_sec DESC
        LIMIT ?1;
    )SQL";

  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, kSql, -1, &stmt, nullptr) != SQLITE_OK) {
    return "[]";
  }
  sqlite3_bind_int(stmt, 1, limit);

  std::string json = "[";
  bool first = true;
  char row_buf[192];

  while (sqlite3_step(stmt) == SQLITE_ROW) {
    if (!first) json += ",";
    first = false;
    std::snprintf(row_buf, sizeof(row_buf), "{\"ts\":%lld,\"steps\":%d,\"hr\":%d,\"sleep\":%d,\"bat\":%d}",
                  static_cast<long long>(sqlite3_column_int64(stmt, 0)), sqlite3_column_int(stmt, 1),
                  sqlite3_column_int(stmt, 2), sqlite3_column_int(stmt, 3), sqlite3_column_int(stmt, 4));
    json += row_buf;
  }
  sqlite3_finalize(stmt);
  json += "]";
  return json;
}

bool HealthStore::setAppFilter(const std::string& app_id, bool enabled) {
  if (!db_ || app_id.empty()) return false;
  const char* kSql = R"SQL(
        INSERT INTO app_filters (app_id, enabled) VALUES (?1, ?2)
        ON CONFLICT(app_id) DO UPDATE SET enabled = excluded.enabled;
    )SQL";
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, kSql, -1, &stmt, nullptr) != SQLITE_OK) return false;
  sqlite3_bind_text(stmt, 1, app_id.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int(stmt, 2, enabled ? 1 : 0);
  const bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
  sqlite3_finalize(stmt);
  return ok;
}

bool HealthStore::isAppAllowed(const std::string& app_id) const {
  if (!db_ || app_id.empty()) return true;
  const char* kSql = "SELECT enabled FROM app_filters WHERE app_id = ?1;";
  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, kSql, -1, &stmt, nullptr) != SQLITE_OK) return true;
  sqlite3_bind_text(stmt, 1, app_id.c_str(), -1, SQLITE_TRANSIENT);
  bool allowed = true;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    allowed = (sqlite3_column_int(stmt, 0) != 0);
  }
  sqlite3_finalize(stmt);
  return allowed;
}

}  // namespace sable
