#include "TrackModel.h"
#include "BandcampApi.h"

#include <QJsonObject>
#include <algorithm>

namespace {
qint64 toId(const QJsonValue &v)
{
    return static_cast<qint64>(v.toDouble());
}
}

TrackModel::TrackModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TrackModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tracks.size();
}

QVariant TrackModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tracks.size())
        return QVariant();
    const Track &t = m_tracks.at(index.row());
    switch (role) {
    case TrackIdRole: return t.trackId;
    case AlbumIdRole: return t.albumId;
    case BandIdRole: return t.bandId;
    case TitleRole: return t.title;
    case ArtistRole: return t.artist;
    case AlbumTitleRole: return t.albumTitle;
    case LabelRole: return t.label;
    case LocationRole: return t.location;
    case TimecodeRole: return t.timecode;
    case ItemTypeRole: return t.itemType;
    case TrackUrlRole: return t.trackUrl;
    case AlbumUrlRole: return t.albumUrl;
    case ArtUrlRole: return BandcampApi::artUrl(t.artId, 9);
    case ArtLargeUrlRole: return BandcampApi::artUrl(t.artId, 10);
    case PriceRole: return t.price;
    case CurrencyRole: return t.currency;
    case IsSetPriceRole: return t.isSetPrice;
    case IsPurchasableRole: return t.isPurchasable;
    case IsPreorderRole: return t.isPreorder;
    }
    return QVariant();
}

QHash<int, QByteArray> TrackModel::roleNames() const
{
    return {
        { TrackIdRole, "trackId" },
        { AlbumIdRole, "albumId" },
        { BandIdRole, "bandId" },
        { TitleRole, "title" },
        { ArtistRole, "artist" },
        { AlbumTitleRole, "albumTitle" },
        { LabelRole, "label" },
        { LocationRole, "location" },
        { TimecodeRole, "timecode" },
        { ItemTypeRole, "itemType" },
        { TrackUrlRole, "trackUrl" },
        { AlbumUrlRole, "albumUrl" },
        { ArtUrlRole, "artUrl" },
        { ArtLargeUrlRole, "artLargeUrl" },
        { PriceRole, "price" },
        { CurrencyRole, "currency" },
        { IsSetPriceRole, "isSetPrice" },
        { IsPurchasableRole, "isPurchasable" },
        { IsPreorderRole, "isPreorder" },
    };
}

void TrackModel::setTracks(const QJsonArray &tracks)
{
    const int oldCount = m_tracks.size();
    beginResetModel();
    m_tracks.clear();
    m_tracks.reserve(tracks.size());
    for (const QJsonValue &v : tracks) {
        const QJsonObject o = v.toObject();
        Track t;
        t.trackId = toId(o.value(QStringLiteral("track_id")));
        t.albumId = toId(o.value(QStringLiteral("album_id")));
        t.bandId = toId(o.value(QStringLiteral("band_id")));
        t.title = o.value(QStringLiteral("title")).toString().simplified();
        t.artist = o.value(QStringLiteral("artist")).toString().simplified();
        t.albumTitle = o.value(QStringLiteral("album_title")).toString().simplified();
        t.label = o.value(QStringLiteral("label")).toString();
        t.location = o.value(QStringLiteral("location_text")).toString();
        t.timecode = o.value(QStringLiteral("timecode")).toDouble();
        t.itemType = o.value(QStringLiteral("url_hints")).toObject()
                         .value(QStringLiteral("item_type")).toString();
        t.trackUrl = QUrl(o.value(QStringLiteral("track_url")).toString());
        t.albumUrl = QUrl(o.value(QStringLiteral("album_url")).toString());
        if (t.albumUrl.isEmpty())
            t.albumUrl = QUrl(o.value(QStringLiteral("url")).toString());
        t.artId = toId(o.value(QStringLiteral("track_art_id")));
        t.price = o.value(QStringLiteral("price")).toDouble();
        t.currency = o.value(QStringLiteral("currency")).toString();
        t.isSetPrice = o.value(QStringLiteral("is_set_price")).toBool();
        t.isPurchasable = o.value(QStringLiteral("is_purchasable")).toBool();
        t.isPreorder = o.value(QStringLiteral("is_preorder")).toBool();
        m_tracks.append(t);
    }
    std::stable_sort(m_tracks.begin(), m_tracks.end(), [](const Track &a, const Track &b) {
        return a.timecode < b.timecode;
    });
    endResetModel();
    if (oldCount != m_tracks.size())
        emit countChanged();
}

void TrackModel::clear()
{
    setTracks(QJsonArray());
}

int TrackModel::indexAt(double position) const
{
    // Last track whose timecode <= position.
    auto it = std::upper_bound(m_tracks.constBegin(), m_tracks.constEnd(), position,
                               [](double pos, const Track &t) { return pos < t.timecode; });
    return static_cast<int>(it - m_tracks.constBegin()) - 1;
}

QVariantMap TrackModel::get(int row) const
{
    QVariantMap map;
    if (row < 0 || row >= m_tracks.size())
        return map;
    const QHash<int, QByteArray> roles = roleNames();
    for (auto it = roles.constBegin(); it != roles.constEnd(); ++it)
        map.insert(QString::fromLatin1(it.value()), data(index(row), it.key()));
    return map;
}
