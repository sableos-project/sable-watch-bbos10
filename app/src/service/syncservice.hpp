#ifndef SABLE_SYNCSERVICE_HPP
#define SABLE_SYNCSERVICE_HPP

#include <QObject>
#include <QTimer>
#include <QUdpSocket>
#include <bb/pim/calendar/CalendarService>

#include "sable_engine.h"
#include "transportmanager.hpp"

// The headless process: keeps the links to the watch up, stores what the
// watch sends and answers the UI (see ../ipc.hpp).
class SyncService : public QObject {
  Q_OBJECT

 public:
  explicit SyncService(QObject* parent = 0);
  virtual ~SyncService();

 private slots:
  void onUiMessage();
  void sendWatchConfig();
  void sendStatus();

 private:
  void handleMediaCommand(const QString& command);

  static void onEnginePacket(sable_msg_type_t type, const uint8_t* payload, uint32_t len, sable_transport_t via,
                             void* userData);
  static void onEngineTx(sable_transport_t via, const uint8_t* data, uint32_t len, void* userData);

  sable_engine_t* m_engine;
  TransportManager* m_transport;
  QUdpSocket m_ipc;
  QTimer m_agendaTimer;
  bb::pim::calendar::CalendarService m_calendar;
};

#endif
