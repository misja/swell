// SPDX-License-Identifier: MIT
import QtQuick 2.0
import Sailfish.Silica 1.0

// Renames a preset (spec 008, I), an input (spec 012) or a player (spec 014), as
// Jolla's file manager renames a file (Sailfish.FileManager RenameDialog.qml): a
// header, the name pre-filled and selected, accept with the enter key.
Dialog {
    id: dialog

    property string name
    // What a name may not hold, as a RegExp, and the text that says so.
    property var refused: null
    // What all of it has to match, as the pattern of a text field in HTML.
    property string pattern
    property string refusedText
    readonly property bool _allowed: newName === "" || !(refused && refused.test(newName))
                                     && _matches(newName)
    readonly property string newName: field.text.trim()

    allowedOrientations: Orientation.All
    canAccept: newName !== "" && newName !== name && field.acceptableInput

    function _matches(name) {
        try {
            return pattern === "" || new RegExp("^(?:" + pattern + ")$").test(name)
        } catch (error) {
            return true   // not a pattern; the player still judges the name
        }
    }

    DialogHeader {
        id: header
        title: qsTr("Rename")
    }

    TextField {
        id: field
        anchors.top: header.bottom
        width: parent.width
        label: qsTr("Name")
        placeholderText: qsTr("Name")
        text: dialog.name
        acceptableInput: dialog._allowed
        description: acceptableInput ? "" : dialog.refusedText
        // As Jolla's RenameDialog: focus once created, then select the name.
        Component.onCompleted: focus = true
        onFocusChanged: if (focus) selectAll()

        EnterKey.iconSource: "image://theme/icon-m-enter-accept"
        EnterKey.enabled: dialog.canAccept
        EnterKey.onClicked: dialog.accept()
    }
}
