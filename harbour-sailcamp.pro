TARGET = harbour-sailcamp

CONFIG += sailfishapp sailfishapp_i18n c++11
QT += network multimedia dbus sql
PKGCONFIG += sailfishwebengine

SOURCES += \
    src/main.cpp \
    src/BandcampApi.cpp \
    src/EpisodeModel.cpp \
    src/Episode.cpp \
    src/TrackModel.cpp \
    src/Player.cpp \
    src/AppSettings.cpp \
    src/Session.cpp

HEADERS += \
    src/BandcampApi.h \
    src/EpisodeModel.h \
    src/Episode.h \
    src/TrackModel.h \
    src/Player.h \
    src/AppSettings.h \
    src/Session.h

DISTFILES += \
    qml/harbour-sailcamp.qml \
    qml/cover/CoverPage.qml \
    qml/pages/EpisodesPage.qml \
    qml/pages/EpisodePage.qml \
    qml/pages/PlayerPage.qml \
    qml/pages/LoginPage.qml \
    webengine/SailcampCookies.manifest \
    webengine/SailcampCookies.js \
    qml/components/MiniPlayer.qml \
    qml/components/PlayerControls.qml \
    qml/components/Mpris.qml \
    rpm/harbour-sailcamp.spec \
    translations/*.ts \
    harbour-sailcamp.desktop

# Privileged Gecko component for reading the login cookies (see src/Session.cpp).
# Kept outside qml/ so lupdate does not try to parse its ES6 code.
webengine.files = webengine/SailcampCookies.manifest webengine/SailcampCookies.js
webengine.path = /usr/share/$${TARGET}/webengine
INSTALLS += webengine

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172

TRANSLATIONS += translations/harbour-sailcamp-pl.ts
