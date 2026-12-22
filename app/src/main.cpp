#include <QtCore/qglobal.h>

#include <bb/cascades/Application>

#include "logfile.hpp"
#include "ui/sableapp.hpp"

// UI only. The headless service is a separate program: service/main.cpp.
Q_DECL_EXPORT int main(int argc, char** argv) {
  sableOpenLog(SABLE_UI_LOG);
  bb::cascades::Application app(argc, argv);
  // After Application, which installs its own handler.
  qInstallMsgHandler(sableLogMessage);
  new SableApp(&app);
  return bb::cascades::Application::exec();
}
