// SPDX-License-Identifier: MIT
import QtQuick 2.0
import Sailfish.Silica 1.0
import Nemo.Configuration 1.0
import Swell 1.0
import "pages"

ApplicationWindow {
    id: app

    // A duration or position in seconds as the Media app shows it
    // (Sailfish.Media MediaListItem.qml:33): Silica's Format, long from an
    // hour on, judged by total when given (a position in its track's format).
    // Empty when unknown.
    function formatTime(secs, total) {
        if (!(secs >= 0)) {
            return ""
        }
        var scale = total >= 0 ? total : secs
        return Format.formatDuration(secs, scale >= 3600 ? Format.DurationLong : Format.DurationShort)
    }

    // A command to the current player failed, from whichever page sent it.
    Connections {
        target: players.current
        onCommandFailed: {
            console.warn("Command", path, "failed:", error)
            Notices.show(qsTr("The player did not accept that."), Notice.Short)
        }
        onRestartRefused: Notices.show(qsTr("The player is updating."), Notice.Short)
        onShareAddFailed: {
            console.warn("Share not added, reason", error)
            if (error === Player.ShareExists) {
                Notices.show(qsTr("The share is already in the list."), Notice.Short)
            } else if (error === Player.ShareNoAnswer) {
                Notices.show(qsTr("The player is not responding."), Notice.Short)
            } else {
                Notices.show(qsTr("Check the share and password."), Notice.Long)
            }
        }
        onQueueSaved: Notices.show(qsTr("Saved as %1").arg(name), Notice.Short)
    }

    ConfigurationValue {
        id: manualHosts
        key: "/io/github/misja/harbour-swell/manualHosts"
        defaultValue: []
    }
    ConfigurationValue {
        id: currentId
        key: "/io/github/misja/harbour-swell/currentId"
        defaultValue: ""
    }
    ConfigurationValue {
        id: currentNodeId
        key: "/io/github/misja/harbour-swell/currentNodeId"
        defaultValue: ""
    }

    Connections {
        target: players
        // First start: when the search ends with exactly one player and none
        // was chosen before, choose it and open its Home.
        onSearchingChanged: {
            if (!players.searching && players.currentId === "" && players.count === 1
                    && pageStack.currentPage && pageStack.currentPage.objectName === "players") {
                players.currentId = players.idAt(0)
                pageStack.currentPage.openCurrent(false)
            }
        }
        onManualHostsChanged: manualHosts.value = players.manualHosts
        onCurrentChanged: {
            currentId.value = players.currentId
            currentNodeId.value = players.currentNodeId
        }
    }

    // The current player on the lock screen and the headset keys (spec 003).
    Mpris {
        player: players.current
        onRaiseRequested: app.activate()
    }

    // Players is the bottom page; with a remembered player the app opens on
    // its Home, one swipe above it.
    initialPage: Component { PlayersPage { } }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations
    bottomMargin: miniPlayer.visibleSize

    // Back to Home in one step from a Browse or Search page (spec 004).
    // It ignores a tap during a transition: Silica's pop does nothing then
    // (PageStack.js doPop).
    function returnHome() {
        if (pageStack.busy) {
            return
        }
        var home = pageStack.find(function (page) { return page.objectName === "home" })
        if (home) {
            pageStack.pop(home)
        }
    }

    // True until the remembered player is restored; the Players page opens
    // its Home at start (in whichever order Silica shows the initial page).
    property bool restoring: true

    Component.onCompleted: {
        var hosts = manualHosts.value
        for (var i = 0; i < hosts.length; ++i) {
            players.addManual(hosts[i])
        }
        if (currentId.value !== "") {
            players.restoreCurrent(currentId.value, currentNodeId.value)
        }
        restoring = false
    }

    MiniPlayer { id: miniPlayer }
}
