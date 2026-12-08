#ifndef BANDCAMPAPI_H
#define BANDCAMPAPI_H

#include <QObject>
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QNetworkCookie>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

// Thin wrapper around Bandcamp's undocumented web API (see docs/bandcamp-api.md).
class BandcampApi : public QObject
{
    Q_OBJECT
public:
    static BandcampApi *instance();

    // GET a JSON endpoint; the caller owns the reply (deleteLater() it).
    QNetworkReply *getJson(const QUrl &url);

    // Session cookies (from the WebView login) sent with every request to *.bandcamp.com.
    void setSessionCookies(const QList<QNetworkCookie> &cookies);
    void clearSessionCookies();

    QUrl radioListUrl() const;
    QUrl collectionSummaryUrl() const;
    QUrl logoutUrl() const;
    QUrl radioShowUrl(int showId) const;

    // Parses a finished reply. Returns false and fills *error on failure.
    static bool readJson(QNetworkReply *reply, QJsonObject *out, QString *error);

    // "07 Dec 2026 00:00:00 GMT" -> UTC QDateTime
    static QDateTime parseDate(const QString &value);
    // Bandcamp titles are inconsistent ("The Metal Show " with a trailing space).
    static QString normalizeTitle(const QString &title);

    // Image size codes: 0 = original, 10 = 1200px, 2 = 350px sq., 9 = 210px sq., 3 = 100px sq.
    static QUrl imageUrl(qint64 imageId, int size);
    static QUrl artUrl(qint64 artId, int size);

private:
    explicit BandcampApi(QObject *parent = nullptr);
    QNetworkAccessManager *m_nam;
};

#endif
