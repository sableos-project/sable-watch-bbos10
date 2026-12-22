APP_NAME = SableWatch
TARGET = SableWatch

CONFIG += qt warn_on cascades10
QT += core gui network declarative

DESTDIR = o.le-v7
OBJECTS_DIR = o.le-v7/.obj
MOC_DIR = o.le-v7/.moc
RCC_DIR = o.le-v7/.rcc
UI_DIR = o.le-v7/.ui

INCLUDEPATH += ../engine/include src
LIBS += -L$$PWD/lib/armle-v7 -lsable_engine \
        -lbb -lbbsystem -lsocket

HEADERS += \
    src/ipc.hpp \
    src/logfile.hpp \
    src/ui/sableapp.hpp

SOURCES += \
    src/main.cpp \
    src/ui/sableapp.cpp

OTHER_FILES += \
    bar-descriptor.xml \
    assets/main.qml \
    assets/AppCover.qml \
    assets/LinkRow.qml \
    assets/StatTile.qml

QMAKE_LFLAGS += -Wl,--no-undefined
