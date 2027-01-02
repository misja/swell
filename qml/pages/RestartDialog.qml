// SPDX-License-Identifier: MIT
// Asks before the player restarts (spec 015), as Jolla's settings do before the
// phone restarts (language.qml).
import QtQuick 2.0
import Sailfish.Silica 1.0
import Swell 1.0

Dialog {
    id: dialog

    // The player this dialog was opened for.
    property QtObject player

    allowedOrientations: Orientation.All
    canAccept: player !== null && player === players.current && player.canRestart
               && player.groupRole !== Player.Secondary

    onAccepted: player.restart()

    Column {
        width: parent.width

        DialogHeader { title: qsTr("Restart player") }

        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * Theme.horizontalPageMargin
            wrapMode: Text.Wrap
            color: Theme.highlightColor
            text: qsTr("Playback stops and the player is briefly unavailable.")
        }
    }
}
