#ifndef APPSETTINGS_H
#define APPSETTINGS_H

class QSettings;

// The app's settings file. Sailjail only lets the app write inside
// ~/.config/<OrganizationName>/<ApplicationName>/ - a default QSettings would use
// ~/.config/com.koszala/sailcamp.conf, next to that directory, and every write would
// fail silently.
QSettings &appSettings();

#endif
