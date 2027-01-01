// SPDX-License-Identifier: MIT
// A slider for a range the player describes (specs 012 and 013). It follows the
// player, and sends when it is let go.
import QtQuick 2.0
import Sailfish.Silica 1.0

Slider {
    id: slider

    // As in QmlPlayer's maps, or null when there is none to show.
    property var setting: null
    // Not while a change runs: a slider let go then keeps its value until the
    // player's answer is read.
    property bool canChange: false
    signal picked(int number)

    width: parent.width
    visible: setting !== null
    // A disabled Slider looks as an enabled one.
    opacity: enabled ? 1.0 : Theme.opacityLow
    label: setting ? setting.label : ""
    minimumValue: setting ? setting.minimum : 0
    // Without a setting above any minimum, as the two change in turn.
    maximumValue: setting ? setting.maximum : Number.MAX_VALUE
    stepSize: setting ? setting.step : 1
    valueText: setting ? (Math.round(value) + " " + setting.unit).trim() : ""
    // Another change, as a reset, can bring a new value before it is done.
    onSettingChanged: {
        if (setting && !down) {
            value = setting.value
        }
    }
    Binding {
        target: slider
        property: "value"
        value: slider.setting ? slider.setting.value : 0
        when: !slider.down && slider.canChange
    }
    onReleased: {
        var number = Math.round(value)
        if (setting && number !== setting.value) {
            picked(number)
        }
    }
}
