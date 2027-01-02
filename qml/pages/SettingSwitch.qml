// SPDX-License-Identifier: MIT
// A setting the player describes that is on or off (specs 012 to 015). It follows
// the player, not the tap.
import QtQuick 2.0
import Sailfish.Silica 1.0

TextSwitch {
    // With label, explanation and value, or null when there is none to show.
    property var setting: null

    visible: setting !== null
    text: setting ? setting.label : ""
    description: setting ? setting.explanation : ""
    checked: setting !== null && setting.value
    automaticCheck: false
}
