import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.WebView 1.0

// Bandcamp's own login form in a WebView: the app never touches the password.
// Push only after session.prepareWebEngine() (Gecko must start with our cookie component).
WebViewPage {
    id: page
    allowedOrientations: Orientation.All

    WebView {
        id: webView
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: status.top }
        url: "https://bandcamp.com/login"
        onLoadingChanged: if (!loading) session.requestCookies()
    }

    // Gecko writes cookies to disk asynchronously and the component may push them at any
    // time: keep asking until the session is confirmed.
    Timer {
        interval: 2000
        repeat: true
        running: page.status === PageStatus.Active && !session.loggedIn
        onTriggered: session.requestCookies()
    }

    Rectangle {
        id: status
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: statusLabel.height + 2 * Theme.paddingSmall
        color: Theme.rgba(Theme.highlightDimmerColor, 0.95)

        Label {
            id: statusLabel
            x: Theme.horizontalPageMargin
            y: Theme.paddingSmall
            width: parent.width - 2 * Theme.horizontalPageMargin
            wrapMode: Text.Wrap
            font.pixelSize: Theme.fontSizeExtraSmall
            color: session.errorString !== "" ? Theme.errorColor : Theme.secondaryHighlightColor
            text: session.checking ? qsTr("Checking the Bandcamp session…")
                : session.errorString !== "" ? session.errorString
                : qsTr("Waiting for login") + (session.diagnostics !== "" ? " (" + session.diagnostics + ")" : "")
        }
    }

    Connections {
        target: session
        onLoginSucceeded: pageStack.pop()
    }
}
