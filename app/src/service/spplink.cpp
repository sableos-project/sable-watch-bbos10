#include "spplink.hpp"

#include <btapi/btdevice.h>
#include <btapi/btspp.h>
#include <errno.h>
#include <unistd.h>

#include <QDebug>
#include <cstring>

#include "sable_engine.h"

namespace {
const int kFirstRetryMs = 5000;
const int kMaxRetryMs = 60000;
}  // namespace

SppLink::SppLink(QObject* parent) : QThread(parent), m_fd(-1), m_stop(false), m_retryNow(false) {}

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

void SppLink::connectTo(const QString& address) {
  QMutexLocker lock(&m_mutex);
  const bool changed = address != m_address;
  m_address = address;
  m_retryNow = true;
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

QString SppLink::pairedWatch() {
  QString found;
  bt_remote_device_t** devices = bt_disc_retrieve_devices(BT_DISCOVERY_PREKNOWN, 0);
  if (!devices) return found;
  for (int i = 0; devices[i] && found.isEmpty(); ++i) {
    char name[128] = "";
    char address[128] = "";
    if (bt_rdev_get_friendly_name(devices[i], name, sizeof(name)) != 0) continue;
    if (!QString::fromUtf8(name).contains("watch", Qt::CaseInsensitive)) continue;
    if (bt_rdev_get_address(devices[i], address) == 0) found = QString::fromLatin1(address);
  }
  bt_rdev_free_array(devices);
  return found;
}

void SppLink::run() {
  bt_spp_init();
  int retryMs = kFirstRetryMs;
  while (true) {
    QString address;
    {
      QMutexLocker lock(&m_mutex);
      if (m_stop) break;
      m_retryNow = false;
      address = m_address;
    }

    int fd = -1;
    if (!bt_ldev_get_power()) {
      emit detail("Bluetooth is off on this phone");
    } else {
      if (address.isEmpty()) address = pairedWatch();
      if (address.isEmpty()) {
        emit detail("No paired watch. Pair it in Settings, Bluetooth");
      } else {
        QByteArray addr = address.toAscii();
        QByteArray uuid(SABLE_SPP_SERVICE_UUID);
        fd = bt_spp_open(addr.data(), uuid.data(), false);
        if (fd < 0) {
          const int err = errno;
          emit detail(QString("Bluetooth Classic to %1: %2 (%3)").arg(address).arg(strerror(err)).arg(err));
        }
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
