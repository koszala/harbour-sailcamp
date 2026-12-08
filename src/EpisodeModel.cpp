#include "EpisodeModel.h"
#include "BandcampApi.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <algorithm>

EpisodeModel::EpisodeModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_showTitle(QStringLiteral("The Metal Show"))
{
}

int EpisodeModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_visible.size();
}

QVariant EpisodeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visible.size())
        return QVariant();
    const Entry &e = m_visible.at(index.row());
    switch (role) {
    case ShowIdRole: return e.showId;
    case TitleRole: return e.title;
    case SubtitleRole: return e.subtitle;
    case DescriptionRole: return e.description;
    case DateRole: return e.date;
    case ImageUrlRole: return BandcampApi::imageUrl(e.imageId, 10);
    case ThumbnailUrlRole: return BandcampApi::imageUrl(e.imageId, 9);
    }
    return QVariant();
}

QHash<int, QByteArray> EpisodeModel::roleNames() const
{
    return {
        { ShowIdRole, "showId" },
        { TitleRole, "title" },
        { SubtitleRole, "subtitle" },
        { DescriptionRole, "description" },
        { DateRole, "date" },
        { ImageUrlRole, "imageUrl" },
        { ThumbnailUrlRole, "thumbnailUrl" },
    };
}

void EpisodeModel::setShowTitle(const QString &title)
{
    if (m_showTitle == title)
        return;
    m_showTitle = title;
    emit showTitleChanged();
    applyFilter();
}

void EpisodeModel::refresh()
{
    if (m_reply)
        m_reply->abort();
    setErrorString(QString());
    m_reply = BandcampApi::instance()->getJson(BandcampApi::instance()->radioListUrl());
    connect(m_reply.data(), &QNetworkReply::finished, this, &EpisodeModel::onFinished);
    emit loadingChanged();
}

void EpisodeModel::onFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();
    if (reply != m_reply)
        return; // superseded by a newer refresh()
    m_reply.clear();
    emit loadingChanged();

    if (reply->error() == QNetworkReply::OperationCanceledError)
        return;

    QJsonObject root;
    QString error;
    if (!BandcampApi::readJson(reply, &root, &error)) {
        setErrorString(error);
        return;
    }

    QVector<Entry> entries;
    const QJsonArray results = root.value(QStringLiteral("results")).toArray();
    entries.reserve(results.size());
    for (const QJsonValue &v : results) {
        const QJsonObject o = v.toObject();
        Entry e;
        e.showId = o.value(QStringLiteral("id")).toInt();
        e.title = o.value(QStringLiteral("title")).toString().simplified();
        e.normalizedTitle = BandcampApi::normalizeTitle(e.title);
        e.subtitle = o.value(QStringLiteral("subtitle")).toString().simplified();
        e.description = o.value(QStringLiteral("desc")).toString();
        e.date = BandcampApi::parseDate(o.value(QStringLiteral("date")).toString());
        e.imageId = static_cast<qint64>(o.value(QStringLiteral("image_id")).toDouble());
        if (e.showId > 0)
            entries.append(e);
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.date > b.date;
    });
    m_all = entries;
    applyFilter();
}

void EpisodeModel::applyFilter()
{
    const QString wanted = BandcampApi::normalizeTitle(m_showTitle);
    const int oldCount = m_visible.size();
    beginResetModel();
    m_visible.clear();
    for (const Entry &e : m_all) {
        if (wanted.isEmpty() || e.normalizedTitle == wanted)
            m_visible.append(e);
    }
    endResetModel();
    if (oldCount != m_visible.size())
        emit countChanged();
}

QVariantMap EpisodeModel::get(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= m_visible.size())
        return map;
    const QHash<int, QByteArray> roles = roleNames();
    for (auto it = roles.constBegin(); it != roles.constEnd(); ++it)
        map.insert(QString::fromLatin1(it.value()), data(index(row), it.key()));
    return map;
}

QStringList EpisodeModel::showTitles() const
{
    QStringList titles;
    QStringList seen;
    for (const Entry &e : m_all) {
        if (!seen.contains(e.normalizedTitle)) {
            seen.append(e.normalizedTitle);
            titles.append(e.title);
        }
    }
    return titles;
}

void EpisodeModel::setErrorString(const QString &error)
{
    if (m_errorString == error)
        return;
    m_errorString = error;
    emit errorStringChanged();
}
