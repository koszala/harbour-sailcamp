#ifndef TRACKMODEL_H
#define TRACKMODEL_H

#include <QAbstractListModel>
#include <QJsonArray>
#include <QUrl>
#include <QVector>

// Tracklist of a radio episode, sorted by timecode.
class TrackModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        TrackIdRole = Qt::UserRole + 1,
        AlbumIdRole,
        BandIdRole,
        TitleRole,
        ArtistRole,
        AlbumTitleRole,
        LabelRole,
        LocationRole,
        TimecodeRole,
        ItemTypeRole,
        TrackUrlRole,
        AlbumUrlRole,
        ArtUrlRole,
        ArtLargeUrlRole,
        PriceRole,
        CurrencyRole,
        IsSetPriceRole,
        IsPurchasableRole,
        IsPreorderRole,
    };

    struct Track {
        qint64 trackId = 0;
        qint64 albumId = 0;
        qint64 bandId = 0;
        QString title;
        QString artist;
        QString albumTitle;
        QString label;
        QString location;
        double timecode = 0;
        QString itemType; // "a" (album) or "t" (track), from url_hints
        QUrl trackUrl;
        QUrl albumUrl;
        qint64 artId = 0;
        double price = 0;
        QString currency;
        bool isSetPrice = false;
        bool isPurchasable = false;
        bool isPreorder = false;
    };

    explicit TrackModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setTracks(const QJsonArray &tracks);
    void clear();

    // Index of the track playing at the given position (seconds), -1 if none.
    Q_INVOKABLE int indexAt(double position) const;
    Q_INVOKABLE QVariantMap get(int row) const;

signals:
    void countChanged();

private:
    QVector<Track> m_tracks;
};

#endif
