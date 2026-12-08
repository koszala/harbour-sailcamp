#include "AppSettings.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

QSettings &appSettings()
{
    static QSettings *s = [] {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QDir().mkpath(dir);
        return new QSettings(dir + QStringLiteral("/sailcamp.conf"), QSettings::IniFormat);
    }();
    return *s;
}
