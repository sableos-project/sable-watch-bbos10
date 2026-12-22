#ifndef SABLE_BLELINK_HPP
#define SABLE_BLELINK_HPP

#include <btapi/btgatt.h>
#include <btapi/btle.h>

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

// Bluetooth Low Energy link: the phone is the central, the watch advertises
// the Sable service.
//
// The watch is found by its service UUID, never by a typed address: Wear OS
// advertises under a random address that changes, so the address shown in
// the watch's settings cannot be used here.
//
// libbtapi calls back on its own threads. The callbacks only copy their
// arguments and queue a slot, so all state below belongs to the Qt thread.
class BleLink : public QObject {
  Q_OBJECT

 public:
  explicit BleLink(QObject* parent = 0);
  virtual ~BleLink();

  bool isConnected() const { return m_state == Ready; }
  int mtu() const { return m_mtu; }
  // Queues one ATT-sized chunk for the watch.
  void write(const QByteArray& chunk);

 public slots:
  void start();
  void stop();

 signals:
  void stateChanged(bool connected);
  void received(const QByteArray& bytes);
  void detail(const QString& text);

 private slots:
  void onAdvert(const QString& address, int rssi);
  void onServiceConnected(const QString& address, int instance, int err);
  void onServiceDisconnected(int instance, int reason);
  void onNotification(int instance, int handle, const QByteArray& value);
  void onTick();
  void scan();
  void onConnectTimeout();
  void discover();
  void flush();

 private:
  enum State { Off, Scanning, Connecting, Discovering, Ready };

  bool initLibrary();
  void resetScan();
  void stopScan();
  void drop(const QString& why);
  void retryDiscover(const char* what);

  State m_state;
  bool m_libraryReady;
  bool m_scanFilterSet;
  int m_scanFailures;
  QTimer m_tick;            // restarts scanning, e.g. after Bluetooth was off
  QTimer m_connectTimeout;  // a connection request that never answers
  QString m_address;
  int m_instance;
  int m_mtu;
  int m_discoverAttempts;
  uint16_t m_txHandle;
  uint16_t m_rxHandle;
  QList<QByteArray> m_outbox;

  static BleLink* s_instance;
  static void advertCallback(const char* bdaddr, int8_t rssi, const char* data, int len, void* userData);
  static void advertExtCallback(const char* bdaddr, int8_t rssi, bt_le_advert_packet_event_t type, const char* data,
                                int len, void* userData);
  static void connectedCallback(const char* bdaddr, const char* service, int instance, int err, uint16_t connInt,
                                uint16_t latency, uint16_t superTimeout, void* userData);
  static void disconnectedCallback(const char* bdaddr, const char* service, int instance, int reason, void* userData);
  static void notificationCallback(int instance, uint16_t handle, const uint8_t* val, uint16_t len, void* userData);
};

#endif
