import QtQuick 2.0
import Sailfish.Silica 1.0

// Previous track · −30 s · play/pause · +30 s · next track
// (compact: only −30 s · play/pause · +30 s)
Row {
    id: controls
    property bool compact: false
    readonly property int buttonSize: compact ? Theme.itemSizeSmall : Theme.itemSizeMedium
    spacing: compact ? 0 : Theme.paddingMedium

    IconButton {
        width: controls.buttonSize; height: width
        icon.source: "image://theme/icon-m-previous"
        enabled: player.currentTrackIndex >= 0
        visible: !controls.compact
        onClicked: player.previousTrack()
    }
    IconButton {
        width: controls.buttonSize; height: width
        icon.source: "image://theme/icon-m-media-rewind"
        enabled: player.active
        onClicked: player.skip(-30)
    }
    IconButton {
        width: controls.buttonSize; height: width
        icon.source: player.playing ? "image://theme/icon-m-pause" : "image://theme/icon-m-play"
        enabled: player.active
        onClicked: player.togglePlayPause()

        BusyIndicator {
            anchors.centerIn: parent
            size: BusyIndicatorSize.Medium
            running: player.busy
        }
    }
    IconButton {
        width: controls.buttonSize; height: width
        icon.source: "image://theme/icon-m-media-forward"
        enabled: player.active
        onClicked: player.skip(30)
    }
    IconButton {
        width: controls.buttonSize; height: width
        icon.source: "image://theme/icon-m-next"
        enabled: player.currentTrackIndex + 1 < player.episode.tracks.count
        visible: !controls.compact
        onClicked: player.nextTrack()
    }
}
