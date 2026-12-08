#include "BandcampApi.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrlQuery>

namespace {
const char *const kBaseUrl = "https://bandcamp.com";
const char *const kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/131.0 Safari/537.36";
}

BandcampApi::BandcampApi(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
}

BandcampApi *BandcampApi::instance()
{
    static BandcampApi *api = new BandcampApi(QCoreApplication::instance());
    return api;
}

QNetworkReply *BandcampApi::getJson(const QUrl &url)
{
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", kUserAgent);
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    return m_nam->get(request);
}

void BandcampApi::setSessionCookies(const QList<QNetworkCookie> &cookies)
{
    clearSessionCookies();
    QNetworkCookieJar *jar = m_nam->cookieJar();
    for (const QNetworkCookie &cookie : cookies)
        jar->insertCookie(cookie);
}

void BandcampApi::clearSessionCookies()
{
    // A fresh jar drops everything, including cookies Bandcamp set on our own requests.
    m_nam->setCookieJar(new QNetworkCookieJar(m_nam));
}

QUrl BandcampApi::collectionSummaryUrl() const
{
    return QUrl(QString::fromLatin1(kBaseUrl) + QStringLiteral("/api/fan/2/collection_summary"));
}

QUrl BandcampApi::logoutUrl() const
{
    // Answers 303 -> https://bandcamp.com/ (checked 2026-12-08); invalidates the session.
    return QUrl(QString::fromLatin1(kBaseUrl) + QStringLiteral("/logout"));
}

QUrl BandcampApi::radioListUrl() const
{
    return QUrl(QString::fromLatin1(kBaseUrl) + QStringLiteral("/api/bcweekly/3/list"));
}

QUrl BandcampApi::radioShowUrl(int showId) const
{
    QUrl url(QString::fromLatin1(kBaseUrl) + QStringLiteral("/api/bcweekly/3/get"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("id"), QString::number(showId));
    url.setQuery(query);
    return url;
}

bool BandcampApi::readJson(QNetworkReply *reply, QJsonObject *out, QString *error)
{
    if (reply->error() != QNetworkReply::NoError) {
        if (error)
            *error = reply->errorString();
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = tr("Invalid response from Bandcamp: %1").arg(parseError.errorString());
        return false;
    }
    const QJsonObject obj = doc.object();
    // Bandcamp reports API errors as {"error": true, "error_message": "..."} with HTTP 200.
    if (obj.value(QStringLiteral("error")).toBool()) {
        if (error)
            *error = obj.value(QStringLiteral("error_message")).toString(tr("Bandcamp API error"));
        return false;
    }
    *out = obj;
    return true;
}

QDateTime BandcampApi::parseDate(const QString &value)
{
    QDateTime dt = QLocale::c().toDateTime(value.trimmed(),
                                           QStringLiteral("dd MMM yyyy HH:mm:ss 'GMT'"));
    dt.setTimeSpec(Qt::UTC);
    return dt;
}

QString BandcampApi::normalizeTitle(const QString &title)
{
    static const QRegularExpression dashes(QStringLiteral("[-\\x{2010}-\\x{2015}]"));
    QString t = title.simplified().toLower();
    t.replace(dashes, QStringLiteral(" "));
    return t.simplified();
}

QUrl BandcampApi::imageUrl(qint64 imageId, int size)
{
    if (imageId <= 0)
        return QUrl();
    return QUrl(QStringLiteral("https://f4.bcbits.com/img/%1_%2.jpg").arg(imageId).arg(size));
}

QUrl BandcampApi::artUrl(qint64 artId, int size)
{
    if (artId <= 0)
        return QUrl();
    return QUrl(QStringLiteral("https://f4.bcbits.com/img/a%1_%2.jpg").arg(artId).arg(size));
}
