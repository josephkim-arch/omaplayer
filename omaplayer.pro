QT += core gui qml quick quickcontrols2 dbus
!versionAtLeast(QT_VERSION, 6.4): error("OmaPlayer requires Qt 6.4 or newer")

CONFIG += c++17 release link_pkgconfig qtquickcompiler
PKGCONFIG += mpv
TARGET = omaplayer
TEMPLATE = app

# The one place the version lives; bin/release bumps it.
VERSION = 1.6.1
DEFINES += OMAPLAYER_VERSION=\\\"$$VERSION\\\"

# A version bump changes main's compiler flags, which make doesn't track.
versionObject.target = main.o
versionObject.depends = $$PWD/omaplayer.pro
QMAKE_EXTRA_TARGETS += versionObject

HEADERS += \
    src/actions.h \
    src/desktop.h \
    src/filepicker.h \
    src/mpris.h \
    src/player.h \
    src/portalfilepicker.h \
    src/sami.h \
    src/subtitles.h \
    src/textencoding.h \
    src/settings.h \
    src/theme.h \
    src/clipsaver.h \
    src/music.h \
    src/thumbnailer.h \
    src/timing.h \
    src/translator.h \
    src/videorenderer.h

SOURCES += \
    src/main.cpp \
    src/actions.cpp \
    src/desktop.cpp \
    src/mpris.cpp \
    src/player.cpp \
    src/portalfilepicker.cpp \
    src/sami.cpp \
    src/subtitles.cpp \
    src/textencoding.cpp \
    src/settings.cpp \
    src/theme.cpp \
    src/clipsaver.cpp \
    src/music.cpp \
    src/thumbnailer.cpp \
    src/translator.cpp \
    src/videorenderer.cpp

RESOURCES += src/resources.qrc
