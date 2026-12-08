import QtQuick 2.0
import Sailfish.Silica 1.0
import harbour.sailcamp 1.0
import "../components"

Page {
    id: page
    allowedOrientations: Orientation.All

    EpisodeModel {
        id: episodes
        Component.onCompleted: refresh()
    }

    function formatTime(seconds) {
        return Format.formatDuration(Math.floor(seconds),
                                     seconds >= 3600 ? Formatter.DurationLong : Formatter.DurationShort)
    }

    SilicaListView {
        id: list
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: miniPlayer.top }
        clip: true
        model: episodes

        header: PageHeader {
            title: episodes.showTitle
            description: episodes.count > 0 ? qsTr("%n episode(s)", "", episodes.count) : ""
        }

        PullDownMenu {
            busy: episodes.loading || session.checking
            MenuItem {
                text: session.loggedIn
                      ? qsTr("Log out (%1)").arg(session.username)
                      : qsTr("Log in to Bandcamp")
                onClicked: {
                    if (session.loggedIn) {
                        Remorse.popupAction(page, qsTr("Logged out"), function() { session.logout() })
                    } else {
                        session.prepareWebEngine()
                        pageStack.push(Qt.resolvedUrl("LoginPage.qml"))
                    }
                }
            }
            MenuItem {
                text: qsTr("Refresh")
                onClicked: episodes.refresh()
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeExtraLarge

            readonly property bool nowPlaying: model.showId === player.showId
            // savedPositionsRevision makes this re-evaluate when positions are saved
            readonly property real resumeAt: player.savedPositionsRevision >= 0
                                             ? player.savedPosition(model.showId) : 0

            onClicked: {
                if (nowPlaying)
                    pageStack.push(Qt.resolvedUrl("PlayerPage.qml"))
                else
                    pageStack.push(Qt.resolvedUrl("EpisodePage.qml"), {
                                       showId: model.showId,
                                       initialTitle: model.subtitle
                                   })
            }

            Image {
                id: thumb
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.itemSizeLarge
                height: width
                sourceSize.width: width
                sourceSize.height: height
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                source: model.thumbnailUrl
            }

            Column {
                anchors {
                    left: thumb.right
                    leftMargin: Theme.paddingLarge
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }

                Label {
                    width: parent.width
                    text: model.subtitle
                    truncationMode: TruncationMode.Fade
                    color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    width: parent.width
                    text: model.description
                    maximumLineCount: 2
                    wrapMode: Text.Wrap
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
                Label {
                    text: Format.formatDate(model.date, Formatter.DateMedium)
                          + (item.nowPlaying ? " · " + qsTr("now playing")
                                             : item.resumeAt > 0 ? " · " + qsTr("stopped at %1").arg(page.formatTime(item.resumeAt))
                                                                 : "")
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryHighlightColor
                }
            }
        }

        ViewPlaceholder {
            enabled: !episodes.loading && episodes.count === 0
            text: episodes.errorString !== "" ? qsTr("Cannot load episodes") : qsTr("No episodes")
            hintText: episodes.errorString !== "" ? episodes.errorString : qsTr("Pull down to refresh")
        }

        VerticalScrollDecorator { }
    }

    BusyIndicator {
        anchors.centerIn: list
        size: BusyIndicatorSize.Large
        running: episodes.loading && episodes.count === 0
    }

    MiniPlayer {
        id: miniPlayer
        anchors.bottom: parent.bottom
    }
}
