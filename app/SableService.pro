# Headless sync service: a plain executable, with no Cascades and no GUI.
TEMPLATE = app
TARGET = SableWatchService

CONFIG += qt warn_on
QT = core network

DESTDIR = o.le-v7
OBJECTS_DIR = o.le-v7/.obj
MOC_DIR = o.le-v7/.moc

INCLUDEPATH += ../engine/include src src/service $$(QNX_TARGET)/usr/include/bb1
LIBS += -L$$PWD/lib/armle-v7 -lsable_engine \
        -L$$(QNX_TARGET)/armle-v7/usr/lib/bb1 \
        -lbtapi -lbb -lbbpim -lsocket

QMAKE_LFLAGS += -Wl,--no-undefined -Wl,-rpath,/usr/lib/bb1

HEADERS += \
    src/ipc.hpp \
    src/logfile.hpp \
    src/service/blelink.hpp \
    src/service/spplink.hpp \
    src/service/syncservice.hpp \
    src/service/transportmanager.hpp

SOURCES += \
    src/service/main.cpp \
    src/service/blelink.cpp \
    src/service/spplink.cpp \
    src/service/syncservice.cpp \
    src/service/transportmanager.cpp
