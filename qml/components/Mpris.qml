import QtQuick 2.0
import Amber.Mpris 1.0

// Lock screen / headset / car controls. Previous/next jump between tracks of the episode.
// Positions and durations are in milliseconds.
MprisPlayer {
    serviceName: "harbour-sailcamp"
    identity: "Sailcamp"
    desktopEntry: "harbour-sailcamp"
    supportedUriSchemes: []
    supportedMimeTypes: []

    canControl: true
    canPlay: player.active
    canPause: player.active
    canSeek: player.active
    canGoNext: player.currentTrackIndex + 1 < player.episode.tracks.count
    canGoPrevious: player.currentTrackIndex >= 0

    playbackStatus: player.playing ? Mpris.Playing
                                   : (player.active ? Mpris.Paused : Mpris.Stopped)
    position: Math.round(player.position * 1000)

    metaData {
        title: player.currentTrack.title !== undefined
               ? player.currentTrack.title
               : player.episode.subtitle
        contributingArtist: player.currentTrack.artist !== undefined
                            ? player.currentTrack.artist
                            : player.episode.title
        albumTitle: player.episode.title + (player.episode.subtitle ? " – " + player.episode.subtitle : "")
        artUrl: player.currentTrack.artLargeUrl !== undefined
                ? player.currentTrack.artLargeUrl.toString()
                : player.episode.imageUrl.toString()
        duration: Math.round(player.duration * 1000)
    }

    onPlayRequested: player.play()
    onPauseRequested: player.pause()
    onPlayPauseRequested: player.togglePlayPause()
    onStopRequested: player.pause()
    onNextRequested: player.nextTrack()
    onPreviousRequested: player.previousTrack()
    onSeekRequested: {
        player.skip(offset / 1000)
        seeked(Math.round(player.position * 1000))
    }
    onSetPositionRequested: {
        player.seek(position / 1000)
        seeked(Math.round(player.position * 1000))
    }
}
