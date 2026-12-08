#ifndef PLAYER_H
#define PLAYER_H

#include <QDateTime>
#include <QMediaPlayer>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class Episode;

// Plays one Bandcamp Radio episode (a single ~2 h MP3 stream).
//
// Positions are in seconds. The player:
//  - fetches a fresh stream URL (bcweekly/3/get) before playback, since it expires after ~24 h,
//  - remembers the position per episode (QSettings) and resumes from it,
//  - retries a seek until the backend actually lands on it (seeking before the stream is
//    seekable is silently ignored by the gstreamer backend),
//  - recovers a dead stream (error, premature end of media, stalled position) by fetching a new
//    URL and seeking back to the last good position.
class Player : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int showId READ showId NOTIFY showIdChanged)
    Q_PROPERTY(Episode *episode READ episode CONSTANT)
    Q_PROPERTY(bool active READ active NOTIFY showIdChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(int currentTrackIndex READ currentTrackIndex NOTIFY currentTrackChanged)
    Q_PROPERTY(QVariantMap currentTrack READ currentTrack NOTIFY currentTrackChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    // Bumped whenever a saved position changes, so QML bindings on savedPosition() re-evaluate.
    Q_PROPERTY(int savedPositionsRevision READ savedPositionsRevision NOTIFY savedPositionsChanged)
public:
    explicit Player(QObject *parent = nullptr);
    ~Player() override;

    int showId() const { return m_showId; }
    Episode *episode() const { return m_episode; }
    bool active() const { return m_showId > 0; }
    bool playing() const { return m_wantPlay; }
    bool busy() const;
    double position() const;
    double duration() const;
    int currentTrackIndex() const { return m_currentTrack; }
    QVariantMap currentTrack() const;
    QString errorString() const { return m_errorString; }
    int savedPositionsRevision() const { return m_savedRevision; }

    // Starts the episode; startAt < 0 resumes from the saved position.
    Q_INVOKABLE void playEpisode(int showId, double startAt = -1);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void skip(double deltaSeconds);
    Q_INVOKABLE void playTrack(int index);
    Q_INVOKABLE void nextTrack();
    Q_INVOKABLE void previousTrack();

    Q_INVOKABLE double savedPosition(int showId) const;
    // Loads the last played episode (metadata only, paused at its saved position).
    Q_INVOKABLE void restoreLastSession();
    // Persists the current position; called on pause, periodically and on quit.
    Q_INVOKABLE void savePosition();

signals:
    void showIdChanged();
    void playingChanged();
    void busyChanged();
    void positionChanged();
    void durationChanged();
    void currentTrackChanged();
    void errorStringChanged();
    void savedPositionsChanged();

private:
    void openEpisode(int showId, double resumeAt, bool play);
    void onEpisodeLoaded();
    void onEpisodeError();
    void startMedia();
    void onPlayerPositionChanged(qint64 ms);
    void onMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void onPlayerError(QMediaPlayer::Error error);
    void onStallCheck();
    void applyPendingSeek();
    void startRecovery(const QString &reason);
    void finishRecovery();
    void giveUp(const QString &error);
    void updateCurrentTrack();
    void setWantPlay(bool play);
    void onPlayerStateChanged(QMediaPlayer::State state);
    void onRetryTimeout();
    void dropMedia();
    void notifyBusy();
    void setErrorString(const QString &error);
    void storePosition(int showId, double seconds);

    QMediaPlayer *m_player;
    Episode *m_episode;
    int m_showId = 0;
    bool m_wantPlay = false;
    bool m_mediaSet = false;
    bool m_prerolling = false;      // paused on purpose until the resume seek is applied
    bool m_busyCached = false;
    QDateTime m_streamFetchedAt;
    double m_resumeAt = 0;          // where to start once the media is (re)opened
    double m_pendingSeek = -1;      // target of a seek not yet confirmed by the backend
    qint64 m_lastSeekAttempt = 0;   // ms since epoch
    double m_lastGoodPosition = 0;  // last position reported during real playback
    bool m_recovering = false;
    int m_recoveryAttempts = 0;
    int m_currentTrack = -1;
    QString m_errorString;
    int m_savedRevision = 0;
    QTimer m_saveTimer;
    QTimer m_stallTimer;
    QTimer m_retryTimer;
    double m_stallLastPosition = -1;
    int m_stallTicks = 0;
};

#endif
