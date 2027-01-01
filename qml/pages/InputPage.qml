// SPDX-License-Identifier: MIT
// The settings the player has for one of its inputs (spec 012), with its own
// labels and explanations. Those it does not list for this input are not
// shown. Whether the input is shown at all is set on InputsPage.
import QtQuick 2.0
import Sailfish.Silica 1.0
import Swell 1.0

Page {
    id: page

    // The player it was opened for: another one can have the same ids.
    property QtObject player
    property string inputId
    property string inputName

    // Also not a secondary, whose inputs are not measured (spec 012).
    readonly property bool _isCurrent: player !== null && players.current === player
                                       && player.groupRole !== Player.Secondary
    readonly property bool _read: _isCurrent && player.sourceSettingsId === inputId
                                  && player.sourceSettingsState === Player.SourcesRead
    readonly property bool _failed: _isCurrent && player.sourceSettingsId === inputId
                                    && player.sourceSettingsState === Player.SourcesFailed
    readonly property bool _canChange: _read && player.online && !player.sourcesBusy
    readonly property var _settings: _read ? player.sourceSettings : ({})

    allowedOrientations: Orientation.All

    function _refresh() {
        if (status !== PageStatus.Active) {
            return
        }
        if (_isCurrent) {
            player.readSource(inputId)
        } else {
            pageStack.pop()
        }
    }

    function _shown(key) {
        return _settings[key] !== undefined && !_settings[key].hidden
    }

    function _enabled(key) {
        return _canChange && _shown(key) && _settings[key].available
    }

    function _set(key, value) {
        player.setSourceSetting(inputId, key, value)
    }

    function _rename() {
        var dialog = pageStack.push(Qt.resolvedUrl("RenamePresetDialog.qml"), {
            name: _settings.name.value,
            // About a second after a rename the player changes these
            // characters, or what it does with them is not known (spec 012).
            refused: /[^ -~]|[&+%=;]/,
            refusedText:
                qsTr("Use only the letters A–Z, digits and simple punctuation, not & + % = ;")
        })
        dialog.accepted.connect(function() {
            if (!page._isCurrent) {
                Notices.show(qsTr("Nothing was renamed."), Notice.Short)
                return
            }
            page._set("name", dialog.newName)
        })
    }

    function _pickIcon() {
        var picker = pageStack.push(Qt.resolvedUrl("InputIconPage.qml"), {
            title: _settings.icon.label,
            choices: _settings.icon.choices,
            current: _settings.icon.value
        })
        picker.picked.connect(function(value) {
            if (page._isCurrent) {
                page._set("icon", value)
            }
        })
    }

    function _iconImage() {
        if (!_shown("icon")) {
            return ""
        }
        var icon = _settings.icon
        for (var i = 0; i < icon.choices.length; ++i) {
            if (icon.choices[i].value === icon.value) {
                return icon.choices[i].image
            }
        }
        return ""
    }

    Connections {
        target: page.player
        onAvailabilityChanged: page._refresh()
    }
    on_IsCurrentChanged: _refresh()
    onStatusChanged: _refresh()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            PageHeader {
                title: page._shown("name") ? page._settings.name.value : page.inputName
                description: page.player ? page.player.name || page.player.host : ""
            }

            // Not ValueButtons: those cannot show an icon, and have no height
            // while the page is covered.
            BackgroundItem {
                id: nameItem

                visible: page._shown("name")
                enabled: page._enabled("name")
                opacity: enabled ? 1.0 : Theme.opacityLow
                onClicked: page._rename()

                Label {
                    id: nameLabel
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    color: nameItem.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: page._shown("name") ? page._settings.name.label : ""
                }
                Label {
                    anchors {
                        left: nameLabel.right
                        leftMargin: Theme.paddingMedium
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }
                    truncationMode: TruncationMode.Fade
                    textFormat: Text.PlainText
                    color: Theme.highlightColor
                    text: page._shown("name") ? page._settings.name.value : ""
                }
            }

            BackgroundItem {
                id: iconItem

                visible: page._shown("icon")
                enabled: page._enabled("icon")
                opacity: enabled ? 1.0 : Theme.opacityLow
                onClicked: page._pickIcon()

                Label {
                    id: iconLabel
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    color: iconItem.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: page._shown("icon") ? page._settings.icon.label : ""
                }
                HighlightImage {
                    anchors {
                        left: iconLabel.right
                        leftMargin: Theme.paddingMedium
                        verticalCenter: parent.verticalCenter
                    }
                    width: Theme.iconSizeSmallPlus
                    height: Theme.iconSizeSmallPlus
                    sourceSize.width: width
                    sourceSize.height: height
                    fillMode: Image.PreserveAspectFit
                    color: Theme.highlightColor
                    source: page._iconImage()
                }
            }

            // The keys, not the settings: a new reading then keeps the switches.
            Repeater {
                model: ["lowLatency", "isMqaSource", "groupCompress"]

                TextSwitch {
                    // Not visible, which is false while the page is covered too.
                    readonly property bool _present: page._shown(modelData)

                    visible: _present
                    enabled: page._enabled(modelData)
                    text: _present ? page._settings[modelData].label : ""
                    description: _present ? page._settings[modelData].explanation : ""
                    checked: _present && page._settings[modelData].value
                    automaticCheck: false   // follows the player
                    onClicked: page.player.switchSourceSetting(page.inputId, modelData, !checked)
                }
            }

            // Last, as it comes and goes with the A/V mode.
            Slider {
                id: latency

                readonly property var _setting: page._shown("latency")
                                                && page._settings.latency.step
                                                ? page._settings.latency : null

                width: parent.width
                visible: _setting !== null
                enabled: page._enabled("latency")
                label: _setting ? _setting.label : ""
                minimumValue: _setting ? _setting.minimum : 0
                // Without a setting above any minimum, as the two change in turn.
                maximumValue: _setting ? _setting.maximum : Number.MAX_VALUE
                stepSize: _setting ? _setting.step : 1
                valueText: _setting ? Math.round(value) + " " + _setting.unit : ""
                // Follows the player, except while it is held or a change runs.
                Binding {
                    target: latency
                    property: "value"
                    value: latency._setting ? latency._setting.value : 0
                    when: !latency.down && page._canChange
                }
                onReleased: {
                    var picked = Math.round(value)
                    if (_setting && picked !== _setting.value) {
                        page._set("latency", picked)
                    }
                }
            }
        }

        BusyIndicator {
            anchors.centerIn: parent
            size: BusyIndicatorSize.Large
            running: page._isCurrent && page.player.online && !page._read && !page._failed
        }

        ViewPlaceholder {
            enabled: page._isCurrent && !page._read && (page._failed || !page.player.online)
            text: page._isCurrent && !page.player.online ? qsTr("Player not reachable")
                                                         : qsTr("The player could not load this")
            hintText: page._isCurrent && !page.player.online
                      ? qsTr("Swell will try again when it is back") : ""
        }

        VerticalScrollDecorator {}
    }
}
