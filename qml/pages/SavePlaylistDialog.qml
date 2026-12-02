// SPDX-License-Identifier: MIT
// Saves the queue as a playlist (spec 010). After Jolla Media player's
// new-playlist dialog (com/jolla/mediaplayer/NewPlaylistDialog.qml,
// jolla-mediaplayer 1.3.27, Sailfish OS 5.2.0.22): an empty field, accepted
// with a non-empty trimmed name (canNavigateForward, as there). Swell's own
// addition: when the name is an existing playlist's, which the save
// replaces (decision 1), the field's description says so, as Jolla's
// dialogs say things about a typed name (jolla-email RenameFolderDialog.qml;
// here without errorHighlight: saving stays possible).
import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    // The player the dialog was opened for; the save goes to it.
    property QtObject player

    readonly property string _name: playlistName.text.trim()
    readonly property bool _hasTitle: _name.length > 0
    // As the player compares names: exact, after trimming (measured).
    readonly property bool _replaces: _hasTitle && player !== null
                                      && player.playlistNames.indexOf(_name) >= 0

    allowedOrientations: Orientation.All
    canNavigateForward: _hasTitle

    Component.onCompleted: if (player) player.refreshPlaylistNames()
    onAccepted: if (player) player.saveQueue(_name)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height

        Column {
            id: column

            width: parent.width
            spacing: Theme.paddingLarge

            DialogHeader { }

            TextField {
                id: playlistName

                width: parent.width
                focus: true
                focusOutBehavior: FocusBehavior.KeepFocus
                placeholderText: qsTr("Playlist name")
                description: dialog._replaces ? qsTr("This replaces the playlist %1.").arg(dialog._name) : ""
                EnterKey.enabled: dialog._hasTitle
                EnterKey.highlighted: dialog._hasTitle
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: dialog.accept()
            }
        }
    }
}
