#ifndef SABLE_TRANSPORTMANAGER_HPP
#define SABLE_TRANSPORTMANAGER_HPP

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUdpSocket>

#include "blelink.hpp"
#include "sable_engine.h"
#include "spplink.hpp"

// Owns the three links to the watch and connects them to the engine. Each
// link comes up on its own; none depends on another:
//   Bluetooth Classic  the phone dials the paired watch
//   Bluetooth LE       the phone scans for the watch's service
//   Wi-Fi              the watch finds this phone by UDP broadcast, or is
//                      told its address over Bluetooth, then connects by TCP
class TransportManager : public QObject {
  Q_OBJECT

 public:
  explicit TransportManager(sable_engine_t* engine, QObject* parent = 0);
  virtual ~TransportManager();

  void start(const QString& watchAddress);
  void reconnect(const QString& watchAddress);

  bool isBleConnected() const { return m_ble.isConnected(); }
  bool isSppConnected() const { return m_sppConnected; }
  bool isWifiConnected() const { return m_wifiClient != 0; }
  QString localIp() const { return m_localIp; }
  QString lastDetail() const { return m_detail; }

  // The engine's transmit callback.
  void send(sable_transport_t via, const uint8_t* data, uint32_t len);

 public slots:
  void refreshLocalIp();
  void offerWifi();

 signals:
  void changed();
  void linkUp();

 private slots:
  void onBleState(bool connected);
  void onBleReceived(const QByteArray& bytes);
  void onSppState(bool connected);
  void onPairing(bool active);
  void onSppReceived(const QByteArray& bytes);
  void onDetail(const QString& text);
  void onDiscoveryProbe();
  void onNewTcpClient();
  void onTcpReadyRead();
  void onTcpDisconnected();
  void onTcpSilent();

 private:
  void feed(sable_transport_t via, const QByteArray& bytes);
  void closeTcpClient();
  void listen();

  sable_engine_t* m_engine;
  BleLink m_ble;
  SppLink m_spp;
  bool m_sppConnected;
  QTcpServer m_tcpServer;
  QTcpSocket* m_wifiClient;
  QTimer m_tcpSilence;  // a watch that left Wi-Fi without closing the socket
  QUdpSocket m_discovery;
  QTimer m_networkPoll;
  QString m_localIp;
  QString m_detail;
};

#endif
