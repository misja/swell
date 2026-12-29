// SPDX-License-Identifier: MIT
// Adds a network share to the player's music library (spec 011). The player
// asks for \\computer\folder in one field; here they are two, so nobody types
// backslashes on a phone keyboard.
import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    // Filled in again after a failed add.
    property string computer
    property string folder
    property string userName

    readonly property string computerName: computerField.text.trim()
    readonly property string folderName: folderField.text.trim()
    readonly property string accountName: userField.text.trim()
    readonly property string password: passwordField.text
    readonly property string shareName: "\\\\" + computerName + "\\" + folderName

    allowedOrientations: Orientation.All
    // From the fields: through the properties above, a refilled dialog reports
    // a binding loop.
    canAccept: computerField.text.trim() !== "" && !/[\\\/]/.test(computerField.text)
               && folderField.text.trim() !== ""

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column

            width: parent.width

            DialogHeader {
                acceptText: qsTr("Add")
                title: qsTr("Add network share")
            }

            TextField {
                id: computerField

                width: parent.width
                focus: true
                text: dialog.computer
                label: qsTr("Computer (name or address)")
                placeholderText: label
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                EnterKey.enabled: text.length > 0
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: folderField.focus = true
            }

            TextField {
                id: folderField

                width: parent.width
                text: dialog.folder
                label: qsTr("Shared folder")
                placeholderText: label
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                EnterKey.enabled: text.length > 0
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: userField.focus = true
            }

            TextField {
                id: userField

                width: parent.width
                text: dialog.userName
                label: qsTr("User name (optional)")
                placeholderText: label
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: passwordField.focus = true
            }

            PasswordField {
                id: passwordField

                label: qsTr("Password (optional)")
                placeholderText: label
                EnterKey.enabled: dialog.canAccept
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: dialog.accept()
            }
        }
    }
}
