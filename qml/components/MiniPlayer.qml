import QtQuick 2.0
import Sailfish.Silica 1.0

// Bar at the bottom of list pages: current track + compact controls; tap opens the player.
BackgroundItem {
    id: mini
    width: parent ? parent.width : 0
    height: player.active ? Theme.itemSizeLarge : 0
    visible: player.active
    clip: true

    onClicked: pageStack.push(Qt.resolvedUrl("../pages/PlayerPage.qml"))

    Rectangle {
        anchors.fill: parent
        color: Theme.rgba(Theme.highlightDimmerColor, 0.9)
    }

    // progress
    Rectangle {
        anchors.top: parent.top
        height: Theme.paddingSmall / 2
        width: player.duration > 0 ? parent.width * player.position / player.duration : 0
        color: Theme.highlightColor
    }

    Image {
        id: art
        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.itemSizeMedium
        height: width
        sourceSize.width: width
        sourceSize.height: height
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        source: player.currentTrack.artUrl !== undefined ? player.currentTrack.artUrl
                                                         : player.episode.thumbnailUrl
    }

    Column {
        anchors {
            left: art.right
            leftMargin: Theme.paddingMedium
            right: controls.left
            verticalCenter: parent.verticalCenter
        }
        Label {
            width: parent.width
            text: player.currentTrack.title !== undefined ? player.currentTrack.title
                                                          : player.episode.subtitle
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeSmall
            color: mini.highlighted ? Theme.highlightColor : Theme.primaryColor
        }
        Label {
            width: parent.width
            text: player.currentTrack.artist !== undefined ? player.currentTrack.artist
                                                           : player.episode.title
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
    }

    PlayerControls {
        id: controls
        compact: true
        anchors {
            right: parent.right
            rightMargin: Theme.paddingSmall
            verticalCenter: parent.verticalCenter
        }
    }
}
