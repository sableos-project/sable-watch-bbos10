#include "syncservice.hpp"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QSettings>
#include <bb/pim/calendar/CalendarEvent>
#include <bb/pim/calendar/EventSearchParameters>

#include "../ipc.hpp"

namespace {
const int kAgendaMs = 15 * 60 * 1000;
const char* const kOrganization = "aimindseye";
const char* const kApplication = "SableWatch";
}  // namespace

SyncService::SyncService(QObject* parent) : QObject(parent), m_engine(0), m_transport(0) {
  const QString dbPath = QDir::homePath() + "/sable_watch.db";
  m_engine = sable_engine_create(dbPath.toUtf8().constData());
  if (!m_engine) {
    // Health history is lost, but the links still have to work.
    qCritical() << "cannot open" << dbPath << "- using memory instead";
    m_engine = sable_engine_create(":memory:");
  }
  m_transport = new TransportManager(m_engine, this);
  sable_engine_set_callbacks(m_engine, &SyncService::onEnginePacket, &SyncService::onEngineTx, this);
  connect(m_transport, SIGNAL(changed()), this, SLOT(sendStatus()));
  connect(m_transport, SIGNAL(linkUp()), this, SLOT(sendWatchConfig()));

  if (!m_ipc.bind(QHostAddress::LocalHost, kServiceIpcPort)) {
    qCritical() << "another copy of the service is running:" << m_ipc.errorString();
  }
  connect(&m_ipc, SIGNAL(readyRead()), this, SLOT(onUiMessage()));

  m_agendaTimer.setInterval(kAgendaMs);
  connect(&m_agendaTimer, SIGNAL(timeout()), this, SLOT(sendWatchConfig()));
  m_agendaTimer.start();

  m_transport->start(QSettings(kOrganization, kApplication).value("watch/mac").toString());
}

SyncService::~SyncService() {
  delete m_transport;
  sable_engine_destroy(m_engine);
}

void SyncService::onEngineTx(sable_transport_t via, const uint8_t* data, uint32_t len, void* userData) {
  static_cast<SyncService*>(userData)->m_transport->send(via, data, len);
}

void SyncService::onEnginePacket(sable_msg_type_t type, const uint8_t* payload, uint32_t len, sable_transport_t,
                                 void* userData) {
  SyncService* self = static_cast<SyncService*>(userData);
  if (type == SABLE_MSG_MEDIA_CONTROL) {
    self->handleMediaCommand(QString::fromUtf8(reinterpret_cast<const char*>(payload), static_cast<int>(len)));
  } else if (type == SABLE_MSG_HEALTH_BATCH) {
    self->m_ipc.writeDatagram("HEALTH_UPDATED", QHostAddress::LocalHost, kUiIpcPort);
  } else if (type == SABLE_MSG_NOTIF_ACTION) {
    // Not the text itself: the log is in shared storage.
    qWarning("quick reply received, but sending through the Hub is not implemented yet");
  }
}

void SyncService::handleMediaCommand(const QString& command) {
  static const char* const kCommands[][2] = {
      {"next", "msg::next\n"}, {"prev", "msg::previous\n"}, {"pause", "msg::pause\n"}, {"play", "msg::play\n"}};
  for (size_t i = 0; i < sizeof(kCommands) / sizeof(kCommands[0]); ++i) {
    if (!command.contains(kCommands[i][0], Qt::CaseInsensitive)) continue;
    QFile pps("/pps/services/multimedia/mediacontroller/control");
    if (!pps.open(QIODevice::WriteOnly) || pps.write(kCommands[i][1]) < 0) {
      qWarning() << "media control failed:" << pps.errorString();
    }
    return;
  }
}

void SyncService::onUiMessage() {
  while (m_ipc.hasPendingDatagrams()) {
    QByteArray datagram(static_cast<int>(m_ipc.pendingDatagramSize()), '\0');
    m_ipc.readDatagram(datagram.data(), datagram.size());
    const QString msg = QString::fromUtf8(datagram);

    if (msg == "HELLO") {
      sendStatus();
    } else if (msg.startsWith("CONNECT:")) {
      const QString address = msg.mid(8).trimmed();
      QSettings(kOrganization, kApplication).setValue("watch/mac", address);
      m_transport->reconnect(address);
    } else if (msg == "SYNC_NOW") {
      m_transport->refreshLocalIp();
      m_transport->offerWifi();
      sendWatchConfig();
    } else if (msg.startsWith("TEST_NOTIF:")) {
      sable_engine_send_notification(m_engine, "io.github.aimindseye.sablewatch", "BlackBerry",
                                     msg.mid(11).toUtf8().constData(), QDateTime::currentMSecsSinceEpoch() / 1000);
    }
  }
}

void SyncService::sendStatus() {
  const QString status = QString("STATUS:%1:%2:%3:%4:")
                             .arg(m_transport->isBleConnected() ? 1 : 0)
                             .arg(m_transport->isSppConnected() ? 1 : 0)
                             .arg(m_transport->isWifiConnected() ? 1 : 0)
                             .arg(m_transport->localIp()) +
                         m_transport->lastDetail();
  m_ipc.writeDatagram(status.toUtf8(), QHostAddress::LocalHost, kUiIpcPort);
}

void SyncService::sendWatchConfig() {
  QSettings settings(kOrganization, kApplication);
  const QByteArray city1 = settings.value("clock/city1", "Jersey City").toString().toUtf8();
  const QByteArray zone1 = settings.value("clock/tz1", "America/New_York").toString().toUtf8();
  const QByteArray city2 = settings.value("clock/city2", "London").toString().toUtf8();
  const QByteArray zone2 = settings.value("clock/tz2", "Europe/London").toString().toUtf8();
  const QByteArray city3 = settings.value("clock/city3", "Tokyo").toString().toUtf8();
  const QByteArray zone3 = settings.value("clock/tz3", "Asia/Tokyo").toString().toUtf8();

  QByteArray nextTitle;
  qint64 nextStart = 0;
  bb::pim::calendar::EventSearchParameters params;
  const QDateTime now = QDateTime::currentDateTime();
  params.setStart(now);
  params.setEnd(now.addDays(2));
  params.setLimit(5);
  bb::pim::calendar::Result::Type result = bb::pim::calendar::Result::Success;
  const QList<bb::pim::calendar::CalendarEvent> events = m_calendar.events(params, &result);
  if (result == bb::pim::calendar::Result::Success && !events.isEmpty()) {
    nextTitle = events.first().subject().toUtf8();
    nextStart = events.first().startTime().toMSecsSinceEpoch() / 1000;
  }

  sable_engine_send_watch_config(m_engine, city1.constData(), zone1.constData(), city2.constData(), zone2.constData(),
                                 city3.constData(), zone3.constData(), nextTitle.constData(), nextStart);
}
