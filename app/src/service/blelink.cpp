#include "blelink.hpp"

#include <btapi/btdevice.h>
#include <errno.h>

#include <QDebug>
#include <cstring>
#include <vector>

#include "sable_engine.h"

BleLink* BleLink::s_instance = 0;

namespace {
const int kTickMs = 15000;
// bt_gatt_connect_service() itself tries for up to 60 s (30 s fast, 30 s slow).
const int kConnectTimeoutMs = 40000;
const int kRetryMs = 200;
const int kLibraryStartMs = 1500;
const int kFailuresBeforeReset = 2;
const int kMaxDiscoverAttempts = 25;
const int kMaxQueuedChunks = 2000;

// SABLE_BLE_SERVICE_UUID in the little-endian order used in advertisements.
const uint8_t kServiceUuidLe[16] = {0x69, 0x5a, 0x4b, 0x3c, 0x2d, 0x1e, 0x8f, 0x9a,
                                    0x3b, 0x4c, 0x4d, 0x5e, 0x01, 0x00, 0x8b, 0x7a};

bool advertisesSable(const uint8_t* data, int len) {
  int i = 0;
  while (data && i + 1 < len) {
    const int fieldLen = data[i];
    if (fieldLen == 0 || i + 1 + fieldLen > len) return false;
    const uint8_t type = data[i + 1];
    // 0x06 and 0x07: incomplete and complete lists of 128-bit service UUIDs.
    if (type == 0x06 || type == 0x07) {
      for (int at = i + 2; at + 16 <= i + 1 + fieldLen; at += 16) {
        if (std::memcmp(data + at, kServiceUuidLe, 16) == 0) return true;
      }
    }
    i += 1 + fieldLen;
  }
  return false;
}

bool sameUuid(const char* a, const char* b) { return a && b && strcasecmp(a, b) == 0; }

QString errnoText(int err) { return QString("%1 (%2)").arg(QString::fromLatin1(strerror(err))).arg(err); }
}  // namespace

BleLink::BleLink(QObject* parent)
    : QObject(parent),
      m_state(Off),
      m_libraryReady(false),
      m_scanFilterSet(false),
      m_scanFailures(0),
      m_instance(-1),
      m_mtu(23),
      m_discoverAttempts(0),
      m_txHandle(0),
      m_rxHandle(0) {
  s_instance = this;
  m_tick.setInterval(kTickMs);
  connect(&m_tick, SIGNAL(timeout()), this, SLOT(onTick()));
  m_connectTimeout.setSingleShot(true);
  m_connectTimeout.setInterval(kConnectTimeoutMs);
  connect(&m_connectTimeout, SIGNAL(timeout()), this, SLOT(onConnectTimeout()));
}

BleLink::~BleLink() {
  stop();
  if (m_libraryReady) {
    bt_gatt_deinit();
    bt_le_deinit();
  }
  s_instance = 0;
}

bool BleLink::initLibrary() {
  if (m_libraryReady) return true;

  bt_gatt_callbacks_t gatt;
  std::memset(&gatt, 0, sizeof(gatt));
  gatt.connected = &BleLink::connectedCallback;
  gatt.disconnected = &BleLink::disconnectedCallback;
  if (bt_gatt_init(&gatt) != 0) {
    emit detail("Bluetooth GATT is unavailable: " + errnoText(errno));
    return false;
  }

  bt_le_callbacks_t le;
  std::memset(&le, 0, sizeof(le));
  le.advert = &BleLink::advertCallback;         // before 10.3
  le.advert_ext = &BleLink::advertExtCallback;  // 10.3 and later
  if (bt_le_init(&le) != 0) {
    emit detail("Bluetooth LE is unavailable: " + errnoText(errno));
    bt_gatt_deinit();
    return false;
  }
  m_libraryReady = true;
  return true;
}

void BleLink::start() {
  if (m_state == Off) m_state = Scanning;
  m_tick.start();
  onTick();
}

void BleLink::stop() {
  m_tick.stop();
  m_connectTimeout.stop();
  stopScan();
  if (m_state == Connecting) {
    bt_gatt_disconnect_service(m_address.toAscii().constData(), SABLE_BLE_SERVICE_UUID);
  }
  if (m_instance >= 0) bt_gatt_disconnect_instance(m_instance);
  const bool wasReady = m_state == Ready;
  m_instance = -1;
  m_outbox.clear();
  m_state = Off;
  if (wasReady) emit stateChanged(false);
}

void BleLink::onTick() {
  // Turning Bluetooth off forgets the scan; ask again once it is back.
  if (m_scanFilterSet && !bt_ldev_get_power()) m_scanFilterSet = false;
  if (m_state == Scanning && !m_scanFilterSet) scan();
}

void BleLink::scan() {
  if (m_state != Scanning || m_scanFilterSet) return;
  if (!bt_ldev_get_power()) {
    emit detail("Bluetooth is off on this phone");
    return;
  }
  if (!m_libraryReady) {
    // Seen on a Leap: a scan asked for right after bt_le_init() fails with
    // EBADF, and every later one with EBUSY.
    if (initLibrary()) QTimer::singleShot(kLibraryStartMs, this, SLOT(scan()));
    return;
  }
  // 50 ms of every 200 ms.
  if (bt_le_set_scan_params(0x0140, 0x0050, BT_LE_ADVERT_SCAN_PASSIVE) != 0) {
    qWarning() << "Bluetooth LE scan settings refused:" << errnoText(errno);
  }
  if (bt_le_add_scan_device(BT_LE_BDADDR_ANY, 0) != 0) {
    emit detail("Bluetooth LE scan failed: " + errnoText(errno));
    resetScan();
    return;
  }
  m_scanFilterSet = true;
  m_scanFailures = 0;
  emit detail("Looking for the watch over Bluetooth LE");
}

// The system may still hold a scan that this app no longer knows about, and
// then refuses a new one. Withdraw it; if that does not help, close the
// library's connection to the system, which starts again on the next tick.
void BleLink::resetScan() {
  if (bt_le_remove_scan_device(BT_LE_BDADDR_ANY) != 0) {
    qWarning() << "Bluetooth LE scan could not be withdrawn:" << errnoText(errno);
  }
  if (++m_scanFailures < kFailuresBeforeReset) return;
  m_scanFailures = 0;
  qWarning() << "restarting the Bluetooth LE library";
  bt_gatt_deinit();
  bt_le_deinit();
  m_libraryReady = false;
}

void BleLink::stopScan() {
  if (!m_scanFilterSet) return;
  bt_le_remove_scan_device(BT_LE_BDADDR_ANY);
  m_scanFilterSet = false;
}

void BleLink::onAdvert(const QString& address, int rssi) {
  if (m_state != Scanning) return;  // more of the same advert, already handled
  stopScan();
  m_address = address;
  m_state = Connecting;
  emit detail(QString("Found the watch over Bluetooth LE (%1 dBm), connecting").arg(rssi));

  bt_gatt_conn_parm_t parm;
  parm.minConn = 0x0018;  // 30 ms
  parm.maxConn = 0x0028;  // 50 ms
  parm.latency = 0;
  parm.superTimeout = 0x0190;  // 4 s
  if (bt_gatt_connect_service(address.toAscii().constData(), SABLE_BLE_SERVICE_UUID, 0, &parm, 0) != 0) {
    drop("Bluetooth LE connection refused: " + errnoText(errno));
    return;
  }
  m_connectTimeout.start();
}

void BleLink::onConnectTimeout() {
  if (m_state != Connecting) return;
  // Without this a request that never answers would block every later one.
  bt_gatt_disconnect_service(m_address.toAscii().constData(), SABLE_BLE_SERVICE_UUID);
  drop("Bluetooth LE connection timed out");
}

void BleLink::onServiceConnected(const QString& address, int instance, int err) {
  if (m_state != Connecting || address.compare(m_address, Qt::CaseInsensitive) != 0) {
    if (err == 0) bt_gatt_disconnect_instance(instance);  // answered after the timeout
    return;
  }
  m_connectTimeout.stop();
  if (err != 0) {
    drop("Bluetooth LE connection failed: " + errnoText(err));
    return;
  }
  m_instance = instance;
  m_state = Discovering;
  m_discoverAttempts = 0;
  discover();
}

void BleLink::retryDiscover(const char* what) {
  const int err = errno;
  // The stack reports EBUSY while it is still settling (BlackBerry's own
  // sample retries here too).
  ++m_discoverAttempts;
  if ((err == EBUSY || err == EAGAIN) && m_discoverAttempts < kMaxDiscoverAttempts) {
    QTimer::singleShot(kRetryMs, this, SLOT(discover()));
    return;
  }
  drop(QString("Bluetooth LE %1 failed: %2").arg(what).arg(errnoText(err)));
}

void BleLink::discover() {
  if (m_state != Discovering) return;

  const int count = bt_gatt_characteristics_count(m_instance);
  if (count < 0) return retryDiscover("service lookup");
  if (count == 0) return drop("The watch's Sable service is empty");

  std::vector<bt_gatt_characteristic_t> chars(static_cast<size_t>(count));
  const int found = bt_gatt_characteristics(m_instance, &chars[0], static_cast<uint16_t>(count));
  if (found < 0) return retryDiscover("service lookup");

  const bt_gatt_characteristic_t* tx = 0;
  const bt_gatt_characteristic_t* rx = 0;
  for (int i = 0; i < found; ++i) {
    if (sameUuid(chars[i].uuid, SABLE_BLE_CHAR_TX_TO_WATCH)) tx = &chars[i];
    if (sameUuid(chars[i].uuid, SABLE_BLE_CHAR_RX_FROM_WATCH)) rx = &chars[i];
  }
  if (!tx || !rx) return drop("The watch's Sable service is a different version");
  m_txHandle = tx->value_handle;
  m_rxHandle = rx->value_handle;

  // Registering the callback is local; enable_notify is what asks the watch
  // to send. Both are needed.
  if (bt_gatt_reg_notifications(m_instance, &BleLink::notificationCallback) != 0) return retryDiscover("notify setup");
  if (bt_gatt_enable_notify(m_instance, rx, 1) != 0) return retryDiscover("notify request");

  const int mtu = bt_gatt_get_mtu(m_instance);
  m_mtu = mtu >= 23 ? mtu : 23;
  m_state = Ready;
  qDebug() << "BLE ready, MTU" << m_mtu;
  emit detail("Connected over Bluetooth LE");
  emit stateChanged(true);
}

void BleLink::onServiceDisconnected(int instance, int reason) {
  if (instance != m_instance || (m_state != Ready && m_state != Discovering)) return;
  m_instance = -1;  // already gone, nothing to disconnect
  drop("Bluetooth LE disconnected: " + errnoText(reason));
}

void BleLink::drop(const QString& why) {
  qWarning() << why;
  m_connectTimeout.stop();
  if (m_instance >= 0) bt_gatt_disconnect_instance(m_instance);
  const bool wasReady = m_state == Ready;
  m_instance = -1;
  m_txHandle = 0;
  m_rxHandle = 0;
  m_outbox.clear();
  m_state = Scanning;  // the next tick scans again
  emit detail(why);
  if (wasReady) emit stateChanged(false);
}

void BleLink::onNotification(int instance, int handle, const QByteArray& value) {
  if (instance == m_instance && handle == m_rxHandle) emit received(value);
}

void BleLink::write(const QByteArray& chunk) {
  if (m_state != Ready) return;
  if (m_outbox.size() >= kMaxQueuedChunks) return drop("Bluetooth LE is not accepting data");
  m_outbox.append(chunk);
  if (m_outbox.size() == 1) flush();
}

void BleLink::flush() {
  while (m_state == Ready && !m_outbox.isEmpty()) {
    const QByteArray& chunk = m_outbox.first();
    const int rc = bt_gatt_write_value_noresp(m_instance, m_txHandle, 0,
                                              reinterpret_cast<const uint8_t*>(chunk.constData()), chunk.size());
    if (rc < 0) {
      if (errno == EBUSY || errno == EAGAIN) {
        QTimer::singleShot(kRetryMs, this, SLOT(flush()));
        return;
      }
      drop("Bluetooth LE write failed: " + errnoText(errno));
      return;
    }
    m_outbox.removeFirst();
  }
}

// --- libbtapi threads --------------------------------------------------------

void BleLink::advertCallback(const char* bdaddr, int8_t rssi, const char* data, int len, void*) {
  // Filter here: every advertisement nearby arrives, most from other devices.
  if (!s_instance || !bdaddr || !advertisesSable(reinterpret_cast<const uint8_t*>(data), len)) return;
  QMetaObject::invokeMethod(s_instance, "onAdvert", Qt::QueuedConnection, Q_ARG(QString, QString::fromLatin1(bdaddr)),
                            Q_ARG(int, rssi));
}

void BleLink::advertExtCallback(const char* bdaddr, int8_t rssi, bt_le_advert_packet_event_t, const char* data, int len,
                                void* userData) {
  advertCallback(bdaddr, rssi, data, len, userData);
}

void BleLink::connectedCallback(const char* bdaddr, const char* service, int instance, int err, uint16_t, uint16_t,
                                uint16_t, void*) {
  if (!s_instance || !bdaddr || !sameUuid(service, SABLE_BLE_SERVICE_UUID)) return;
  QMetaObject::invokeMethod(s_instance, "onServiceConnected", Qt::QueuedConnection,
                            Q_ARG(QString, QString::fromLatin1(bdaddr)), Q_ARG(int, instance), Q_ARG(int, err));
}

void BleLink::disconnectedCallback(const char*, const char*, int instance, int reason, void*) {
  if (!s_instance) return;
  QMetaObject::invokeMethod(s_instance, "onServiceDisconnected", Qt::QueuedConnection, Q_ARG(int, instance),
                            Q_ARG(int, reason));
}

void BleLink::notificationCallback(int instance, uint16_t handle, const uint8_t* val, uint16_t len, void*) {
  if (!s_instance || !val || len == 0) return;
  QMetaObject::invokeMethod(s_instance, "onNotification", Qt::QueuedConnection, Q_ARG(int, instance),
                            Q_ARG(int, handle), Q_ARG(QByteArray, QByteArray(reinterpret_cast<const char*>(val), len)));
}
