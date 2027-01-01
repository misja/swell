// SPDX-License-Identifier: MIT
// A setting with its value, which opens a dialog (specs 012, 013 and 014). Not a
// ValueButton: that has no height while the page is covered.
import QtQuick 2.0
import Sailfish.Silica 1.0

BackgroundItem {
    id: item

    property alias label: labelItem.text
    property alias value: valueItem.text

    opacity: enabled ? 1.0 : Theme.opacityLow

    Label {
        id: labelItem
        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
    }
    Label {
        id: valueItem
        anchors {
            left: labelItem.right
            leftMargin: Theme.paddingMedium
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        truncationMode: TruncationMode.Fade
        textFormat: Text.PlainText
        color: Theme.highlightColor
    }
}
