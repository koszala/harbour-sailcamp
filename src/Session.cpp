#include "Session.h"
#include "AppSettings.h"
#include "BandcampApi.h"

#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTimer>
#include <sailfishapp.h>
#include <webengine.h>

namespace {
const char *const kCookiesKey = "session/cookies";
const char *const kFanIdKey = "session/fanId";
const char *const kUsernameKey = "session/username";
const char *const kClearWebCookiesKey = "session/clearWebCookies";

const QString kTopicGetCookies = QStringLiteral("sailcamp:get-cookies");
const QString kTopicClearCookies = QStringLiteral("sailcamp:clear-cookies");
const QString kTopicCookies = QStringLiteral("sailcamp:cookies");
const QString kTopicCleared = QStringLiteral("sailcamp:cleared");

QVariantMap toMap(const QVariant &data)
{
    // recvObserve delivers parsed JSON; be lenient and accept a raw JSON string too.
    if (data.type() == QVariant::String)
        return QJsonDocument::fromJson(data.toString().toUtf8()).object().toVariantMap();
    return data.toMap();
}

QNetworkCookie cookieFromGecko(const QVariantMap &c)
{
    QNetworkCookie cookie(c.value(QStringLiteral("name")).toString().toUtf8(),
                          c.value(QStringLiteral("value")).toString().toUtf8());
    cookie.setDomain(c.value(QStringLiteral("host")).toString()); // ".bandcamp.com" or host-only
    cookie.setPath(c.value(QStringLiteral("path")).toString());
    cookie.setSecure(c.value(QStringLiteral("isSecure")).toBool());
    cookie.setHttpOnly(c.value(QStringLiteral("isHttpOnly")).toBool());
    if (!c.value(QStringLiteral("isSession")).toBool()) {
        const qint64 expiry = static_cast<qint64>(c.value(QStringLiteral("expiry")).toDouble());
        if (expiry > 0)
            cookie.setExpirationDate(QDateTime::fromMSecsSinceEpoch(expiry * 1000, Qt::UTC));
    }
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
    loadStoredSession();
}

// --- WebView side ----------------------------------------------------------------------------

QString Session::cookieDatabasePath()
{
    // WebEngine profile root (CacheLocation, see prepareWebEngine()) + ".mozilla/".
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/.mozilla/cookies.sqlite");
}

void Session::prepareWebEngine()
{
    if (m_webEngineReady)
        return;

    using SailfishOS::WebEngine;
    if (clearPending()) {
        // Logged out while Gecko was not running: its cookie store can simply be deleted.
        removeCookieDatabase();
    }

    // Profile in ~/.cache/<org>/<app> (the default, allowed by Sailjail). runEmbedding=false:
    // our component manifest has to be registered before Gecko starts, otherwise its
    // "app-startup" category entry never fires.
    const QString profile = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    WebEngine::initialize(profile, false);
    WebEngine *engine = WebEngine::instance();
    const QString manifest =
        SailfishApp::pathTo(QStringLiteral("webengine/SailcampCookies.manifest")).toLocalFile();
    qInfo() << "Session: starting Gecko, profile" << profile << "already initialized:"
             << engine->isInitialized() << "manifest" << manifest
             << (QFile::exists(manifest) ? "found" : "MISSING");

    engine->addComponentManifest(manifest);
    connect(engine, &WebEngine::recvObserve, this, &Session::onObserve);
    connect(engine, &WebEngine::initialized, this, [this]() {
        qInfo() << "Session: Gecko initialized";
        registerObservers(); // registrations made before init may be dropped
        requestCookies();
    });
    registerObservers();
    QTimer::singleShot(0, engine, [engine]() { engine->runEmbedding(); });

    m_webEngineReady = true;
    emit webEngineReadyChanged();
}

void Session::registerObservers()
{
    SailfishOS::WebEngine *engine = SailfishOS::WebEngine::instance();
    engine->addObserver(kTopicCookies);
    engine->addObserver(kTopicCleared);
}

void Session::requestCookies()
{
    if (!m_webEngineReady)
        return;
    SailfishOS::WebEngine *engine = SailfishOS::WebEngine::instance();
    if (clearPending()) {
        engine->notifyObservers(kTopicClearCookies, QVariant(QVariantMap()));
        return;
    }
    // Two independent routes, whichever delivers first wins:
    //  1. the privileged Gecko component (also sees session-only cookies),
    //  2. Gecko's cookie database on disk (only persistent cookies, written shortly
    //     after they are set) - works even if the component failed to load.
    if (engine->isInitialized())
        engine->notifyObservers(kTopicGetCookies, QVariant(QVariantMap()));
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
                    "FROM moz_cookies WHERE host = 'bandcamp.com' OR host LIKE '%.bandcamp.com'"))) {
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
    if (pending)
        s.setValue(QLatin1String(kClearWebCookiesKey), true);
    else
        s.remove(QLatin1String(kClearWebCookiesKey));
    s.sync();
}

void Session::onObserve(const QString &topic, const QVariant &data)
{
    if (topic == kTopicCleared) {
        qInfo() << "Session: WebView cookies cleared by the component";
        setClearPending(false);
        return;
    }
    if (topic != kTopicCookies)
        return;

    QList<QNetworkCookie> cookies;
    const QVariantList list = toMap(data).value(QStringLiteral("cookies")).toList();
    for (const QVariant &v : list)
        cookies.append(cookieFromGecko(v.toMap()));
    handleCookies(cookies, QStringLiteral("component"));
}

void Session::handleCookies(const QList<QNetworkCookie> &cookies, const QString &source)
{
    if (clearPending())
        return; // stale cookies from before a logout; a clear is on its way

    const QByteArray identity = identityOf(cookies);
    const QString info = QStringLiteral("%1: %2 cookies, identity %3")
            .arg(source).arg(cookies.size()).arg(identity.isEmpty() ? "missing" : "present");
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
    m_cookies.clear();
    m_identity.clear();
    BandcampApi::instance()->clearSessionCookies();

    QSettings &s = appSettings();
    s.remove(QLatin1String(kCookiesKey));
    s.remove(QLatin1String(kFanIdKey));
    s.remove(QLatin1String(kUsernameKey));
    s.sync();
    // The WebView profile still holds the Bandcamp cookies. If Gecko is running, ask the
    // component to remove them; otherwise delete the cookie database before it starts
    // (prepareWebEngine() retries if this fails).
    setClearPending(true);
    if (m_webEngineReady)
        SailfishOS::WebEngine::instance()->notifyObservers(kTopicClearCookies, QVariant(QVariantMap()));
    else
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
