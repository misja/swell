// SPDX-License-Identifier: MIT
// The docked mini-player: on every page except Now Playing and dialogs, where a
// tap would throw away what was entered (a Dialog has canAccept, a Page has
// not). Only with a current player that is online and has something to play
// (hasContent). A drag closes it (DockedPanel sets open = false), so the state
// is driven by a Binding rather than a plain open: binding. It closes while the
// stack moves from Home or Players (towards Now Playing), but stays between the
// other pages: a push makes the new page current before its animation and a pop
// after it (Silica PageStack.js), so the name stays theirs throughout.
import QtQuick 2.0
import Sailfish.Silica 1.0

DockedPanel {
    id: miniPlayer

    readonly property QtObject _player: players.current
    readonly property var _page: pageStack.currentPage
    readonly property string _pageName: _page ? _page.objectName : ""
    readonly property bool _staysOpen: !!_page && _page.canAccept === undefined
                                       && ["home", "players", "nowPlaying"].indexOf(_pageName) < 0

    // Forward from Home, via Home from Players, back from the Queue, from About
    // via the page it was opened from, and back to Home and on from the others.
    // Not during a transition: Silica's pop does nothing then (PageStack.js
    // doPop), and Home's openNowPlaying flag would stay set.
    function openNowPlaying() {
        if (pageStack.busy) {
            return
        }
        var page = pageStack.currentPage
        if (page.objectName === "home") {
            pageStack.navigateForward()
        } else if (page.objectName === "queue") {
            pageStack.navigateBack()
        } else if (page.objectName === "about") {
            if (pageStack.pop(undefined, PageStackAction.Immediate)) {
                openNowPlaying()
            }
        } else if (page.objectName === "players") {
            page.openCurrent(false)
            var next = pageStack.nextPage(page)
            if (next) {
                next.openNowPlaying = true
            }
        } else {
            var home = pageStack.find(function (p) { return p.objectName === "home" })
            if (home) {
                home.openNowPlaying = true
                pageStack.pop(home)
            }
        }
    }

    width: parent.width
    height: _page && _page.isLandscape ? Theme.itemSizeMedium : Theme.itemSizeLarge
    dock: Dock.Bottom
    modal: false

    Binding {
        target: miniPlayer
        property: "open"
        value: miniPlayer._player !== null && miniPlayer._player.online
               && miniPlayer._player.hasContent
               && (miniPlayer._staysOpen
                   || ((miniPlayer._pageName === "home" || miniPlayer._pageName === "players")
                       && !pageStack.busy))
    }

    BackgroundItem {
        id: miniItem
        anchors.fill: parent
        onClicked: miniPlayer.openNowPlaying()

        CoverImage {
            id: miniArt
            x: Theme.horizontalPageMargin
            anchors.verticalCenter: parent.verticalCenter
            width: parent.height - 2 * Theme.paddingMedium
            height: width
            highlighted: miniItem.highlighted
            icon: "image://theme/icon-m-media-songs"
            source: miniPlayer._player ? miniPlayer._player.artworkUrl : ""
        }

        Column {
            anchors {
                left: miniArt.right
                leftMargin: Theme.paddingLarge
                right: playPause.left
                rightMargin: Theme.paddingMedium
                verticalCenter: parent.verticalCenter
            }
            Label {
                width: parent.width
                truncationMode: TruncationMode.Fade
                color: miniItem.highlighted ? Theme.highlightColor : Theme.primaryColor
                text: miniPlayer._player ? miniPlayer._player.title1 : ""
            }
            Label {
                width: parent.width
                truncationMode: TruncationMode.Fade
                font.pixelSize: Theme.fontSizeExtraSmall
                color: miniItem.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                text: miniPlayer._player ? miniPlayer._player.title2 : ""
            }
        }

        IconButton {
            id: playPause
            anchors {
                right: parent.right
                rightMargin: Theme.paddingMedium
                verticalCenter: parent.verticalCenter
            }
            icon.source: miniPlayer._player && miniPlayer._player.playing
                         ? "image://theme/icon-m-pause" : "image://theme/icon-m-play"
            onClicked: miniPlayer._player.playing ? miniPlayer._player.pause()
                                                  : miniPlayer._player.play()
        }
    }
}
