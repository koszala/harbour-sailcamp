#ifndef SESSION_H
#define SESSION_H

#include <QList>
#include <QNetworkCookie>
#include <QObject>
#include <QPointer>
#include <QUrl>

class QNetworkReply;

// Bandcamp login state.
//
// The user logs in on bandcamp.com inside a Sailfish WebView; the app never sees the
// password. The session cookies (HttpOnly "identity") are read from the WebView's Gecko
// cookie database, handed to BandcampApi's cookie jar and stored in the app's sandboxed
// config file.
class Session : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY stateChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY checkingChanged)
    Q_PROPERTY(QString username READ username NOTIFY stateChanged)
    Q_PROPERTY(qint64 fanId READ fanId NOTIFY stateChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    // Last cookie lookup result, shown on the login page for troubleshooting.
    Q_PROPERTY(QString diagnostics READ diagnostics NOTIFY diagnosticsChanged)
    // After a logout, while the WebView profile may still hold the old session: the login
    // page then opens bandcamp.com/logout first.
    Q_PROPERTY(bool webLogoutPending READ webLogoutPending NOTIFY webLogoutPendingChanged)
    Q_PROPERTY(QUrl logoutUrl READ logoutUrl CONSTANT)
public:
    explicit Session(QObject *parent = nullptr);

    bool loggedIn() const { return m_fanId > 0; }
    bool checking() const { return !m_reply.isNull(); }
    QString username() const { return m_username; }
    qint64 fanId() const { return m_fanId; }
    QString errorString() const { return m_errorString; }
    QString diagnostics() const { return m_diagnostics; }
    bool webLogoutPending() const { return clearPending(); }
    QUrl logoutUrl() const;

    // Call before pushing the login page (cleans the WebView profile after a logout).
    Q_INVOKABLE void prepareLogin();
    // Reads the current bandcamp.com cookies from the WebView profile.
    Q_INVOKABLE void requestCookies();
    // The login page finished loading bandcamp.com/logout in the WebView.
    Q_INVOKABLE void webLogoutDone();
    // Checks the stored session against Bandcamp (collection_summary).
    Q_INVOKABLE void verify();
    Q_INVOKABLE void logout();

signals:
    void stateChanged();
    void checkingChanged();
    void errorStringChanged();
    void diagnosticsChanged();
    void webLogoutPendingChanged();
    // The login attempt with fresh WebView cookies succeeded.
    void loginSucceeded();

private:
    static QString cookieDatabasePath();
    void readCookieDatabase();
    void removeCookieDatabase();
    bool clearPending() const;
    void setClearPending(bool pending);
    void handleCookies(const QList<QNetworkCookie> &cookies, const QString &source);
    void setDiagnostics(const QString &text);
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
    bool m_geckoStarted = false;
    bool m_verifyFromLogin = false;
    QPointer<QNetworkReply> m_reply;
};

#endif
