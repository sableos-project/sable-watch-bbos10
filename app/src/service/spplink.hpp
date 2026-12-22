#ifndef SABLE_SPPLINK_HPP
#define SABLE_SPPLINK_HPP

#include <QByteArray>
#include <QMutex>
#include <QString>
#include <QThread>
#include <QWaitCondition>

// Bluetooth Classic link: a serial port (RFCOMM) connection to the paired
// watch, which listens on SABLE_SPP_SERVICE_UUID.
//
// Opening and reading block, so they run on this thread; it reconnects by
// itself with a growing delay. Signals reach the Qt thread queued.
class SppLink : public QThread {
  Q_OBJECT

 public:
  explicit SppLink(QObject* parent = 0);
  virtual ~SppLink();

  // The watch's Bluetooth address, or empty to use the paired device whose
  // name contains "watch". Also ends a pending wait and connects at once.
  void connectTo(const QString& address);
  bool write(const QByteArray& frame);
  void shutdown();

 signals:
  void stateChanged(bool connected);
  void received(const QByteArray& bytes);
  void detail(const QString& text);

 protected:
  virtual void run();

 private:
  static QString pairedWatch();
  void readUntilClosed(int fd);

  QMutex m_mutex;  // guards everything below
  QWaitCondition m_wake;
  QString m_address;
  int m_fd;
  bool m_stop;
  bool m_retryNow;
};

#endif
