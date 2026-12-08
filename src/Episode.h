#ifndef EPISODE_H
#define EPISODE_H

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QUrl>

class QNetworkReply;
class TrackModel;

// Details of a single Bandcamp Radio episode (bcweekly/3/get).
// The stream URL expires after ~24 h: call load() again before each playback.
class Episode : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int showId READ showId WRITE setShowId NOTIFY showIdChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(QString title READ title NOTIFY loadedChanged)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY loadedChanged)
    Q_PROPERTY(QString description READ description NOTIFY loadedChanged)
    Q_PROPERTY(QString shortDescription READ shortDescription NOTIFY loadedChanged)
    Q_PROPERTY(QString captionHtml READ captionHtml NOTIFY loadedChanged)
    Q_PROPERTY(QString audioTitle READ audioTitle NOTIFY loadedChanged)
    Q_PROPERTY(QDateTime date READ date NOTIFY loadedChanged)
    Q_PROPERTY(QUrl imageUrl READ imageUrl NOTIFY loadedChanged)
    Q_PROPERTY(QUrl thumbnailUrl READ thumbnailUrl NOTIFY loadedChanged)
    Q_PROPERTY(QUrl streamUrl READ streamUrl NOTIFY loadedChanged)
    Q_PROPERTY(double duration READ duration NOTIFY loadedChanged)
    Q_PROPERTY(TrackModel *tracks READ tracks CONSTANT)
public:
    explicit Episode(QObject *parent = nullptr);

    int showId() const { return m_showId; }
    void setShowId(int id);
    bool loading() const { return !m_reply.isNull(); }
    bool loaded() const { return m_loaded; }
    QString errorString() const { return m_errorString; }
    QString title() const { return m_title; }
    QString subtitle() const { return m_subtitle; }
    QString description() const { return m_description; }
    QString shortDescription() const { return m_shortDescription; }
    QString captionHtml() const { return m_captionHtml; }
    QString audioTitle() const { return m_audioTitle; }
    QDateTime date() const { return m_date; }
    QUrl imageUrl() const;
    QUrl thumbnailUrl() const;
    QUrl streamUrl() const { return m_streamUrl; }
    double duration() const { return m_duration; }
    TrackModel *tracks() const { return m_tracks; }

    Q_INVOKABLE void load();

signals:
    void showIdChanged();
    void loadingChanged();
    void loadedChanged();
    void errorStringChanged();
    // Emitted at the end of every load(): exactly one of these, unless aborted.
    void loadFinished();
    void loadFailed(const QString &error);

private:
    void onFinished();
    void setErrorString(const QString &error);

    int m_showId = 0;
    bool m_loaded = false;
    QString m_errorString;
    QString m_title;
    QString m_subtitle;
    QString m_description;
    QString m_shortDescription;
    QString m_captionHtml;
    QString m_audioTitle;
    QDateTime m_date;
    qint64 m_imageId = 0;
    QUrl m_streamUrl;
    double m_duration = 0;
    TrackModel *m_tracks;
    QPointer<QNetworkReply> m_reply;
};

#endif
