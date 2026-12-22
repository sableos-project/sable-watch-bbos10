APP_NAME = SableWatch
TARGET = SableWatch

CONFIG += qt warn_on cascades10
QT += core gui network declarative

DESTDIR = o.le-v7
OBJECTS_DIR = o.le-v7/.obj
MOC_DIR = o.le-v7/.moc
RCC_DIR = o.le-v7/.rcc
UI_DIR = o.le-v7/.ui

# QImage and QPainter draw the charts; cascades10 leaves QtGui out.
INCLUDEPATH += ../engine/include src $$[QT_INSTALL_HEADERS]/QtGui
LIBS += -L$$PWD/lib/armle-v7 -lsable_engine \
        -lbb -lbbsystem -lsocket -lQtGui

HEADERS += \
    src/ipc.hpp \
    src/logfile.hpp \
    src/ui/chartpainter.hpp \
    src/ui/healthmodel.hpp \
    src/ui/sableapp.hpp \
    src/ui/trendchart.hpp

SOURCES += \
    src/main.cpp \
    src/ui/chartpainter.cpp \
    src/ui/healthmodel.cpp \
    src/ui/sableapp.cpp \
    src/ui/trendchart.cpp

OTHER_FILES += \
    bar-descriptor.xml \
    assets/main.qml \
    assets/AppCover.qml \
    assets/Card.qml \
    assets/LinkRow.qml \
    assets/ProgressBar.qml \
    assets/SettingsPage.qml \
    assets/StatTile.qml \
    assets/StatusTitleBar.qml \
    assets/TodayPage.qml \
    assets/TrendsPage.qml \
    assets/WatchPage.qml

QMAKE_LFLAGS += -Wl,--no-undefined
