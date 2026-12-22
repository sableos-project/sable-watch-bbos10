#ifndef SABLE_SABLEAPP_HPP
#define SABLE_SABLEAPP_HPP

#include <QObject>
#include <QString>
#include <QTime>
#include <QTimer>
#include <QUdpSocket>
#include <bb/system/InvokeManager>

#include "sable_engine.h"

class HealthModel;

namespace bb {
namespace cascades {
class Application;
}
}  // namespace bb

// The foreground app: starts the headless service and shows what it reports.
// HealthModel reads the figures.
class SableApp : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool serviceRunning READ serviceRunning NOTIFY connectionChanged)
  Q_PROPERTY(bool connected READ connected NOTIFY connectionChanged)
  Q_PROPERTY(bool bleConnected READ bleConnected NOTIFY connectionChanged)
  Q_PROPERTY(bool sppConnected READ sppConnected NOTIFY connectionChanged)
  Q_PROPERTY(bool wifiConnected READ wifiConnected NOTIFY connectionChanged)
  // The link in use, or empty.
  Q_PROPERTY(QString linkName READ linkName NOTIFY connectionChanged)
  Q_PROPERTY(QString watchName READ watchName NOTIFY connectionChanged)
  Q_PROPERTY(QString phoneIp READ phoneIp NOTIFY connectionChanged)
  // The last thing the service tried, and why it failed if it did.
  Q_PROPERTY(QString detail READ detail NOTIFY connectionChanged)
  Q_PROPERTY(QString watchMac READ watchMac NOTIFY watchMacChanged)

 public:
  explicit SableApp(bb::cascades::Application* app);
  virtual ~SableApp();

  bool serviceRunning() const { return m_serviceRunning; }
  bool connected() const { return m_ble || m_spp || m_wifi; }
  bool bleConnected() const { return m_ble; }
  bool sppConnected() const { return m_spp; }
  bool wifiConnected() const { return m_wifi; }
  QString linkName() const;
  QString watchName() const { return m_watchName; }
  QString phoneIp() const { return m_phoneIp; }
  QString detail() const { return m_detail; }
  QString watchMac() const { return m_watchMac; }

  // An empty address means "the paired device whose name contains watch".
  Q_INVOKABLE void connectWatch(const QString& mac);
  Q_INVOKABLE void syncNow();
  Q_INVOKABLE void sendTestNotification();

 signals:
  void connectionChanged();
  void watchMacChanged();

 private slots:
  void onServiceMessage();
  void onHelloTimer();
  void onInvokeFinished();

 private:
  void startService();
  void send(const QByteArray& msg);
  void readWatchName();

  sable_engine_t* m_engine;
  bb::system::InvokeManager m_invoke;
  QUdpSocket m_ipc;
  QTimer m_hello;
  QTime m_lastHeard;
  HealthModel* m_health;
  QString m_watchMac;
  QString m_watchName;
  QString m_phoneIp;
  QString m_detail;
  bool m_serviceRunning;
  bool m_ble;
  bool m_spp;
  bool m_wifi;
};

#endif
