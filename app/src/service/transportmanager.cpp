#include "transportmanager.hpp"

#include <btapi/btdevice.h>

#include <QDebug>
#include <QHostAddress>
#include <QNetworkInterface>

namespace {
const int kNetworkPollMs = 10000;
// On Wi-Fi the watch sends a health sample every 30 s (SableBridgeService.kt).
const int kTcpSilenceMs = 100000;
const int kMaxProbeBytes = 64;

QString findLocalIp() {
  QString best;
  int bestScore = 0;
  foreach (const QNetworkInterface& iface, QNetworkInterface::allInterfaces()) {
    const QNetworkInterface::InterfaceFlags flags = iface.flags();
    if (!(flags & QNetworkInterface::IsUp) || (flags & QNetworkInterface::IsLoopBack)) continue;
    const QString name = iface.name().toLower();
    // Wi-Fi first: a mobile data address is no use to the watch.
    const int score = (name.contains("wlan") || name.contains("tiw") || name.contains("bcm")) ? 2 : 1;
    foreach (const QNetworkAddressEntry& entry, iface.addressEntries()) {
      const QHostAddress ip = entry.ip();
      if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.toString().startsWith("169.254.")) continue;
      if (score > bestScore) {
        best = ip.toString();
        bestScore = score;
      }
    }
  }
  return best;
}
}  // namespace

TransportManager::TransportManager(sable_engine_t* engine, QObject* parent)
    : QObject(parent), m_engine(engine), m_sppConnected(false), m_wifiClient(0) {
  if (bt_device_init(0) != 0) qWarning("bt_device_init failed");

  connect(&m_ble, SIGNAL(stateChanged(bool)), this, SLOT(onBleState(bool)));
  connect(&m_ble, SIGNAL(received(QByteArray)), this, SLOT(onBleReceived(QByteArray)));
  connect(&m_ble, SIGNAL(detail(QString)), this, SLOT(onDetail(QString)));
  connect(&m_spp, SIGNAL(stateChanged(bool)), this, SLOT(onSppState(bool)));
  connect(&m_spp, SIGNAL(received(QByteArray)), this, SLOT(onSppReceived(QByteArray)));
  connect(&m_spp, SIGNAL(detail(QString)), this, SLOT(onDetail(QString)));
  connect(&m_spp, SIGNAL(pairing(bool)), this, SLOT(onPairing(bool)));

  connect(&m_tcpServer, SIGNAL(newConnection()), this, SLOT(onNewTcpClient()));
  connect(&m_discovery, SIGNAL(readyRead()), this, SLOT(onDiscoveryProbe()));
  m_tcpSilence.setSingleShot(true);
  m_tcpSilence.setInterval(kTcpSilenceMs);
  connect(&m_tcpSilence, SIGNAL(timeout()), this, SLOT(onTcpSilent()));
  m_networkPoll.setInterval(kNetworkPollMs);
  connect(&m_networkPoll, SIGNAL(timeout()), this, SLOT(refreshLocalIp()));
}

TransportManager::~TransportManager() {
  m_ble.stop();
  m_spp.shutdown();
  closeTcpClient();
  bt_device_deinit();
}

void TransportManager::start(const QString& watchAddress) {
  refreshLocalIp();
  m_networkPoll.start();
  m_spp.connectTo(watchAddress, false);
  m_spp.start();
  m_ble.start();
}

void TransportManager::reconnect(const QString& watchAddress) {
  m_spp.connectTo(watchAddress, true);
  if (!m_sppConnected) m_ble.start();
  refreshLocalIp();
}

void TransportManager::listen() {
  if (!m_tcpServer.isListening() && !m_tcpServer.listen(QHostAddress::Any, SABLE_TCP_SYNC_PORT)) {
    onDetail("Cannot listen for the watch on Wi-Fi: " + m_tcpServer.errorString());
  }
  if (m_discovery.state() != QAbstractSocket::BoundState && !m_discovery.bind(SABLE_UDP_DISCOVERY_PORT)) {
    onDetail("Cannot answer Wi-Fi discovery: " + m_discovery.errorString());
  }
}

void TransportManager::send(sable_transport_t via, const uint8_t* data, uint32_t len) {
  const QByteArray bytes(reinterpret_cast<const char*>(data), static_cast<int>(len));
  if (via == SABLE_TRANSPORT_WIFI && m_wifiClient) {
    m_wifiClient->write(bytes);
  } else if (via == SABLE_TRANSPORT_SPP) {
    m_spp.write(bytes);
  } else if (via == SABLE_TRANSPORT_BLE) {
    m_ble.write(bytes);
  }
}

void TransportManager::feed(sable_transport_t via, const QByteArray& bytes) {
  sable_engine_feed_rx(m_engine, via, reinterpret_cast<const uint8_t*>(bytes.constData()),
                       static_cast<size_t>(bytes.size()));
}

void TransportManager::onDetail(const QString& text) {
  if (text == m_detail) return;
  qDebug() << text;
  m_detail = text;
  emit changed();
}

// --- Bluetooth ---------------------------------------------------------------

void TransportManager::onBleState(bool connected) {
  sable_engine_set_ble_state(m_engine, connected, static_cast<uint16_t>(m_ble.mtu()));
  emit changed();
  if (connected) {
    offerWifi();
    emit linkUp();
  }
}

void TransportManager::onBleReceived(const QByteArray& bytes) { feed(SABLE_TRANSPORT_BLE, bytes); }

void TransportManager::onSppState(bool connected) {
  m_sppConnected = connected;
  sable_engine_set_spp_state(m_engine, connected);
  emit changed();
  if (connected) {
    m_ble.stop();  // a second Bluetooth link would only cost battery
    offerWifi();
    emit linkUp();
  } else {
    m_ble.start();
  }
}

void TransportManager::onPairing(bool active) {
  if (active) {
    m_ble.stop();
  } else if (!m_sppConnected) {
    m_ble.start();
  }
}

void TransportManager::onSppReceived(const QByteArray& bytes) { feed(SABLE_TRANSPORT_SPP, bytes); }

// --- Wi-Fi -------------------------------------------------------------------

void TransportManager::refreshLocalIp() {
  listen();
  const QString ip = findLocalIp();
  if (ip == m_localIp) return;
  m_localIp = ip;
  sable_engine_set_wifi_state(m_engine, isWifiConnected(), m_localIp.toAscii().constData());
  emit changed();
  offerWifi();
}

void TransportManager::offerWifi() {
  if (!isWifiConnected()) sable_engine_trigger_wifi_handoff(m_engine);
}

void TransportManager::onDiscoveryProbe() {
  while (m_discovery.hasPendingDatagrams()) {
    char probe[kMaxProbeBytes];
    QHostAddress sender;
    quint16 port = 0;
    const qint64 len = m_discovery.readDatagram(probe, sizeof(probe), &sender, &port);
    if (len <= 0) continue;
    uint8_t reply[128];
    const uint32_t replyLen = sable_discovery_reply(reinterpret_cast<const uint8_t*>(probe), static_cast<size_t>(len),
                                                    m_localIp.toAscii().constData(), reply, sizeof(reply));
    if (replyLen == 0) continue;
    m_discovery.writeDatagram(reinterpret_cast<const char*>(reply), replyLen, sender, port);
    onDetail("Answered the watch's Wi-Fi search from " + sender.toString());
  }
}

void TransportManager::onNewTcpClient() {
  while (QTcpSocket* client = m_tcpServer.nextPendingConnection()) {
    closeTcpClient();  // the watch reconnected before the old socket timed out
    m_wifiClient = client;
    connect(client, SIGNAL(readyRead()), this, SLOT(onTcpReadyRead()));
    connect(client, SIGNAL(disconnected()), this, SLOT(onTcpDisconnected()));
  }
  if (!m_wifiClient) return;
  m_tcpSilence.start();
  sable_engine_set_wifi_state(m_engine, true, m_localIp.toAscii().constData());
  onDetail("Connected over Wi-Fi from " + m_wifiClient->peerAddress().toString());
  emit changed();
  emit linkUp();
}

void TransportManager::onTcpReadyRead() {
  if (!m_wifiClient) return;
  m_tcpSilence.start();
  const QByteArray bytes = m_wifiClient->readAll();
  if (!bytes.isEmpty()) feed(SABLE_TRANSPORT_WIFI, bytes);
}

void TransportManager::onTcpDisconnected() {
  closeTcpClient();
  onDetail("Wi-Fi disconnected");
  emit changed();
}

void TransportManager::onTcpSilent() { onTcpDisconnected(); }

void TransportManager::closeTcpClient() {
  if (!m_wifiClient) return;
  QTcpSocket* old = m_wifiClient;
  m_wifiClient = 0;
  // Before closing: abort() emits disconnected() at once.
  old->disconnect(this);
  old->abort();
  old->deleteLater();
  m_tcpSilence.stop();
  sable_engine_set_wifi_state(m_engine, false, m_localIp.toAscii().constData());
}
