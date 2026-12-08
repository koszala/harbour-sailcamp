#ifndef EPISODEMODEL_H
#define EPISODEMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QPointer>
#include <QUrl>
#include <QVector>

class QNetworkReply;

// Bandcamp Radio episode list, filtered by show title (default: The Metal Show).
class EpisodeModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString showTitle READ showTitle WRITE setShowTitle NOTIFY showTitleChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        ShowIdRole = Qt::UserRole + 1,
        TitleRole,
        SubtitleRole,
        DescriptionRole,
        DateRole,
        ImageUrlRole,
        ThumbnailUrlRole,
    };

    struct Entry {
        int showId = 0;
        QString title;
        QString normalizedTitle;
        QString subtitle;
        QString description;
        QDateTime date;
        qint64 imageId = 0;
    };

    explicit EpisodeModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString showTitle() const { return m_showTitle; }
    void setShowTitle(const QString &title);
    bool loading() const { return !m_reply.isNull(); }
    QString errorString() const { return m_errorString; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QVariantMap get(int row) const;
    // Distinct show titles found in the archive (trimmed), for a future show picker.
    Q_INVOKABLE QStringList showTitles() const;

signals:
    void showTitleChanged();
    void loadingChanged();
    void errorStringChanged();
    void countChanged();

private:
    void onFinished();
    void applyFilter();
    void setErrorString(const QString &error);

    QString m_showTitle;
    QString m_errorString;
    QVector<Entry> m_all;
    QVector<Entry> m_visible;
    QPointer<QNetworkReply> m_reply;
};

#endif
