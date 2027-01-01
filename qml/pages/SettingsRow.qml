// SPDX-License-Identifier: MIT
// A row with a theme icon and a text, as in Jolla's settings ("Add user" in
// jolla-settings users.qml).
import QtQuick 2.0
import Sailfish.Silica 1.0

ListItem {
    id: row

    property alias icon: image.source
    property alias text: label.text

    contentHeight: Theme.itemSizeSmall
    opacity: enabled ? 1.0 : Theme.opacityLow

    Icon {
        id: image
        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        highlighted: row.highlighted
    }
    Label {
        id: label
        anchors {
            left: image.right
            leftMargin: Theme.paddingMedium
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        truncationMode: TruncationMode.Fade
        textFormat: Text.PlainText
        highlighted: row.highlighted
    }
}
