#ifndef SABLE_HEALTHMODEL_HPP
#define SABLE_HEALTHMODEL_HPP

#include <QDateTime>
#include <QLocale>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QTimer>
#include <QVector>
#include <bb/system/LocaleHandler>

#include "chartpainter.hpp"
#include "sable_engine.h"

// The figures from the shared database as text for the screens. Numbers,
// dates and times follow the region set on the phone, and so do the units
// unless the user picks them.
class HealthModel : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString lastSync READ lastSync NOTIFY changed)

  Q_PROPERTY(QString steps READ steps NOTIFY changed)
  Q_PROPERTY(qreal progress READ progress NOTIFY changed)
  Q_PROPERTY(QString goalPercent READ goalPercent NOTIFY changed)
  Q_PROPERTY(QString goalLeft READ goalLeft NOTIFY changed)
  Q_PROPERTY(QString goalText READ goalText NOTIFY changed)
  Q_PROPERTY(QString distance READ distance NOTIFY changed)
  Q_PROPERTY(QString distanceBefore READ distanceBefore NOTIFY changed)
  Q_PROPERTY(QString calories READ calories NOTIFY changed)
  Q_PROPERTY(QString caloriesBefore READ caloriesBefore NOTIFY changed)
  Q_PROPERTY(QString floors READ floors NOTIFY changed)
  Q_PROPERTY(QString floorsBefore READ floorsBefore NOTIFY changed)
  Q_PROPERTY(QString battery READ battery NOTIFY changed)
  Q_PROPERTY(QString charging READ charging NOTIFY changed)
  Q_PROPERTY(QString heartRate READ heartRate NOTIFY changed)
  Q_PROPERTY(QString heartRateTime READ heartRateTime NOTIFY changed)
  Q_PROPERTY(QString heartLowest READ heartLowest NOTIFY changed)
  Q_PROPERTY(QString heartAverage READ heartAverage NOTIFY changed)
  Q_PROPERTY(QString heartHighest READ heartHighest NOTIFY changed)

  // Trends
  Q_PROPERTY(int trendDays READ trendDays WRITE setTrendDays NOTIFY changed)
  Q_PROPERTY(QString trendSteps READ trendSteps NOTIFY changed)
  Q_PROPERTY(QString trendGoal READ trendGoal NOTIFY changed)
  Q_PROPERTY(QString trendHeart READ trendHeart NOTIFY changed)

  // Settings
  Q_PROPERTY(int goal READ goal WRITE setGoal NOTIFY changed)
  Q_PROPERTY(int units READ units WRITE setUnits NOTIFY changed)

 public:
  enum Units { UnitsOfPhone = 0, Kilometres = 1, Miles = 2 };

  // Reads from the engine, which must outlive this object.
  HealthModel(sable_engine_t* engine, QObject* parent);

  QString lastSync() const;
  QString steps() const;
  qreal progress() const;
  QString goalPercent() const;
  QString goalLeft() const;
  QString goalText() const;
  QString distance() const { return distanceText(today()); }
  QString distanceBefore() const { return before(distanceText(yesterday())); }
  QString calories() const { return number(today().calories_kcal); }
  QString caloriesBefore() const { return before(number(yesterday().calories_kcal)); }
  QString floors() const { return number(today().floors); }
  QString floorsBefore() const { return before(number(yesterday().floors)); }
  QString battery() const;
  QString charging() const;
  QString heartRate() const;
  QString heartRateTime() const;
  QString heartLowest() const { return rate(today().hr_min); }
  QString heartAverage() const { return rate(today().hr_avg); }
  QString heartHighest() const { return rate(today().hr_max); }

  int trendDays() const { return m_trendDays; }
  void setTrendDays(int days);
  QString trendSteps() const;
  QString trendGoal() const;
  QString trendHeart() const;
  ChartData stepsChart() const;
  ChartData heartChart() const;

  int goal() const { return m_goal; }
  void setGoal(int goal);
  int units() const { return m_units; }
  void setUnits(int units);
  Q_INVOKABLE QString formatNumber(int value) const;

 public slots:
  void refresh();

 signals:
  void changed();

 private:
  const sable_day_t& today() const { return m_days[m_days.size() - 1]; }
  const sable_day_t& yesterday() const { return m_days[m_days.size() - 2]; }
  const sable_day_t* trendBegin() const { return &m_days.at(m_days.size() - m_trendDays); }
  QString number(int value) const;  // "--" if negative
  QString rate(int bpm) const;      // "--" if 0
  QString before(const QString& value) const;
  QString distanceText(const sable_day_t& day) const;
  bool usesMiles() const;
  QList<ChartData::Label> dayLabels() const;

  sable_engine_t* m_engine;
  bb::system::LocaleHandler m_region;
  QLocale m_locale;
  QSettings m_settings;
  QTimer m_timer;
  sable_health_latest_t m_latest;
  QVector<sable_day_t> m_days;  // always the last 30, oldest first
  int m_trendDays;
  int m_goal;
  int m_units;
};

#endif
