#include "Session.h"
#include "AppSettings.h"
#include "BandcampApi.h"

#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSet>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

namespace {
const char *const kCookiesKey = "session/cookies";
const char *const kFanIdKey = "session/fanId";
const char *const kUsernameKey = "session/username";
const char *const kClearWebCookiesKey = "session/clearWebCookies";
// Written by 0.1.0-7..9; the identity value turned out to be stable per account, so a
// logged-out fingerprint would also block the next login. Only removed now.
const char *const kRevokedIdentityKey = "session/revokedIdentity";

QNetworkCookie cookieFromGecko(const QVariantMap &c)
{
    QNetworkCookie cookie(c.value(QStringLiteral("name")).toString().toUtf8(),
                          c.value(QStringLiteral("value")).toString().toUtf8());
    cookie.setDomain(c.value(QStringLiteral("host")).toString()); // ".bandcamp.com" or host-only
    cookie.setPath(c.value(QStringLiteral("path")).toString());
    cookie.setSecure(c.value(QStringLiteral("isSecure")).toBool());
    cookie.setHttpOnly(c.value(QStringLiteral("isHttpOnly")).toBool());
    const qint64 expiry = static_cast<qint64>(c.value(QStringLiteral("expiry")).toDouble());
    if (expiry > 0)
        cookie.setExpirationDate(QDateTime::fromMSecsSinceEpoch(expiry * 1000, Qt::UTC));
    return cookie;
}

QByteArray identityOf(const QList<QNetworkCookie> &cookies)
{
    for (const QNetworkCookie &c : cookies) {
        if (c.name() == "identity")
            return c.value();
    }
    return QByteArray();
}
}

Session::Session(QObject *parent)
    : QObject(parent)
{
    appSettings().remove(QLatin1String(kRevokedIdentityKey));
    loadStoredSession();
}

void Session::webLogoutDone()
{
    qInfo() << "Session: WebView logout done";
    setClearPending(false);
    readCookieDatabase();
}

// --- WebView side ----------------------------------------------------------------------------
//
// The QML WebView starts Gecko itself with the default profile in CacheLocation
// (~/.cache/<org>/<app>, allowed by Sailjail); its cookie store is .mozilla/cookies.sqlite.
// The "identity" cookie is HttpOnly, so page JavaScript cannot read it - but it is a
// persistent cookie and Gecko writes it to that database right after login.
// (A privileged Gecko component registered via WebEngine::addComponentManifest() was
// tried first and never answered on SFOS 5.1 / Gecko ESR 91.)

QString Session::cookieDatabasePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/.mozilla/cookies.sqlite");
}

void Session::prepareLogin()
{
    if (m_geckoStarted)
        return;
    // Logged out earlier: Gecko is not running yet, so its cookie store can be deleted
    // and the login page starts with a clean profile.
    if (clearPending())
        removeCookieDatabase();
    m_geckoStarted = true; // the login page's WebView keeps Gecko alive from now on
}

void Session::requestCookies()
{
    readCookieDatabase();
}

void Session::readCookieDatabase()
{
    const QString path = cookieDatabasePath();
    if (!QFile::exists(path)) {
        setDiagnostics(QStringLiteral("cookies.sqlite: not created yet"));
        return;
    }
    QList<QNetworkCookie> cookies;
    QString error;
    const QString connection = QStringLiteral("sailcamp-gecko-cookies");
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        db.setDatabaseName(path);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=500"));
        if (!db.open()) {
            error = db.lastError().text();
        } else {
            QSqlQuery q(db);
            if (!q.exec(QStringLiteral(
                    "SELECT name, value, host, path, expiry, isSecure, isHttpOnly, originAttributes "
                    "FROM moz_cookies WHERE host = 'bandcamp.com' OR host LIKE '%.bandcamp.com' "
                    "ORDER BY creationTime DESC"))) {
                error = q.lastError().text();
            }
            while (q.next()) {
                if (q.value(7).toString().contains(QLatin1String("privateBrowsingId=1")))
                    continue;
                QVariantMap c;
                c.insert(QStringLiteral("name"), q.value(0));
                c.insert(QStringLiteral("value"), q.value(1));
                c.insert(QStringLiteral("host"), q.value(2));
                c.insert(QStringLiteral("path"), q.value(3));
                c.insert(QStringLiteral("expiry"), q.value(4));
                c.insert(QStringLiteral("isSecure"), q.value(5).toInt() != 0);
                c.insert(QStringLiteral("isHttpOnly"), q.value(6).toInt() != 0);
                cookies.append(cookieFromGecko(c));
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connection);

    if (!error.isEmpty()) {
        qWarning() << "Session: cannot read" << path << ":" << error;
        setDiagnostics(QStringLiteral("cookies.sqlite: ") + error);
        return;
    }
    handleCookies(cookies, QStringLiteral("cookies.sqlite"));
}

void Session::removeCookieDatabase()
{
    const QString path = cookieDatabasePath();
    bool ok = true;
    for (const QString &suffix : { QString(), QStringLiteral("-wal"), QStringLiteral("-shm") }) {
        if (QFile::exists(path + suffix))
            ok = QFile::remove(path + suffix) && ok;
    }
    qInfo() << "Session: removed WebView cookie database:" << ok;
    if (ok)
        setClearPending(false);
}

bool Session::clearPending() const
{
    return appSettings().value(QLatin1String(kClearWebCookiesKey)).toBool();
}

void Session::setClearPending(bool pending)
{
    QSettings &s = appSettings();
    if (pending == clearPending())
        return;
    if (pending)
        s.setValue(QLatin1String(kClearWebCookiesKey), true);
    else
        s.remove(QLatin1String(kClearWebCookiesKey));
    s.sync();
    emit webLogoutPendingChanged();
}

QUrl Session::logoutUrl() const
{
    return BandcampApi::instance()->logoutUrl();
}

void Session::handleCookies(const QList<QNetworkCookie> &all, const QString &source)
{
    // After a logout the WebView profile still holds the old session until the login page
    // has run bandcamp.com/logout in it (webLogoutDone()); ignore cookies until then.
    if (clearPending()) {
        setDiagnostics(QStringLiteral("%1: waiting for the WebView logout").arg(source));
        return;
    }
    // The profile can hold several cookies with the same name (different host/path).
    // Input is newest first: keep the newest unexpired cookie of each name.
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QList<QNetworkCookie> cookies;
    QSet<QByteArray> names;
    for (const QNetworkCookie &c : all) {
        if (c.expirationDate().isValid() && c.expirationDate() < now)
            continue;
        if (names.contains(c.name()))
            continue;
        names.insert(c.name());
        cookies.append(c);
    }

    const QByteArray identity = identityOf(cookies);
    const QString info = QStringLiteral("%1: %2 cookies (%3 used), identity %4")
            .arg(source).arg(all.size()).arg(cookies.size())
            .arg(identity.isEmpty() ? "missing" : "present");
    if (info != m_diagnostics)
        qInfo() << "Session:" << info;
    setDiagnostics(info);

    if (identity.isEmpty())
        return; // not logged in (yet)
    if (identity == m_identity && (loggedIn() || checking()))
        return; // nothing new
    applyCookies(cookies, true);
}

void Session::setDiagnostics(const QString &text)
{
    if (m_diagnostics != text) {
        m_diagnostics = text;
        emit diagnosticsChanged();
    }
}

// --- API side --------------------------------------------------------------------------------

void Session::applyCookies(const QList<QNetworkCookie> &cookies, bool fromLogin)
{
    m_cookies = cookies;
    m_identity = identityOf(cookies);
    BandcampApi::instance()->setSessionCookies(cookies);
    if (fromLogin)
        storeCookies();
    m_verifyFromLogin = fromLogin;
    verify();
}

void Session::verify()
{
    if (m_identity.isEmpty())
        return;
    if (m_reply)
        m_reply->abort();
    setErrorString(QString());
    m_reply = BandcampApi::instance()->getJson(BandcampApi::instance()->collectionSummaryUrl());
    connect(m_reply.data(), &QNetworkReply::finished, this, &Session::onVerifyFinished);
    emit checkingChanged();
}

void Session::onVerifyFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();
    if (reply != m_reply)
        return;
    m_reply.clear();
    emit checkingChanged();
    if (reply->error() == QNetworkReply::OperationCanceledError)
        return;

    if (reply->error() != QNetworkReply::NoError) {
        // Offline or Bandcamp down: keep the stored session, try again later.
        setErrorString(reply->errorString());
        return;
    }
    const QByteArray body = reply->readAll();
    qInfo() << "Session: collection_summary:" << body.left(300);
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    if (root.value(QStringLiteral("error")).toBool()) {
        qWarning() << "Session: Bandcamp rejected the session:"
                   << root.value(QStringLiteral("error_message")).toString();
        setErrorString(m_verifyFromLogin
                       ? tr("Bandcamp did not accept the login")
                       : tr("Bandcamp session expired, please log in again"));
        logout();
        return;
    }

    const QJsonObject summary = root.value(QStringLiteral("collection_summary")).toObject();
    qint64 fanId = static_cast<qint64>(root.value(QStringLiteral("fan_id")).toDouble());
    if (fanId <= 0)
        fanId = static_cast<qint64>(summary.value(QStringLiteral("fan_id")).toDouble());
    const QString username = summary.value(QStringLiteral("username")).toString();
    if (fanId <= 0) {
        qWarning() << "Session: unexpected collection_summary response:" << body.left(300);
        setErrorString(tr("Unexpected response from Bandcamp"));
        return;
    }

    setState(fanId, username);
    QSettings &s = appSettings();
    s.setValue(QLatin1String(kFanIdKey), fanId);
    s.setValue(QLatin1String(kUsernameKey), username);
    s.sync();
    if (m_verifyFromLogin) {
        m_verifyFromLogin = false;
        emit loginSucceeded();
    }
}

void Session::logout()
{
    if (m_reply)
        m_reply->abort();
    QSettings &s = appSettings();
    // End the session on Bandcamp's side too: Gecko keeps the same identity cookie in
    // memory until it exits, and an invalidated session no longer counts as logged in.
    if (!m_identity.isEmpty()) {
        QNetworkReply *reply = BandcampApi::instance()->getJson(BandcampApi::instance()->logoutUrl());
        connect(reply, &QNetworkReply::finished, reply, [reply]() {
            qInfo() << "Session: Bandcamp logout:"
                    << reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()
                    << reply->errorString();
            reply->deleteLater();
        });
    }
    m_cookies.clear();
    m_identity.clear();
    BandcampApi::instance()->clearSessionCookies();

    s.remove(QLatin1String(kCookiesKey));
    s.remove(QLatin1String(kFanIdKey));
    s.remove(QLatin1String(kUsernameKey));
    s.sync();
    // The WebView profile still holds the session: delete its cookie store now if Gecko is
    // not running in this process; otherwise the login page first runs bandcamp.com/logout
    // in the WebView (webLogoutPending) and reports back via webLogoutDone().
    setClearPending(true);
    if (!m_geckoStarted)
        removeCookieDatabase();

    setState(0, QString());
}

// --- persistence -----------------------------------------------------------------------------

void Session::storeCookies()
{
    QStringList raw;
    for (const QNetworkCookie &c : m_cookies)
        raw.append(QString::fromUtf8(c.toRawForm(QNetworkCookie::Full)));
    QSettings &s = appSettings();
    s.setValue(QLatin1String(kCookiesKey), raw);
    s.sync();
    if (s.status() != QSettings::NoError)
        qWarning() << "Session: cannot write settings to" << s.fileName();
}

void Session::loadStoredSession()
{
    QSettings &s = appSettings();
    QList<QNetworkCookie> cookies;
    for (const QString &raw : s.value(QLatin1String(kCookiesKey)).toStringList())
        cookies.append(QNetworkCookie::parseCookies(raw.toUtf8()));
    if (identityOf(cookies).isEmpty())
        return;

    m_cookies = cookies;
    m_identity = identityOf(cookies);
    BandcampApi::instance()->setSessionCookies(cookies);
    // Optimistic: trust the stored session right away, verify() corrects it if it expired.
    setState(static_cast<qint64>(s.value(QLatin1String(kFanIdKey)).toLongLong()),
             s.value(QLatin1String(kUsernameKey)).toString());
}

void Session::setState(qint64 fanId, const QString &username)
{
    if (m_fanId == fanId && m_username == username)
        return;
    m_fanId = fanId;
    m_username = username;
    emit stateChanged();
}

void Session::setErrorString(const QString &error)
{
    if (m_errorString != error) {
        m_errorString = error;
        emit errorStringChanged();
    }
}
