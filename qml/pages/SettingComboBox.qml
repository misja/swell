// SPDX-License-Identifier: MIT
// A choice the player describes (specs 012 and 013). It follows the player, not
// the tap: automaticSelection is off, and the item is set when the page is there
// and when the choices or the current one change, as jolla-camera's settings
// page does for its storage.
import QtQuick 2.0
import Sailfish.Silica 1.0

ComboBox {
    id: field

    // With label, value and choices (value, name), or null when there is none
    // to show.
    property var setting: null
    readonly property var _choices: setting ? setting.choices : []
    readonly property string _current: setting ? setting.value : ""
    signal picked(string value)

    function _updateCurrentItem() {
        for (var i = 0; i < items.count; ++i) {
            var item = items.itemAt(i)
            if (item && item.choice === _current) {
                currentIndex = i
                currentItem = item
                return
            }
        }
        currentIndex = -1
        currentItem = null   // or Silica can take the first of new items
    }

    visible: setting !== null
    label: setting ? setting.label : ""
    automaticSelection: false
    Component.onCompleted: _updateCurrentItem()
    on_CurrentChanged: _updateCurrentItem()

    menu: ContextMenu {
        Repeater {
            id: items
            // Equal choices keep the items: the player's answer can come while
            // the menu is still closing.
            model: field._choices
            onModelChanged: field._updateCurrentItem()

            MenuItem {
                readonly property string choice: modelData.value

                text: modelData.name
                onClicked: field.picked(choice)
            }
        }
    }
}
