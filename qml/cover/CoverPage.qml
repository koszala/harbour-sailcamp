import QtQuick 2.0
import Sailfish.Silica 1.0

CoverBackground {
    Image {
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        opacity: 0.35
        source: player.currentTrack.artUrl !== undefined ? player.currentTrack.artUrl
                                                         : player.episode.thumbnailUrl
        visible: player.active
    }

    CoverPlaceholder {
        text: qsTr("Sailcamp")
        icon.source: "/usr/share/icons/hicolor/86x86/apps/harbour-sailcamp.png"
        visible: !player.active
    }

    Column {
        visible: player.active
        x: Theme.paddingLarge
        y: Theme.paddingLarge
        width: parent.width - 2 * Theme.paddingLarge
        spacing: Theme.paddingSmall

        Label {
            width: parent.width
            text: player.currentTrack.artist !== undefined ? player.currentTrack.artist
                                                           : player.episode.title
            color: Theme.highlightColor
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
        Label {
            width: parent.width
            text: player.currentTrack.title !== undefined ? player.currentTrack.title
                                                          : player.episode.subtitle
            font.pixelSize: Theme.fontSizeSmall
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }
        Label {
            text: Format.formatDuration(Math.floor(player.position), Formatter.DurationLong)
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
    }

    CoverActionList {
        enabled: player.active
        CoverAction {
            iconSource: player.playing ? "image://theme/icon-cover-pause"
                                       : "image://theme/icon-cover-play"
            onTriggered: player.togglePlayPause()
        }
        CoverAction {
            iconSource: "image://theme/icon-cover-next-song"
            onTriggered: player.nextTrack()
        }
    }
}
