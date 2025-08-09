#-------------------------------------------------#
# Project created by QtCreator 2023-xx-xxTxx:xx:xx #
#-------------------------------------------------#

QT       += core gui charts sql

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = StockTradingRecorder
TEMPLATE = app

# The following define makes your compiler emit warnings if you use
# any Qt feature that has been marked deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

# 设置头文件搜索路径
INCLUDEPATH += $$PWD/include

SOURCES += \
    src/main.cpp \
    src/mainwindow.cpp \
    src/stockmanager.cpp \
    src/databasemanager.cpp \
    src/stockdialog.cpp \
    src/transactiondialog.cpp \
    src/transactionmanager.cpp \
    src/statisticsmanager.cpp \
    src/backupmanager.cpp \
    src/usermanager.cpp \
    src/statisticsdialog.cpp \
    src/backupdialog.cpp \
    src/userdialog.cpp

HEADERS += \
    include/mainwindow.h \
    include/stockmanager.h \
    include/databasemanager.h \
    include/stockdialog.h \
    include/transactiondialog.h \
    include/transactionmanager.h \
    include/statisticsmanager.h \
    include/backupmanager.h \
    include/usermanager.h \
    include/statisticsdialog.h \
    include/backupdialog.h \
    include/userdialog.h

FORMS += \
    ui/mainwindow.ui \
    ui/stockdialog.ui \
    ui/transactiondialog.ui \
    ui/statisticsdialog.ui \
    ui/backupdialog.ui \
    ui/userdialog.ui

RESOURCES += \
    resources.qrc

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

# Database configuration
DEFINES += DATABASE_PATH="$$PWD/stock_trading.db"