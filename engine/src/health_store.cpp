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

// Local midnight, days_ago days back. mktime() sorts out months and daylight
// saving, so a day may have 23 or 25 hours.
int64_t startOfDay(int days_ago) {
  const std::time_t now = std::time(nullptr);
  std::tm local{};
  localtime_r(&now, &local);
  local.tm_mday -= days_ago;
  local.tm_hour = 0;
  local.tm_min = 0;
  local.tm_sec = 0;
  local.tm_isdst = -1;
  return static_cast<int64_t>(std::mktime(&local));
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

  if (sqlite3_exec(db_, kSchemaSql, nullptr, nullptr, nullptr) != SQLITE_OK) return false;

  // Columns added in 0.3.0. A database that has them reports an error here,
  // as does the slower of the two processes; the SELECT below decides.
  for (const char* column : {"distance_m", "calories_kcal", "floors", "charging"}) {
    const std::string sql =
        std::string("ALTER TABLE health_samples ADD COLUMN ") + column + " INTEGER NOT NULL DEFAULT -1;";
    sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, nullptr);
  }
  return sqlite3_exec(db_, "SELECT distance_m, calories_kcal, floors, charging FROM health_samples LIMIT 1;", nullptr,
                      nullptr, nullptr) == SQLITE_OK;
}

bool HealthStore::insertSample(const Sample& sample) {
  const char* kSql = R"SQL(
        INSERT INTO health_samples (timestamp_sec, steps, heart_rate_bpm, sleep_minutes, watch_battery_pct,
                                    distance_m, calories_kcal, floors, charging)
        VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)
        ON CONFLICT(timestamp_sec) DO UPDATE SET
            steps = MAX(steps, excluded.steps),
            heart_rate_bpm = CASE WHEN excluded.heart_rate_bpm > 0 THEN excluded.heart_rate_bpm ELSE heart_rate_bpm END,
            sleep_minutes = MAX(sleep_minutes, excluded.sleep_minutes),
            watch_battery_pct = CASE WHEN excluded.watch_battery_pct >= 0 THEN excluded.watch_battery_pct ELSE watch_battery_pct END,
            distance_m = MAX(distance_m, excluded.distance_m),
            calories_kcal = MAX(calories_kcal, excluded.calories_kcal),
            floors = MAX(floors, excluded.floors),
            charging = CASE WHEN excluded.charging >= 0 THEN excluded.charging ELSE charging END;
    )SQL";

  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, kSql, -1, &stmt, nullptr) != SQLITE_OK) {
    return false;
  }
  int index = 0;
  for (const int64_t value : {sample.ts, sample.steps, sample.hr, sample.sleep, sample.bat, sample.dist, sample.cal,
                              sample.floors, sample.chg}) {
    sqlite3_bind_int64(stmt, ++index, value);
  }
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

    Sample sample;
    if (!extractIntField(obj, "ts", sample.ts) || sample.ts <= 0) {
      continue;
    }
    extractIntField(obj, "steps", sample.steps);
    extractIntField(obj, "hr", sample.hr);
    extractIntField(obj, "sleep", sample.sleep);
    extractIntField(obj, "bat", sample.bat);
    extractIntField(obj, "dist", sample.dist);
    extractIntField(obj, "cal", sample.cal);
    extractIntField(obj, "floors", sample.floors);
    extractIntField(obj, "chg", sample.chg);

    if (insertSample(sample)) {
      ++inserted;
    }
  }

  sqlite3_exec(db_, "COMMIT;", nullptr, nullptr, nullptr);
  return inserted > 0;
}

bool HealthStore::getLatest(sable_health_latest_t& out) const {
  if (!db_) return false;

  const char* kSql = R"SQL(
        SELECT
            COALESCE((SELECT MAX(timestamp_sec) FROM health_samples), 0),
            COALESCE(hr.heart_rate_bpm, 0),
            COALESCE(hr.timestamp_sec, 0),
            COALESCE((SELECT watch_battery_pct FROM health_samples WHERE watch_battery_pct >= 0 ORDER BY timestamp_sec DESC LIMIT 1), -1),
            COALESCE((SELECT charging FROM health_samples WHERE charging >= 0 ORDER BY timestamp_sec DESC LIMIT 1), -1)
        FROM (SELECT 1) LEFT JOIN (
            SELECT heart_rate_bpm, timestamp_sec FROM health_samples
            WHERE timestamp_sec >= ?1 AND heart_rate_bpm > 0 ORDER BY timestamp_sec DESC LIMIT 1
        ) AS hr;
    )SQL";

  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, kSql, -1, &stmt, nullptr) != SQLITE_OK) {
    return false;
  }
  sqlite3_bind_int64(stmt, 1, startOfDay(0));
  const bool ok = sqlite3_step(stmt) == SQLITE_ROW;
  if (ok) {
    out.timestamp_sec = sqlite3_column_int64(stmt, 0);
    out.heart_rate_bpm = sqlite3_column_int(stmt, 1);
    out.heart_rate_sec = sqlite3_column_int64(stmt, 2);
    out.watch_battery_pct = sqlite3_column_int(stmt, 3);
    out.watch_charging = sqlite3_column_int(stmt, 4);
  }
  sqlite3_finalize(stmt);
  return ok;
}

// The totals count from midnight, so the last one reported is the day's total.
// The highest would be wrong: watch app 0.2 repeated yesterday's total after
// midnight until the watch had counted a new step.
bool HealthStore::getDays(sable_day_t* out, int count) const {
  if (!db_) return false;

  const char* kSql = R"SQL(
        WITH day AS (SELECT * FROM health_samples WHERE timestamp_sec >= ?1 AND timestamp_sec < ?2)
        SELECT (SELECT COUNT(*) FROM day),
               COALESCE((SELECT steps FROM day WHERE steps > 0 ORDER BY timestamp_sec DESC LIMIT 1), 0),
               COALESCE((SELECT distance_m FROM day WHERE distance_m >= 0 ORDER BY timestamp_sec DESC LIMIT 1), -1),
               COALESCE((SELECT calories_kcal FROM day WHERE calories_kcal >= 0 ORDER BY timestamp_sec DESC LIMIT 1), -1),
               COALESCE((SELECT floors FROM day WHERE floors >= 0 ORDER BY timestamp_sec DESC LIMIT 1), -1),
               COALESCE(MIN(heart_rate_bpm), 0),
               COALESCE(CAST(ROUND(AVG(heart_rate_bpm)) AS INTEGER), 0),
               COALESCE(MAX(heart_rate_bpm), 0)
        FROM day WHERE heart_rate_bpm > 0;
    )SQL";

  sqlite3_stmt* stmt = nullptr;
  if (sqlite3_prepare_v2(db_, kSql, -1, &stmt, nullptr) != SQLITE_OK) {
    return false;
  }
  bool ok = true;
  for (int i = 0; i < count && ok; ++i) {
    const int days_ago = count - 1 - i;
    sable_day_t& day = out[i];
    day.start_sec = startOfDay(days_ago);
    sqlite3_bind_int64(stmt, 1, day.start_sec);
    sqlite3_bind_int64(stmt, 2, startOfDay(days_ago - 1));
    ok = sqlite3_step(stmt) == SQLITE_ROW;
    if (ok) {
      day.has_data = sqlite3_column_int(stmt, 0) > 0;
      day.steps = sqlite3_column_int(stmt, 1);
      day.distance_m = sqlite3_column_int(stmt, 2);
      day.calories_kcal = sqlite3_column_int(stmt, 3);
      day.floors = sqlite3_column_int(stmt, 4);
      day.hr_min = sqlite3_column_int(stmt, 5);
      day.hr_avg = sqlite3_column_int(stmt, 6);
      day.hr_max = sqlite3_column_int(stmt, 7);
    }
    sqlite3_reset(stmt);
  }
  sqlite3_finalize(stmt);
  return ok;
}

std::string HealthStore::exportRecentJson(int limit) const {
  if (!db_) return "[]";
  if (limit <= 0) limit = 50;

  const char* kSql = R"SQL(
        SELECT timestamp_sec, steps, heart_rate_bpm, sleep_minutes, watch_battery_pct, distance_m, calories_kcal,
               floors, charging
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
  char row_buf[256];

  while (sqlite3_step(stmt) == SQLITE_ROW) {
    if (!first) json += ",";
    first = false;
    std::snprintf(row_buf, sizeof(row_buf),
                  "{\"ts\":%lld,\"steps\":%d,\"hr\":%d,\"sleep\":%d,\"bat\":%d,\"dist\":%d,\"cal\":%d,\"floors\":%d,"
                  "\"chg\":%d}",
                  static_cast<long long>(sqlite3_column_int64(stmt, 0)), sqlite3_column_int(stmt, 1),
                  sqlite3_column_int(stmt, 2), sqlite3_column_int(stmt, 3), sqlite3_column_int(stmt, 4),
                  sqlite3_column_int(stmt, 5), sqlite3_column_int(stmt, 6), sqlite3_column_int(stmt, 7),
                  sqlite3_column_int(stmt, 8));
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
