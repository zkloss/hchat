QT       += core gui widgets network websockets multimedia
TEMPLATE = app
CONFIG   += c++17
TARGET   = hchat

# Lets the client find project-local config/assets when launched from a build directory (e.g. Qt Creator)
DEFINES  += HCHAT_SOURCE_DIR=\\\"$$PWD\\\"

SOURCES += \
    src/core/appsettings.cpp \
    src/core/backendservice.cpp \
    src/main.cpp \
    src/core/networkclient.cpp \
    src/ui/auth/loginwindow.cpp \
    src/ui/auth/registerwindow.cpp \
    src/ui/main/mainwindow.cpp \
    src/ui/main/chatwidget.cpp \
    src/ui/main/discoverpage.cpp \
    src/ui/main/friendslist.cpp \
    src/ui/main/momentspage.cpp \
    src/ui/main/settingswindow.cpp

HEADERS += \
    src/core/appsettings.h \
    src/core/backendservice.h \
    src/core/networkclient.h \
    src/ui/auth/loginwindow.h \
    src/ui/auth/registerwindow.h \
    src/ui/main/mainwindow.h \
    src/ui/main/chatwidget.h \
    src/ui/main/discoverpage.h \
    src/ui/main/friendslist.h \
    src/ui/main/momentspage.h \
    src/ui/main/settingswindow.h \
    src/models/models.h \
    src/ui/common/theme.h

RESOURCES += \
    assets.qrc

FORMS += \
    ui/auth/loginwindow.ui \
    ui/auth/registerwindow.ui \
    ui/main/chatwidget.ui \
    ui/main/discoverpage.ui \
    ui/main/friendslist.ui \
    ui/main/mainwindow.ui \
    ui/main/settingswindow.ui
