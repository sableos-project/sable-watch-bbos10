#include "healthmodel.hpp"

#include <bb/system/LocaleType>
#include <bb/system/MeasurementSystem>
#include <cstring>

namespace {
const int kDays = 30;
const int kWeek = 7;
const int kDefaultGoal = 8000;
const int kMinGoal = 1000;
const int kMaxGoal = 50000;
const int kRefreshMs = 30000;  // "2 min ago", and the change of day
const char kUnknown[] = "--";
}  // namespace

HealthModel::HealthModel(sable_engine_t* engine, QObject* parent)
    : QObject(parent),
      m_engine(engine),
      m_region(bb::system::LocaleType::Region),
      m_settings("aimindseye", "SableWatch"),
      m_days(kDays),
      m_trendDays(kWeek) {
  std::memset(&m_latest, 0, sizeof(m_latest));
  std::memset(m_days.data(), 0, sizeof(sable_day_t) * m_days.size());
  m_goal = qBound(kMinGoal, m_settings.value("steps/goal", kDefaultGoal).toInt(), kMaxGoal);
  m_units = qBound<int>(UnitsOfPhone, m_settings.value("units", UnitsOfPhone).toInt(), Miles);

  connect(&m_region, SIGNAL(changed()), this, SLOT(refresh()));
  connect(&m_region, SIGNAL(measurementSystemChanged(bb::system::MeasurementSystem::Type)), this, SLOT(refresh()));
  connect(&m_timer, SIGNAL(timeout()), this, SLOT(refresh()));
  m_timer.start(kRefreshMs);
  refresh();
}

void HealthModel::refresh() {
  m_locale = m_region.locale();
  sable_engine_get_latest(m_engine, &m_latest);
  sable_engine_get_days(m_engine, m_days.data(), m_days.size());
  emit changed();
}

// --- text --------------------------------------------------------------------

QString HealthModel::formatNumber(int value) const { return m_locale.toString(value); }

QString HealthModel::number(int value) const { return value < 0 ? QString(kUnknown) : m_locale.toString(value); }

QString HealthModel::rate(int bpm) const { return bpm <= 0 ? QString(kUnknown) : m_locale.toString(bpm); }

QString HealthModel::before(const QString& value) const { return tr("Yesterday %1").arg(value); }

bool HealthModel::usesMiles() const {
  if (m_units != UnitsOfPhone) return m_units == Miles;
  return m_region.measurementSystem() == bb::system::MeasurementSystem::Imperial;
}

QString HealthModel::distanceText(const sable_day_t& day) const {
  if (!day.has_data || day.distance_m < 0) return kUnknown;
  return usesMiles() ? tr("%1 mi").arg(m_locale.toString(day.distance_m / 1609.344, 'f', 1))
                     : tr("%1 km").arg(m_locale.toString(day.distance_m / 1000.0, 'f', 1));
}

QString HealthModel::lastSync() const {
  if (m_latest.timestamp_sec <= 0) return QString();
  const QDateTime at = QDateTime::fromMSecsSinceEpoch(m_latest.timestamp_sec * 1000);
  const int minutes = at.secsTo(QDateTime::currentDateTime()) / 60;
  if (minutes < 1) return tr("just now");
  if (minutes < 60) return tr("%1 min ago").arg(m_locale.toString(minutes));
  if (at.date() == QDate::currentDate()) return m_locale.toString(at.time(), QLocale::ShortFormat);
  return m_locale.toString(at.date(), QLocale::ShortFormat);
}

QString HealthModel::steps() const { return m_locale.toString(today().steps); }

qreal HealthModel::progress() const { return qMin<qreal>(1.0, static_cast<qreal>(today().steps) / m_goal); }

QString HealthModel::goalPercent() const {
  // Rounded down: 100% only once the goal is met.
  const int percent = static_cast<int>(100.0 * today().steps / m_goal);
  return tr("%1%2 of %3").arg(m_locale.toString(percent), QString(m_locale.percent()), m_locale.toString(m_goal));
}

QString HealthModel::goalLeft() const {
  const int left = m_goal - today().steps;
  return left > 0 ? tr("%1 to go").arg(m_locale.toString(left)) : tr("Goal met");
}

QString HealthModel::goalText() const { return tr("of %1 steps").arg(m_locale.toString(m_goal)); }

QString HealthModel::battery() const {
  if (m_latest.watch_battery_pct < 0) return kUnknown;
  return m_locale.toString(m_latest.watch_battery_pct) + m_locale.percent();
}

QString HealthModel::charging() const {
  if (m_latest.watch_charging < 0) return QString();
  return m_latest.watch_charging ? tr("Charging") : tr("Not charging");
}

QString HealthModel::heartRate() const {
  return m_latest.heart_rate_bpm > 0 ? tr("%1 bpm").arg(m_locale.toString(m_latest.heart_rate_bpm)) : QString(kUnknown);
}

QString HealthModel::heartRateTime() const {
  if (m_latest.heart_rate_bpm <= 0) return tr("No reading today");
  const QDateTime at = QDateTime::fromMSecsSinceEpoch(m_latest.heart_rate_sec * 1000);
  return m_locale.toString(at.time(), QLocale::ShortFormat);
}

// --- trends ------------------------------------------------------------------

void HealthModel::setTrendDays(int days) {
  days = days > kWeek ? kDays : kWeek;
  if (days == m_trendDays) return;
  m_trendDays = days;
  emit changed();
}

QString HealthModel::trendSteps() const {
  qint64 sum = 0;
  int days = 0;
  for (const sable_day_t* day = trendBegin(); day != m_days.constEnd(); ++day) {
    if (!day->has_data) continue;
    sum += day->steps;
    ++days;
  }
  return days > 0 ? m_locale.toString(static_cast<int>(sum / days)) : QString(kUnknown);
}

QString HealthModel::trendGoal() const {
  int met = 0;
  int days = 0;
  for (const sable_day_t* day = trendBegin(); day != m_days.constEnd(); ++day) {
    if (day->has_data) ++days;
    if (day->has_data && day->steps >= m_goal) ++met;
  }
  if (days == 0) return tr("No readings yet");
  const QString text = days == 1 ? tr("Dashed line: your goal. Met on %1 of %2 day")
                                 : tr("Dashed line: your goal. Met on %1 of %2 days");
  return text.arg(m_locale.toString(met), m_locale.toString(days));
}

QString HealthModel::trendHeart() const {
  int sum = 0;
  int days = 0;
  for (const sable_day_t* day = trendBegin(); day != m_days.constEnd(); ++day) {
    if (day->hr_avg <= 0) continue;
    sum += day->hr_avg;
    ++days;
  }
  return days > 0 ? tr("%1 bpm").arg(m_locale.toString(qRound(static_cast<qreal>(sum) / days))) : QString(kUnknown);
}

ChartData HealthModel::stepsChart() const {
  ChartData data;
  int highest = m_goal;
  for (const sable_day_t* day = trendBegin(); day != m_days.constEnd(); ++day) {
    const ChartData::Bar bar = {0, day->steps, 0};
    data.bars.append(bar);
    highest = qMax(highest, day->steps);
  }
  int step = 1000;
  if (highest > 3000) step = 5000;
  if (highest > 15000) step = 10000;
  if (highest > 40000) step = 20000;
  data.top = (highest + step - 1) / step * step;
  data.goal = m_goal;
  for (int value = 0; value <= data.top; value += step) {
    const ChartData::Label tick = {value,
                                   value == 0 ? m_locale.toString(0) : tr("%1k").arg(m_locale.toString(value / 1000))};
    data.ticks.append(tick);
  }
  data.days = dayLabels();
  return data;
}

ChartData HealthModel::heartChart() const {
  const int step = 50;
  ChartData data;
  int highest = 2 * step;
  for (const sable_day_t* day = trendBegin(); day != m_days.constEnd(); ++day) {
    const ChartData::Bar bar = {day->hr_min, day->hr_max, day->hr_avg};
    data.bars.append(bar);
    highest = qMax(highest, day->hr_max);
  }
  data.top = (highest + step - 1) / step * step;
  for (int value = 0; value <= data.top; value += step) {
    const ChartData::Label tick = {value, m_locale.toString(value)};
    data.ticks.append(tick);
  }
  data.days = dayLabels();
  return data;
}

// Every day of a week, or one day a week of a month.
QList<ChartData::Label> HealthModel::dayLabels() const {
  // "17 Dec" or "Dec 17", in the order the region writes dates.
  const QString order = m_locale.dateFormat(QLocale::ShortFormat);
  const QString format = order.indexOf('d') < order.indexOf('M') ? "d MMM" : "MMM d";
  QList<ChartData::Label> labels;
  for (int i = 0; i < m_trendDays; ++i) {
    const QDate date = QDateTime::fromMSecsSinceEpoch(trendBegin()[i].start_sec * 1000).date();
    ChartData::Label label = {i, QString()};
    if (m_trendDays == kWeek) {
      label.text = i == m_trendDays - 1 ? tr("Today") : m_locale.dayName(date.dayOfWeek(), QLocale::ShortFormat);
    } else if (i % kWeek == 2) {
      label.text = m_locale.toString(date, format);
    } else {
      continue;
    }
    labels.append(label);
  }
  return labels;
}

// --- settings ----------------------------------------------------------------

void HealthModel::setGoal(int goal) {
  goal = qBound(kMinGoal, goal, kMaxGoal);
  if (goal == m_goal) return;
  m_goal = goal;
  m_settings.setValue("steps/goal", goal);
  emit changed();
}

void HealthModel::setUnits(int units) {
  units = qBound<int>(UnitsOfPhone, units, Miles);
  if (units == m_units) return;
  m_units = units;
  m_settings.setValue("units", units);
  emit changed();
}
