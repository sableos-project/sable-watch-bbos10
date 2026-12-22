#ifndef SABLE_SABLEAPP_HPP
#define SABLE_SABLEAPP_HPP

#include <QObject>
#include <QString>
#include <QTime>
#include <QTimer>
#include <QUdpSocket>
#include <bb/system/InvokeManager>

#include "sable_engine.h"

namespace bb {
namespace cascades {
class Application;
}
}  // namespace bb

// The foreground app: starts the headless service, shows what it reports and
// reads the health totals from the shared database.
class SableApp : public QObject {
  Q_OBJECT
  Q_PROPERTY(int steps READ steps NOTIFY statsChanged)
  Q_PROPERTY(int heartRate READ heartRate NOTIFY statsChanged)
  Q_PROPERTY(int watchBattery READ watchBattery NOTIFY statsChanged)
  Q_PROPERTY(bool serviceRunning READ serviceRunning NOTIFY connectionChanged)
  Q_PROPERTY(bool connected READ connected NOTIFY connectionChanged)
  Q_PROPERTY(bool bleConnected READ bleConnected NOTIFY connectionChanged)
  Q_PROPERTY(bool sppConnected READ sppConnected NOTIFY connectionChanged)
  Q_PROPERTY(bool wifiConnected READ wifiConnected NOTIFY connectionChanged)
  Q_PROPERTY(QString phoneIp READ phoneIp NOTIFY connectionChanged)
  // The last thing the service tried, and why it failed if it did.
  Q_PROPERTY(QString detail READ detail NOTIFY connectionChanged)
  Q_PROPERTY(QString watchMac READ watchMac NOTIFY watchMacChanged)

 public:
  explicit SableApp(bb::cascades::Application* app);
  virtual ~SableApp();

  int steps() const { return m_summary.steps; }
  int heartRate() const { return m_summary.heart_rate_bpm; }
  int watchBattery() const { return m_summary.watch_battery_pct; }
  bool serviceRunning() const { return m_serviceRunning; }
  bool connected() const { return m_ble || m_spp || m_wifi; }
  bool bleConnected() const { return m_ble; }
  bool sppConnected() const { return m_spp; }
  bool wifiConnected() const { return m_wifi; }
  QString phoneIp() const { return m_phoneIp; }
  QString detail() const { return m_detail; }
  QString watchMac() const { return m_watchMac; }

  // An empty address means "the paired device whose name contains watch".
  Q_INVOKABLE void connectWatch(const QString& mac);
  Q_INVOKABLE void syncNow();
  Q_INVOKABLE void sendTestNotification();

 signals:
  void statsChanged();
  void connectionChanged();
  void watchMacChanged();

 private slots:
  void onServiceMessage();
  void onHelloTimer();
  void onInvokeFinished();

 private:
  void startService();
  void send(const QByteArray& msg);
  void refreshStats();

  sable_engine_t* m_engine;
  bb::system::InvokeManager m_invoke;
  QUdpSocket m_ipc;
  QTimer m_hello;
  QTime m_lastHeard;
  sable_health_summary_t m_summary;
  QString m_watchMac;
  QString m_phoneIp;
  QString m_detail;
  bool m_serviceRunning;
  bool m_ble;
  bool m_spp;
  bool m_wifi;
};

#endif
