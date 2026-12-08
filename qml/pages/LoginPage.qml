import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.WebView 1.0

// Bandcamp's own login form in a WebView: the app never touches the password.
// Call session.prepareLogin() before pushing. The session cookie is picked up from the
// WebView's cookie database (see Session).
WebViewPage {
    id: page
    allowedOrientations: Orientation.All

    readonly property url loginUrl: "https://bandcamp.com/login"
    // Logged out earlier in this run: Gecko still holds the old session in memory, so let
    // Bandcamp end it inside the WebView before showing the login form.
    readonly property bool loggingOut: session.webLogoutPending

    WebView {
        id: webView
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: status.top }
        url: page.loggingOut ? session.logoutUrl : page.loginUrl
        onLoadingChanged: {
            if (loading)
                return
            if (page.loggingOut) {
                // /logout answers 303 -> https://bandcamp.com/ ; wait until we land there
                var u = url.toString()
                if (u.indexOf("https://bandcamp.com") === 0 && u.indexOf("/logout") < 0)
                    session.webLogoutDone() // loggingOut -> false, url -> loginUrl
                return
            }
            session.requestCookies()
        }
    }

    // Gecko writes cookies to disk asynchronously: keep looking until the session is confirmed.
    Timer {
        interval: 2000
        repeat: true
        running: page.status === PageStatus.Active && !session.loggedIn && !page.loggingOut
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
