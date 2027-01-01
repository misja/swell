// SPDX-License-Identifier: MIT
// The lowest and the highest volume of the player (spec 013). One setting of
// the player with two values, for which Silica has no slider; both are sent at
// once, and only when accepted, as they can make the player louder.
import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    // As in QmlPlayer's maps, when the dialog was opened.
    property var setting
    readonly property int lowest: Math.round(lowestSlider.value)
    readonly property int highest: Math.round(highestSlider.value)
    readonly property bool _apart: highest > lowest && highest - lowest >= setting.minimumDistance

    allowedOrientations: Orientation.All
    canAccept: _apart && (lowest !== setting.lowest || highest !== setting.highest)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader { title: dialog.setting.label }

            Slider {
                id: lowestSlider
                width: parent.width
                label: qsTr("Lowest volume")
                minimumValue: dialog.setting.minimum
                maximumValue: dialog.setting.maximum
                stepSize: dialog.setting.step
                value: dialog.setting.lowest
                valueText: Math.round(value) + " " + dialog.setting.unit
            }
            Slider {
                id: highestSlider
                width: parent.width
                label: qsTr("Highest volume")
                minimumValue: dialog.setting.minimum
                maximumValue: dialog.setting.maximum
                stepSize: dialog.setting.step
                value: dialog.setting.highest
                valueText: Math.round(value) + " " + dialog.setting.unit
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: !dialog._apart
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
                text: qsTr("The highest must be at least %1 above the lowest")
                      .arg(dialog.setting.minimumDistance + " " + dialog.setting.unit)
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("The player keeps its volume between these limits. It becomes "
                           + "louder at once when the lowest is above the current volume. "
                           + "The same volume number can sound louder or softer than before.")
            }
        }

        VerticalScrollDecorator {}
    }
}
