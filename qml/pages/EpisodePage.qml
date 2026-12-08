import QtQuick 2.0
import Sailfish.Silica 1.0
import harbour.sailcamp 1.0
import "../components"

Page {
    id: page
    allowedOrientations: Orientation.All

    property int showId
    property string initialTitle

    function formatTime(seconds) {
        return Format.formatDuration(Math.floor(seconds),
                                     seconds >= 3600 ? Formatter.DurationLong : Formatter.DurationShort)
    }

    Episode {
        id: episode
        showId: page.showId
        Component.onCompleted: load()
    }

    readonly property real resumeAt: player.savedPositionsRevision >= 0
                                     ? player.savedPosition(page.showId) : 0

    function play(startAt) {
        player.playEpisode(page.showId, startAt === undefined ? -1 : startAt)
        pageStack.replace(Qt.resolvedUrl("PlayerPage.qml"))
    }

    SilicaListView {
        id: list
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: miniPlayer.top }
        clip: true
        model: episode.tracks

        header: Column {
            width: list.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: episode.loaded ? episode.subtitle : page.initialTitle
                description: episode.loaded
                             ? Format.formatDate(episode.date, Formatter.DateMedium)
                               + " · " + page.formatTime(episode.duration)
                             : ""
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: page.resumeAt > 0
                      ? qsTr("Resume at %1").arg(page.formatTime(page.resumeAt))
                      : qsTr("Play")
                enabled: episode.loaded && episode.streamUrl.toString() !== ""
                onClicked: page.play()
            }

            Image {
                width: parent.width
                height: width * 9 / 16
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                source: episode.imageUrl
                visible: episode.loaded
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: episode.description
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.highlightColor
                visible: text !== ""
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: episode.captionHtml
                textFormat: Text.StyledText
                linkColor: Theme.primaryColor
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                visible: text !== ""
                onLinkActivated: Qt.openUrlExternally(link)
            }

            SectionHeader {
                text: qsTr("Tracklist")
                visible: episode.tracks.count > 0
            }
        }

        PullDownMenu {
            busy: episode.loading
            MenuItem {
                text: qsTr("Play from the beginning")
                visible: page.resumeAt > 0
                onClicked: page.play(0)
            }
            MenuItem {
                text: qsTr("Reload")
                onClicked: episode.load()
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeLarge
            menu: trackMenu
            onClicked: page.play(model.timecode)

            Image {
                id: art
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.itemSizeMedium
                height: width
                sourceSize.width: width
                sourceSize.height: height
                asynchronous: true
                source: model.artUrl
            }

            Label {
                id: time
                anchors {
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    top: art.top
                }
                text: page.formatTime(model.timecode)
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }

            Column {
                anchors {
                    left: art.right
                    leftMargin: Theme.paddingLarge
                    right: time.left
                    rightMargin: Theme.paddingMedium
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
                Label {
                    width: parent.width
                    text: model.albumTitle
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                    visible: text !== ""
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

        ViewPlaceholder {
            enabled: !episode.loading && episode.errorString !== ""
            text: qsTr("Cannot load episode")
            hintText: episode.errorString
        }

        VerticalScrollDecorator { }
    }

    BusyIndicator {
        anchors.centerIn: list
        size: BusyIndicatorSize.Large
        running: episode.loading && !episode.loaded
    }

    MiniPlayer {
        id: miniPlayer
        anchors.bottom: parent.bottom
    }
}
