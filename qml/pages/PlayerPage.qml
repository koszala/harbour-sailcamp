import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    allowedOrientations: Orientation.All

    function formatTime(seconds) {
        return Format.formatDuration(Math.max(0, Math.floor(seconds)),
                                     player.duration >= 3600 ? Formatter.DurationLong
                                                             : Formatter.DurationShort)
    }

    readonly property var track: player.currentTrack

    SilicaListView {
        id: list
        anchors.fill: parent
        model: player.episode.tracks
        currentIndex: player.currentTrackIndex

        function followCurrent() {
            if (currentIndex >= 0 && !moving && !dragging && page.status === PageStatus.Active)
                positionViewAtIndex(currentIndex, ListView.Contain)
        }
        onCurrentIndexChanged: followCurrent()

        PullDownMenu {
            MenuItem {
                text: qsTr("Open album in browser")
                enabled: page.track.albumUrl !== undefined && page.track.albumUrl.toString() !== ""
                onClicked: Qt.openUrlExternally(page.track.albumUrl)
            }
        }

        header: Column {
            width: list.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: player.episode.subtitle
                description: player.episode.title
            }

            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width - 2 * Theme.horizontalPageMargin,
                                page.isPortrait ? page.width : page.height / 2)
                height: width
                sourceSize.width: width
                sourceSize.height: height
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                source: page.track.artLargeUrl !== undefined ? page.track.artLargeUrl
                                                             : player.episode.imageUrl
            }

            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin

                Label {
                    width: parent.width
                    text: page.track.title !== undefined ? page.track.title : qsTr("Intro")
                    font.pixelSize: Theme.fontSizeLarge
                    color: Theme.highlightColor
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                }
                Label {
                    width: parent.width
                    text: page.track.artist !== undefined ? page.track.artist : ""
                    color: Theme.primaryColor
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                }
                Label {
                    width: parent.width
                    text: page.track.albumTitle !== undefined ? page.track.albumTitle : ""
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryColor
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    visible: text !== ""
                }
            }

            Slider {
                id: slider
                width: parent.width
                minimumValue: 0
                maximumValue: Math.max(1, player.duration)
                enabled: player.active
                valueText: page.formatTime(value)
                label: page.formatTime(player.duration)
                onDownChanged: if (!down) player.seek(value)

                Binding {
                    target: slider
                    property: "value"
                    value: player.position
                    when: !slider.down
                }
            }

            PlayerControls {
                anchors.horizontalCenter: parent.horizontalCenter
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: player.errorString
                visible: text !== ""
                color: Theme.errorColor
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
            }

            SectionHeader {
                text: qsTr("Tracklist")
                visible: list.count > 0
            }
        }

        delegate: ListItem {
            id: item
            readonly property bool current: index === player.currentTrackIndex
            contentHeight: Theme.itemSizeMedium
            highlighted: down || current
            menu: trackMenu
            onClicked: player.playTrack(index)

            Label {
                id: time
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.itemSizeMedium
                text: page.formatTime(model.timecode)
                font.pixelSize: Theme.fontSizeExtraSmall
                color: item.current ? Theme.highlightColor : Theme.secondaryColor
            }

            Column {
                anchors {
                    left: time.right
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    text: model.title
                    truncationMode: TruncationMode.Fade
                    color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    width: parent.width
                    text: model.artist
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
            }

            Component {
                id: trackMenu
                ContextMenu {
                    MenuItem {
                        text: qsTr("Open album in browser")
                        visible: model.albumUrl.toString() !== ""
                        onClicked: Qt.openUrlExternally(model.albumUrl)
                    }
                    MenuItem {
                        text: qsTr("Open track in browser")
                        visible: model.trackUrl.toString() !== ""
                        onClicked: Qt.openUrlExternally(model.trackUrl)
                    }
                }
            }
        }

        VerticalScrollDecorator { }
    }

    onStatusChanged: if (status === PageStatus.Active) list.followCurrent()
}
