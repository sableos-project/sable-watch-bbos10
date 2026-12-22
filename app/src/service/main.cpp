#include <bb/Application>

#include "../logfile.hpp"
#include "syncservice.hpp"

int main(int argc, char** argv) {
  sableOpenLog(SABLE_SERVICE_LOG);
  bb::Application app(argc, argv);
  qInstallMsgHandler(sableLogMessage);
  qDebug("service started");
  SyncService service;
  return bb::Application::exec();
}
