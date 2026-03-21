QT       += core gui
QT       += network
QT       += sql   # D2：SQLite 持久化用户表和消息历史
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    UserManager.cpp \
    WorkerThread.cpp \
    main.cpp \
    mainwindow.cpp \
    server.cpp

HEADERS += \
    UserManager.h \
    WorkerThread.h \
    mainwindow.h \
    server.h

FORMS += \
    mainwindow.ui \
    server.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
