QT       += core gui network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++11

# Windows version definition
win32: DEFINES += _WIN32_WINNT=0x0600

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

# Include paths
INCLUDEPATH += \
    $$PWD/network \
    $$PWD/handles \
    $$PWD/analysis

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    network/ipquerymanager.cpp \
    network/networkmacmanager.cpp \
    network/networkmacwidget.cpp \
    network/networkrepairwidget.cpp \
    handles/handlemanager.cpp \
    analysis/dependencyanalyzer.cpp

HEADERS += \
    mainwindow.h \
    network/ipquerymanager.h \
    network/networkmacmanager.h \
    network/networkmacwidget.h \
    network/networkrepairwidget.h \
    handles/handlemanager.h \
    analysis/dependencyanalyzer.h

FORMS += \
    mainwindow.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

# Windows specific
win32: LIBS += -lpsapi -ladvapi32 -liphlpapi

