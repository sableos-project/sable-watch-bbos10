#include "spplink.hpp"

#include <btapi/btdevice.h>
#include <btapi/btspp.h>
#include <errno.h>
#include <unistd.h>

#include <QDebug>
#include <QSettings>
#include <cstring>

#include "sable_engine.h"

namespace {
const int kFirstRetryMs = 5000;
const int kMaxRetryMs = 60000;

QString errnoText(int err) { return QString("%1 (%2)").arg(QString::fromLatin1(strerror(err))).arg(err); }

// The address of a device in one of the phone's lists: the wanted one, or
// without that the first whose name contains "watch".
QString findWatch(int list, const QString& wanted) {
  QString found;
  bt_remote_device_t** devices = bt_disc_retrieve_devices(list, 0);
  if (!devices) return found;
  for (int i = 0; devices[i] && found.isEmpty(); ++i) {
    char name[128] = "";
    char address[128] = "";
    if (bt_rdev_get_address(devices[i], address) != 0) continue;
    bt_rdev_get_friendly_name(devices[i], name, sizeof(name));
    const bool matches = wanted.isEmpty() ? QString::fromUtf8(name).contains("watch", Qt::CaseInsensitive)
                                          : wanted.compare(QString::fromLatin1(address), Qt::CaseInsensitive) == 0;
    if (matches) found = QString::fromLatin1(address);
  }
  bt_rdev_free_array(devices);
  return found;
}

// For the app to show.
void saveName(QByteArray address) {
  bt_remote_device_t* device = bt_rdev_get_device(address.data());
  if (!device) return;
  char name[128] = "";
  if (bt_rdev_get_friendly_name(device, name, sizeof(name)) == 0 && name[0] != '\0') {
    QSettings("aimindseye", "SableWatch").setValue("watch/name", QString::fromUtf8(name));
  }
  bt_rdev_free(device);
}
}  // namespace

SppLink::SppLink(QObject* parent) : QThread(parent), m_fd(-1), m_stop(false), m_retryNow(false), m_mayPair(false) {}

SppLink::~SppLink() { shutdown(); }

void SppLink::shutdown() {
  {
    QMutexLocker lock(&m_mutex);
    m_stop = true;
    if (m_fd >= 0) bt_spp_close(m_fd);  // makes the blocked read() return
    m_fd = -1;
    m_wake.wakeAll();
  }
  // bt_spp_open() cannot be interrupted; do not hold up exit for it.
  if (!wait(3000)) terminate();
}

void SppLink::connectTo(const QString& address, bool mayPair) {
  QMutexLocker lock(&m_mutex);
  const bool changed = address != m_address;
  m_address = address;
  m_retryNow = true;
  if (mayPair) m_mayPair = true;
  if (changed && m_fd >= 0) {
    bt_spp_close(m_fd);
    m_fd = -1;
  }
  m_wake.wakeAll();
}

bool SppLink::write(const QByteArray& frame) {
  QMutexLocker lock(&m_mutex);
  int done = 0;
  while (m_fd >= 0 && done < frame.size()) {
    const ssize_t n = ::write(m_fd, frame.constData() + done, static_cast<size_t>(frame.size() - done));
    if (n <= 0) {
      if (n < 0 && errno == EINTR) continue;
      qWarning() << "Bluetooth Classic write failed:" << strerror(errno);
      bt_spp_close(m_fd);  // the reader notices and reconnects
      m_fd = -1;
      return false;
    }
    done += static_cast<int>(n);
  }
  return done == frame.size();
}

// Looks for the watch and pairs it. Blocks until the user has answered on both
// devices. Returns its address, or nothing if that failed.
QString SppLink::pairWatch(const QString& wanted) {
  QString address = wanted;
  if (address.isEmpty()) {
    emit detail("Searching for the watch. Tap Make discoverable on it");
    if (bt_disc_start_inquiry(BT_INQUIRY_GIAC) != 0) {
      emit detail("Bluetooth search failed: " + errnoText(errno));
      return QString();
    }
    address = findWatch(BT_DISCOVERY_CACHED, QString());
    if (address.isEmpty()) {
      emit detail("No watch found. Tap Make discoverable on it, then Connect here");
      return QString();
    }
  }

  bt_remote_device_t* device = bt_rdev_get_device(address.toAscii().constData());
  if (!device) {
    emit detail(QString("Cannot pair with %1: %2").arg(address).arg(errnoText(errno)));
    return QString();
  }
  emit detail(QString("Pairing with %1. Confirm the code on both devices").arg(address));
  const int rc = bt_rdev_pair(device);
  const int err = errno;
  bt_rdev_free(device);
  if (rc != 0) {
    emit detail(QString("Pairing with %1 failed: %2").arg(address).arg(errnoText(err)));
    return QString();
  }
  emit detail("Paired with " + address);
  return address;
}

void SppLink::run() {
  bt_spp_init();
  int retryMs = kFirstRetryMs;
  while (true) {
    QString wanted;
    bool mayPair = false;
    {
      QMutexLocker lock(&m_mutex);
      if (m_stop) break;
      m_retryNow = false;
      wanted = m_address;
      mayPair = m_mayPair;
      m_mayPair = false;
    }

    int fd = -1;
    if (!bt_ldev_get_power()) {
      emit detail("Bluetooth is off on this phone");
    } else {
      // Dialling a device that is not paired only gives a vague ENODATA.
      QString address = findWatch(BT_DISCOVERY_PREKNOWN, wanted);
      if (address.isEmpty() && mayPair) {
        emit pairing(true);
        address = pairWatch(wanted);
        emit pairing(false);
      } else if (address.isEmpty()) {
        emit detail("The watch is not paired. Tap Connect on the Watch tab");
      }
      if (!address.isEmpty()) {
        QByteArray addr = address.toAscii();
        QByteArray uuid(SABLE_SPP_SERVICE_UUID);
        fd = bt_spp_open(addr.data(), uuid.data(), false);
        if (fd >= 0) saveName(addr);
        if (fd < 0) emit detail(QString("Bluetooth Classic to %1: %2").arg(address).arg(errnoText(errno)));
      }
    }

    if (fd >= 0) {
      {
        QMutexLocker lock(&m_mutex);
        if (m_stop) {
          bt_spp_close(fd);
          break;
        }
        m_fd = fd;
      }
      retryMs = kFirstRetryMs;
      emit detail("Connected over Bluetooth Classic");
      emit stateChanged(true);
      readUntilClosed(fd);
      emit stateChanged(false);
      emit detail("Bluetooth Classic disconnected");
    }

    QMutexLocker lock(&m_mutex);
    if (!m_stop && !m_retryNow) m_wake.wait(&m_mutex, retryMs);
    retryMs = m_retryNow ? kFirstRetryMs : qMin(retryMs * 2, kMaxRetryMs);
  }
}

void SppLink::readUntilClosed(int fd) {
  char buffer[1024];
  while (true) {
    const ssize_t n = ::read(fd, buffer, sizeof(buffer));
    if (n > 0) {
      emit received(QByteArray(buffer, static_cast<int>(n)));
    } else if (n == 0 || errno != EINTR) {
      break;
    }
  }
  QMutexLocker lock(&m_mutex);
  if (m_fd == fd) {  // not already closed by write(), connectTo() or shutdown()
    bt_spp_close(fd);
    m_fd = -1;
  }
}
