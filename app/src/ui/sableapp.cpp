#include "sableapp.hpp"

#include <QDebug>
#include <QDir>
#include <QHostAddress>
#include <QSettings>
#include <QStringList>
#include <bb/cascades/AbstractPane>
#include <bb/cascades/Application>
#include <bb/cascades/Container>
#include <bb/cascades/QmlDocument>
#include <bb/cascades/SceneCover>
#include <bb/system/InvokeRequest>
#include <bb/system/InvokeTargetReply>

#include "../ipc.hpp"
#include "healthmodel.hpp"
#include "trendchart.hpp"

using namespace bb::cascades;

namespace {
const int kHelloMs = 3000;
const int kServiceSilentMs = 8000;
}  // namespace

SableApp::SableApp(Application* app)
    : QObject(app), m_engine(0), m_health(0), m_serviceRunning(false), m_ble(false), m_spp(false), m_wifi(false) {
  m_engine = sable_engine_create((QDir::homePath() + "/sable_watch.db").toUtf8().constData());
  m_health = new HealthModel(m_engine, this);
  readWatchName();
  m_watchMac = QSettings("aimindseye", "SableWatch").value("watch/mac").toString();
  m_detail = tr("Starting the sync service");

  if (!m_ipc.bind(QHostAddress::LocalHost, kUiIpcPort)) qWarning() << "UI port:" << m_ipc.errorString();
  connect(&m_ipc, SIGNAL(readyRead()), this, SLOT(onServiceMessage()));
  m_hello.setInterval(kHelloMs);
  connect(&m_hello, SIGNAL(timeout()), this, SLOT(onHelloTimer()));
  m_hello.start();

  startService();

  qmlRegisterType<TrendChart>("sable", 1, 0, "TrendChart");
  QmlDocument* qml = QmlDocument::create("asset:///main.qml").parent(this);
  qml->setContextProperty("sable", this);
  qml->setContextProperty("health", m_health);
  app->setScene(qml->createRootObject<AbstractPane>());

  // Active Frame on the home screen.
  QmlDocument* coverQml = QmlDocument::create("asset:///AppCover.qml").parent(this);
  coverQml->setContextProperty("health", m_health);
  app->setCover(SceneCover::create().content(coverQml->createRootObject<Container>()));
}

SableApp::~SableApp() {
  delete m_health;  // it uses the engine
  sable_engine_destroy(m_engine);
}

QString SableApp::linkName() const {
  // The order in which the engine picks a link.
  if (m_wifi) return tr("Wi-Fi");
  if (m_spp) return tr("Bluetooth");
  if (m_ble) return tr("Bluetooth LE");
  return QString();
}

// The service saves the name when it connects over Bluetooth.
void SableApp::readWatchName() {
  m_watchName = QSettings("aimindseye", "SableWatch").value("watch/name").toString();
  if (m_watchName.isEmpty()) m_watchName = tr("Your watch");
}

void SableApp::startService() {
  m_lastHeard.start();
  bb::system::InvokeRequest request;
  request.setTarget("io.github.aimindseye.sablewatch.service");
  // Not bb.action.system.STARTED: that one belongs to the system, at boot.
  request.setAction("io.github.aimindseye.sablewatch.START");
  request.setMimeType("text/plain");
  request.setData("start");
  bb::system::InvokeTargetReply* reply = m_invoke.invoke(request);
  if (!reply) {
    m_detail = tr("The sync service could not be started");
    return;
  }
  reply->setParent(this);
  connect(reply, SIGNAL(finished()), this, SLOT(onInvokeFinished()));
}

void SableApp::onInvokeFinished() {
  bb::system::InvokeTargetReply* reply = qobject_cast<bb::system::InvokeTargetReply*>(sender());
  if (!reply) return;
  if (reply->error() != bb::system::InvokeReplyError::None) {
    qWarning() << "service start failed, invoke error" << reply->error();
    if (!m_serviceRunning) {
      m_detail = tr("The sync service could not be started (error %1)").arg(reply->error());
      emit connectionChanged();
    }
  }
  reply->deleteLater();
}

void SableApp::onHelloTimer() {
  send("HELLO");
  if (m_lastHeard.elapsed() < kServiceSilentMs) return;
  if (m_serviceRunning) {
    m_serviceRunning = m_ble = m_spp = m_wifi = false;
    m_detail = tr("The sync service stopped; starting it again");
    emit connectionChanged();
  }
  startService();
}

void SableApp::send(const QByteArray& msg) { m_ipc.writeDatagram(msg, QHostAddress::LocalHost, kServiceIpcPort); }

void SableApp::connectWatch(const QString& mac) {
  m_watchMac = mac.trimmed().toUpper();
  emit watchMacChanged();
  send("CONNECT:" + m_watchMac.toUtf8());
}

void SableApp::syncNow() {
  send("SYNC_NOW");
  m_health->refresh();
}

void SableApp::sendTestNotification() { send("TEST_NOTIF:Test alert from your BlackBerry"); }

void SableApp::onServiceMessage() {
  while (m_ipc.hasPendingDatagrams()) {
    QByteArray datagram(static_cast<int>(m_ipc.pendingDatagramSize()), '\0');
    m_ipc.readDatagram(datagram.data(), datagram.size());
    const QString msg = QString::fromUtf8(datagram);
    m_lastHeard.restart();

    if (msg == "HEALTH_UPDATED") {
      m_health->refresh();
    } else if (msg.startsWith("STATUS:")) {
      const QStringList parts = msg.split(':');
      if (parts.size() < 6) continue;
      m_serviceRunning = true;
      m_ble = parts[1] == "1";
      m_spp = parts[2] == "1";
      m_wifi = parts[3] == "1";
      readWatchName();
      m_phoneIp = parts[4];
      m_detail = msg.section(':', 5);  // may itself contain colons
      emit connectionChanged();
    }
  }
}
