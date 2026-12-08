#ifndef SESSION_H
#define SESSION_H

#include <QList>
#include <QNetworkCookie>
#include <QObject>
#include <QPointer>
#include <QVariant>

class QNetworkReply;

// Bandcamp login state.
//
// The user logs in on bandcamp.com inside a Sailfish WebView; the app never sees the
// password. The session cookie ("identity") is HttpOnly, so page JavaScript cannot read
// it: a privileged Gecko component (webengine/SailcampCookies.js) reads the cookies
// and sends them over the WebEngine observer bridge. They are then handed to
// BandcampApi's cookie jar and stored in the app's sandboxed config file.
class Session : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY stateChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY checkingChanged)
    Q_PROPERTY(QString username READ username NOTIFY stateChanged)
    Q_PROPERTY(qint64 fanId READ fanId NOTIFY stateChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(bool webEngineReady READ webEngineReady NOTIFY webEngineReadyChanged)
    // Last cookie lookup result, shown on the login page for troubleshooting.
    Q_PROPERTY(QString diagnostics READ diagnostics NOTIFY diagnosticsChanged)
public:
    explicit Session(QObject *parent = nullptr);

    bool loggedIn() const { return m_fanId > 0; }
    bool checking() const { return !m_reply.isNull(); }
    QString username() const { return m_username; }
    qint64 fanId() const { return m_fanId; }
    QString errorString() const { return m_errorString; }
    bool webEngineReady() const { return m_webEngineReady; }
    QString diagnostics() const { return m_diagnostics; }

    // Starts the Gecko engine with our cookie component. Must run before any WebView
    // is created, i.e. before the login page is pushed.
    Q_INVOKABLE void prepareWebEngine();
    // Asks the cookie component for the current bandcamp.com cookies.
    Q_INVOKABLE void requestCookies();
    // Checks the stored session against Bandcamp (collection_summary).
    Q_INVOKABLE void verify();
    Q_INVOKABLE void logout();

signals:
    void stateChanged();
    void checkingChanged();
    void errorStringChanged();
    void webEngineReadyChanged();
    void diagnosticsChanged();
    // The login attempt with fresh WebView cookies succeeded.
    void loginSucceeded();

private:
    static QString cookieDatabasePath();
    void registerObservers();
    void readCookieDatabase();
    void removeCookieDatabase();
    bool clearPending() const;
    void setClearPending(bool pending);
    void handleCookies(const QList<QNetworkCookie> &cookies, const QString &source);
    void setDiagnostics(const QString &text);
    void onObserve(const QString &topic, const QVariant &data);
    void onVerifyFinished();
    void applyCookies(const QList<QNetworkCookie> &cookies, bool fromLogin);
    void storeCookies();
    void loadStoredSession();
    void setState(qint64 fanId, const QString &username);
    void setErrorString(const QString &error);

    QList<QNetworkCookie> m_cookies;
    QByteArray m_identity; // value of the "identity" cookie last verified/being verified
    qint64 m_fanId = 0;
    QString m_username;
    QString m_errorString;
    QString m_diagnostics;
    bool m_webEngineReady = false;
    bool m_verifyFromLogin = false;
    QPointer<QNetworkReply> m_reply;
};

#endif
