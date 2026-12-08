#include "Episode.h"
#include "BandcampApi.h"
#include "TrackModel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>

Episode::Episode(QObject *parent)
    : QObject(parent)
    , m_tracks(new TrackModel(this))
{
}

void Episode::setShowId(int id)
{
    if (m_showId == id)
        return;
    m_showId = id;
    emit showIdChanged();
    if (m_loaded) {
        m_loaded = false;
        m_tracks->clear();
        emit loadedChanged();
    }
}

QUrl Episode::imageUrl() const
{
    return BandcampApi::imageUrl(m_imageId, 10);
}

QUrl Episode::thumbnailUrl() const
{
    return BandcampApi::imageUrl(m_imageId, 9);
}

void Episode::load()
{
    if (m_showId <= 0)
        return;
    if (m_reply)
        m_reply->abort();
    setErrorString(QString());
    m_reply = BandcampApi::instance()->getJson(BandcampApi::instance()->radioShowUrl(m_showId));
    connect(m_reply.data(), &QNetworkReply::finished, this, &Episode::onFinished);
    emit loadingChanged();
}

void Episode::onFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();
    if (reply != m_reply)
        return;
    m_reply.clear();
    emit loadingChanged();

    if (reply->error() == QNetworkReply::OperationCanceledError)
        return;

    QJsonObject o;
    QString error;
    if (!BandcampApi::readJson(reply, &o, &error)) {
        setErrorString(error);
        emit loadFailed(error);
        return;
    }
    if (o.value(QStringLiteral("show_id")).toInt() != m_showId) {
        setErrorString(tr("Unexpected episode in response"));
        emit loadFailed(m_errorString);
        return;
    }

    m_title = o.value(QStringLiteral("title")).toString().simplified();
    m_subtitle = o.value(QStringLiteral("subtitle")).toString().simplified();
    m_description = o.value(QStringLiteral("desc")).toString();
    m_shortDescription = o.value(QStringLiteral("short_desc")).toString();
    m_captionHtml = o.value(QStringLiteral("image_caption")).toString();
    m_audioTitle = o.value(QStringLiteral("audio_title")).toString();
    m_date = BandcampApi::parseDate(o.value(QStringLiteral("date")).toString());
    m_imageId = static_cast<qint64>(o.value(QStringLiteral("show_image_id")).toDouble());
    m_streamUrl = QUrl(o.value(QStringLiteral("audio_stream")).toObject()
                           .value(QStringLiteral("mp3-128")).toString());
    m_duration = o.value(QStringLiteral("audio_duration")).toDouble();
    m_tracks->setTracks(o.value(QStringLiteral("tracks")).toArray());

    if (m_streamUrl.isEmpty())
        setErrorString(tr("This episode has no audio stream"));

    m_loaded = true;
    emit loadedChanged();
    emit loadFinished();
}

void Episode::setErrorString(const QString &error)
{
    if (m_errorString == error)
        return;
    m_errorString = error;
    emit errorStringChanged();
}
