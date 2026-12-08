#include "Player.h"
#include "Episode.h"
#include "TrackModel.h"

#include <QAudio>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QtMath>

namespace {
const int kSaveIntervalMs = 15000;
const int kStallCheckMs = 5000;
const int kStallTicks = 6;              // 30 s without progress while "playing"
const int kMaxRecoveryAttempts = 6;     // 1 + 2 + 4 + 8 + 16 + 30 s
const double kSeekTolerance = 5.0;      // s; a seek counts as done within this distance
const qint64 kSeekRetryMs = 1500;
const double kFinishedMargin = 30.0;    // s before the end counts as "listened to the end"
const qint64 kStreamUrlMaxAgeSecs = 12 * 3600; // URLs live ~24 h

QString positionKey(int showId)
{
    return QStringLiteral("positions/%1").arg(showId);
}
const char *const kLastShowKey = "player/lastShowId";

// Sailjail only lets the app write inside ~/.config/<OrganizationName>/<ApplicationName>/.
// A default QSettings would use ~/.config/com.koszala/sailcamp.conf, next to that directory,
// and every write would fail silently.
QSettings &settings()
{
    static QSettings *s = [] {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QDir().mkpath(dir);
        return new QSettings(dir + QStringLiteral("/sailcamp.conf"), QSettings::IniFormat);
    }();
    return *s;
}
}

Player::Player(QObject *parent)
    : QObject(parent)
    , m_player(new QMediaPlayer(this, QMediaPlayer::StreamPlayback))
    , m_episode(new Episode(this))
{
    qRegisterMetaType<QMediaPlayer::MediaStatus>();
    qRegisterMetaType<QMediaPlayer::Error>();
    qRegisterMetaType<QMediaPlayer::State>();

    m_player->setNotifyInterval(500);
    m_player->setAudioRole(QAudio::MusicRole);

    connect(m_player, &QMediaPlayer::positionChanged, this, &Player::onPlayerPositionChanged);
    connect(m_player, &QMediaPlayer::durationChanged, this, &Player::durationChanged);
    connect(m_player, &QMediaPlayer::seekableChanged, this, &Player::applyPendingSeek);
    // Queued: the handlers may tear the media down, which must not happen from inside
    // the backend's own signal emission.
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, &Player::onMediaStatusChanged,
            Qt::QueuedConnection);
    connect(m_player, &QMediaPlayer::stateChanged, this, &Player::onPlayerStateChanged,
            Qt::QueuedConnection);
    connect(m_player,
            static_cast<void (QMediaPlayer::*)(QMediaPlayer::Error)>(&QMediaPlayer::error),
            this, &Player::onPlayerError, Qt::QueuedConnection);

    connect(m_episode, &Episode::loadFinished, this, &Player::onEpisodeLoaded);
    connect(m_episode, &Episode::loadFailed, this, &Player::onEpisodeError);
    connect(m_episode, &Episode::loadingChanged, this, &Player::notifyBusy);
    connect(m_episode, &Episode::loadedChanged, this, &Player::durationChanged);

    m_saveTimer.setInterval(kSaveIntervalMs);
    connect(&m_saveTimer, &QTimer::timeout, this, &Player::savePosition);
    m_stallTimer.setInterval(kStallCheckMs);
    connect(&m_stallTimer, &QTimer::timeout, this, &Player::onStallCheck);
    m_retryTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, &Player::onRetryTimeout);

    if (QCoreApplication::instance())
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
                this, &Player::savePosition);
}

Player::~Player()
{
    // The position is saved on aboutToQuit; QSettings is not safe this late in teardown.
}

// --- state ---------------------------------------------------------------------------------

bool Player::busy() const
{
    if (m_episode->loading() || m_recovering)
        return true;
    if (!m_wantPlay || !m_mediaSet)
        return false;
    if (m_pendingSeek >= 0)
        return true;
    switch (m_player->mediaStatus()) {
    case QMediaPlayer::LoadingMedia:
    case QMediaPlayer::BufferingMedia:
    case QMediaPlayer::StalledMedia:
        return true;
    default:
        return false;
    }
}

double Player::position() const
{
    if (m_pendingSeek >= 0)
        return m_pendingSeek;
    if (!m_mediaSet || m_recovering)
        return m_resumeAt;
    return m_player->position() / 1000.0;
}

double Player::duration() const
{
    // The API knows the exact length up front; the backend only after buffering.
    if (m_episode->showId() == m_showId && m_episode->duration() > 0)
        return m_episode->duration();
    return m_player->duration() / 1000.0;
}

QVariantMap Player::currentTrack() const
{
    return m_episode->tracks()->get(m_currentTrack);
}

void Player::notifyBusy()
{
    const bool b = busy();
    if (b != m_busyCached) {
        m_busyCached = b;
        emit busyChanged();
    }
}

void Player::setWantPlay(bool play)
{
    if (play) {
        m_saveTimer.start();
        m_stallTimer.start();
    } else {
        m_saveTimer.stop();
        m_stallTimer.stop();
    }
    m_stallTicks = 0;
    if (m_wantPlay != play) {
        m_wantPlay = play;
        emit playingChanged();
    }
    notifyBusy();
}

void Player::setErrorString(const QString &error)
{
    if (m_errorString != error) {
        m_errorString = error;
        emit errorStringChanged();
    }
}

void Player::updateCurrentTrack()
{
    const int idx = m_episode->showId() == m_showId ? m_episode->tracks()->indexAt(position()) : -1;
    if (idx != m_currentTrack) {
        m_currentTrack = idx;
        emit currentTrackChanged();
    }
}

// --- opening an episode ----------------------------------------------------------------------

void Player::playEpisode(int showId, double startAt)
{
    if (showId <= 0)
        return;
    if (showId == m_showId && (m_mediaSet || m_episode->loading())) {
        if (startAt >= 0)
            seek(startAt);
        play();
        return;
    }
    openEpisode(showId, startAt >= 0 ? startAt : savedPosition(showId), true);
}

void Player::restoreLastSession()
{
    const int showId = settings().value(QLatin1String(kLastShowKey)).toInt();
    if (showId > 0 && m_showId <= 0)
        openEpisode(showId, savedPosition(showId), false);
}

void Player::openEpisode(int showId, double resumeAt, bool play)
{
    if (m_showId > 0 && m_showId != showId)
        savePosition();

    m_retryTimer.stop();
    m_recovering = false;
    m_recoveryAttempts = 0;
    dropMedia();

    const bool changed = showId != m_showId;
    m_showId = showId;
    m_resumeAt = qMax(0.0, resumeAt);
    m_lastGoodPosition = m_resumeAt;
    setErrorString(QString());

    m_episode->setShowId(showId);
    m_episode->load();

    if (changed) {
        settings().setValue(QLatin1String(kLastShowKey), showId);
        settings().sync();
        emit showIdChanged();
    }
    setWantPlay(play);
    emit positionChanged();
    emit durationChanged();
    updateCurrentTrack();
}

void Player::onEpisodeLoaded()
{
    if (m_episode->showId() != m_showId)
        return;
    m_streamFetchedAt = QDateTime::currentDateTimeUtc();
    emit durationChanged();
    updateCurrentTrack();

    if (m_episode->streamUrl().isEmpty()) {
        giveUp(m_episode->errorString());
        return;
    }
    if (m_wantPlay && !m_mediaSet)
        startMedia();
    notifyBusy();
}

void Player::onEpisodeError()
{
    if (m_episode->showId() != m_showId)
        return;
    if (m_recovering)
        startRecovery(m_episode->errorString()); // network still down: back off and retry
    else if (m_wantPlay)
        giveUp(m_episode->errorString());
    notifyBusy();
}

void Player::startMedia()
{
    m_mediaSet = true;
    m_stallLastPosition = -1;
    m_stallTicks = 0;
    m_lastSeekAttempt = 0;
    m_pendingSeek = m_resumeAt > 1 ? m_resumeAt : -1;
    m_player->setMedia(QUrl(m_episode->streamUrl()));
    if (m_pendingSeek >= 0) {
        // Preroll paused, seek once seekable, then play: avoids a blip from the start.
        m_prerolling = true;
        m_player->pause();
    } else {
        m_player->play();
    }
    notifyBusy();
}

void Player::dropMedia()
{
    m_pendingSeek = -1;
    m_prerolling = false;
    if (!m_mediaSet)
        return;
    m_mediaSet = false; // first: the calls below emit positionChanged(0) synchronously
    m_player->stop();
    m_player->setMedia(QMediaContent());
}

// --- transport -------------------------------------------------------------------------------

void Player::play()
{
    if (m_showId <= 0)
        return;
    setErrorString(QString());

    const bool urlStale = !m_streamFetchedAt.isValid()
            || m_streamFetchedAt.secsTo(QDateTime::currentDateTimeUtc()) > kStreamUrlMaxAgeSecs;

    if (m_mediaSet && urlStale) {
        m_resumeAt = position();
        dropMedia();
    }
    setWantPlay(true);

    if (!m_mediaSet) {
        if (m_episode->loading())
            return; // onEpisodeLoaded() starts the media
        if (m_episode->loaded() && m_episode->showId() == m_showId && !urlStale)
            startMedia();
        else
            m_episode->load();
        return;
    }

    // After a long pause the backend may have silently dropped the connection and reset
    // to 0 (seen in AudioShelf): make sure we resume where the user left off.
    if (m_pendingSeek < 0 && m_lastGoodPosition > kSeekTolerance
            && qAbs(m_player->position() / 1000.0 - m_lastGoodPosition) > kSeekTolerance) {
        m_pendingSeek = m_lastGoodPosition;
        m_lastSeekAttempt = 0;
    }
    m_player->play();
    applyPendingSeek();
    notifyBusy();
}

void Player::pause()
{
    if (m_recovering) {
        // Cancel the recovery; play() will reopen the stream from the last good position.
        m_retryTimer.stop();
        m_recovering = false;
        m_recoveryAttempts = 0;
        m_resumeAt = m_lastGoodPosition;
        dropMedia();
    } else if (m_mediaSet) {
        m_prerolling = false;
        m_player->pause();
    }
    setWantPlay(false);
    savePosition();
    emit positionChanged();
}

void Player::togglePlayPause()
{
    if (m_wantPlay)
        pause();
    else
        play();
}

void Player::seek(double seconds)
{
    if (m_showId <= 0)
        return;
    const double dur = duration();
    double target = qMax(0.0, seconds);
    if (dur > 0)
        target = qMin(target, dur - 1);

    m_resumeAt = target;
    m_lastGoodPosition = target;
    if (m_mediaSet && !m_recovering) {
        m_pendingSeek = target;
        m_lastSeekAttempt = 0;
        applyPendingSeek();
    }
    emit positionChanged();
    updateCurrentTrack();
    notifyBusy();
}

void Player::skip(double deltaSeconds)
{
    seek(position() + deltaSeconds);
}

void Player::playTrack(int index)
{
    const QVariantMap track = m_episode->tracks()->get(index);
    if (track.isEmpty())
        return;
    seek(track.value(QStringLiteral("timecode")).toDouble());
    if (!m_wantPlay)
        play();
}

void Player::nextTrack()
{
    if (m_currentTrack + 1 < m_episode->tracks()->rowCount())
        playTrack(m_currentTrack + 1);
}

void Player::previousTrack()
{
    if (m_currentTrack < 0)
        return;
    const double start = m_episode->tracks()->get(m_currentTrack)
                             .value(QStringLiteral("timecode")).toDouble();
    // Like a CD player: first press restarts the current track.
    if (position() - start > 5 || m_currentTrack == 0)
        playTrack(m_currentTrack);
    else
        playTrack(m_currentTrack - 1);
}

// --- backend events --------------------------------------------------------------------------

void Player::applyPendingSeek()
{
    if (m_pendingSeek < 0 || !m_mediaSet || m_recovering || !m_player->isSeekable())
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastSeekAttempt < kSeekRetryMs)
        return;
    m_lastSeekAttempt = now;
    m_player->setPosition(qRound64(m_pendingSeek * 1000));
    if (m_wantPlay && m_player->state() != QMediaPlayer::PlayingState) {
        m_prerolling = false;
        m_player->play();
    }
}

void Player::onPlayerPositionChanged(qint64 ms)
{
    if (!m_mediaSet)
        return;
    const double pos = ms / 1000.0;

    if (m_pendingSeek >= 0) {
        if (qAbs(pos - m_pendingSeek) > kSeekTolerance) {
            applyPendingSeek(); // backend ignored the seek (not ready yet): retry
            return;
        }
        m_pendingSeek = -1;
        notifyBusy();
    }
    if (m_recovering) {
        if (m_player->state() == QMediaPlayer::PlayingState && pos >= m_resumeAt - kSeekTolerance)
            finishRecovery();
        else
            return;
    }
    if (m_player->state() == QMediaPlayer::PlayingState && pos > 0)
        m_lastGoodPosition = pos;

    emit positionChanged();
    updateCurrentTrack();
}

void Player::onMediaStatusChanged(QMediaPlayer::MediaStatus)
{
    if (!m_mediaSet)
        return;
    // Queued signal: act on the current status, the emitted one may be stale.
    switch (m_player->mediaStatus()) {
    case QMediaPlayer::LoadedMedia:
    case QMediaPlayer::BufferedMedia:
        applyPendingSeek();
        break;
    case QMediaPlayer::EndOfMedia: {
        const double dur = duration();
        if (dur > 0 && m_lastGoodPosition < dur - kFinishedMargin) {
            // A dropped HTTP connection often looks like a plain end of stream.
            startRecovery(QStringLiteral("premature end of media at %1 s").arg(m_lastGoodPosition));
        } else {
            dropMedia();
            m_resumeAt = 0;
            m_lastGoodPosition = 0;
            setWantPlay(false);
            storePosition(m_showId, 0);
            emit positionChanged();
            updateCurrentTrack();
        }
        break;
    }
    case QMediaPlayer::InvalidMedia:
        if (m_wantPlay)
            startRecovery(QStringLiteral("invalid media"));
        break;
    default:
        break;
    }
    notifyBusy();
}

void Player::onPlayerStateChanged(QMediaPlayer::State)
{
    if (!m_mediaSet || m_recovering)
        return;
    const QMediaPlayer::State state = m_player->state(); // queued: re-read
    if (state == QMediaPlayer::PausedState && m_wantPlay && !m_prerolling) {
        // Paused from outside (audio policy: incoming call, another app took the audio).
        setWantPlay(false);
        savePosition();
    } else if (state == QMediaPlayer::StoppedState && m_wantPlay
               && m_player->mediaStatus() != QMediaPlayer::EndOfMedia) {
        startRecovery(QStringLiteral("pipeline stopped"));
    }
    notifyBusy();
}

void Player::onPlayerError(QMediaPlayer::Error error)
{
    // Queued: setMedia() clears the error, so a stale one from a dropped stream is ignored.
    if (!m_mediaSet || error == QMediaPlayer::NoError || m_player->error() == QMediaPlayer::NoError)
        return;
    const QString message = m_player->errorString();
    if (m_wantPlay) {
        startRecovery(message);
    } else {
        // Paused: just drop the dead stream, play() reopens it at the same position.
        m_resumeAt = m_lastGoodPosition;
        dropMedia();
        emit positionChanged();
    }
}

void Player::onStallCheck()
{
    if (!m_wantPlay || !m_mediaSet || m_recovering
            || m_player->state() != QMediaPlayer::PlayingState) {
        m_stallTicks = 0;
        m_stallLastPosition = -1;
        return;
    }
    const double pos = m_player->position() / 1000.0;
    if (qAbs(pos - m_stallLastPosition) < 0.01) {
        if (++m_stallTicks >= kStallTicks) {
            m_stallTicks = 0;
            startRecovery(QStringLiteral("stalled at %1 s").arg(pos));
        }
    } else {
        m_stallTicks = 0;
    }
    m_stallLastPosition = pos;
}

// --- recovery --------------------------------------------------------------------------------

void Player::startRecovery(const QString &reason)
{
    if (m_recovering && m_retryTimer.isActive())
        return; // already scheduled
    qWarning() << "Player: stream problem:" << reason
               << "- attempt" << (m_recoveryAttempts + 1) << "of" << kMaxRecoveryAttempts;
    if (m_recoveryAttempts >= kMaxRecoveryAttempts) {
        giveUp(reason);
        return;
    }
    m_recovering = true;
    m_resumeAt = m_lastGoodPosition;
    m_pendingSeek = -1;
    const int delay = m_recoveryAttempts == 0 ? 1000 : qMin(30000, 2000 << (m_recoveryAttempts - 1));
    ++m_recoveryAttempts;
    m_retryTimer.start(delay);
    emit positionChanged();
    notifyBusy();
}

void Player::onRetryTimeout()
{
    if (!m_recovering)
        return;
    dropMedia();
    m_episode->load(); // fresh stream URL; onEpisodeLoaded() -> startMedia() seeks back
}

void Player::finishRecovery()
{
    qDebug() << "Player: stream recovered at" << m_resumeAt << "s";
    m_recovering = false;
    m_recoveryAttempts = 0;
    notifyBusy();
}

void Player::giveUp(const QString &error)
{
    m_retryTimer.stop();
    m_recovering = false;
    m_recoveryAttempts = 0;
    m_resumeAt = m_lastGoodPosition;
    dropMedia();
    setWantPlay(false);
    setErrorString(error.isEmpty() ? tr("Playback failed") : error);
    savePosition();
    emit positionChanged();
}

// --- persistence -----------------------------------------------------------------------------

double Player::savedPosition(int showId) const
{
    return settings().value(positionKey(showId), 0.0).toDouble();
}

void Player::savePosition()
{
    if (m_showId <= 0)
        return;
    const double dur = duration();
    const double pos = position();
    storePosition(m_showId, (dur > 0 && pos > dur - kFinishedMargin) ? 0 : pos);
}

void Player::storePosition(int showId, double seconds)
{
    if (showId <= 0)
        return;
    QSettings &s = settings();
    const QString key = positionKey(showId);
    const double rounded = qFloor(seconds);
    if (rounded < 5) {
        if (!s.contains(key))
            return;
        s.remove(key);
    } else {
        if (s.value(key).toDouble() == rounded)
            return;
        s.setValue(key, rounded);
    }
    s.sync();
    if (s.status() != QSettings::NoError)
        qWarning() << "Player: cannot write settings to" << s.fileName() << "status" << s.status();
    ++m_savedRevision;
    emit savedPositionsChanged();
}
