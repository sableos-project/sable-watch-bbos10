#ifndef SABLE_LOGFILE_HPP
#define SABLE_LOGFILE_HPP

#include <QtGlobal>
#include <cstdio>
#include <ctime>

// Logs in shared storage (needs the access_shared permission), so a failed
// connection can be read in the phone's file manager. BB10 hides stderr
// inside the app sandbox.
#define SABLE_SERVICE_LOG "/accounts/1000/shared/documents/sable-watch-service-log.txt"
#define SABLE_UI_LOG "/accounts/1000/shared/documents/sable-watch-ui-log.txt"

inline void sableLogMessage(QtMsgType type, const char* msg) {
  const char* level = type == QtDebugMsg ? "DBG" : (type == QtWarningMsg ? "WRN" : "ERR");
  char stamp[16] = "";
  const std::time_t now = std::time(NULL);
  std::tm local;
  if (localtime_r(&now, &local)) std::strftime(stamp, sizeof(stamp), "%H:%M:%S", &local);
  std::fprintf(stderr, "%s [%s] %s\n", stamp, level, msg);
}

// "w" starts a fresh log on each launch, so it never grows without bound.
inline void sableOpenLog(const char* path) {
  if (std::freopen(path, "w", stderr)) std::setvbuf(stderr, NULL, _IOLBF, 0);
}

#endif
