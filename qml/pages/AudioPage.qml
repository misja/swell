// SPDX-License-Identifier: MIT
// The player's audio settings (spec 013), with its own labels and choices.
// Those it does not list are not shown. All are settings of the player, so
// other apps follow them too.
import QtQuick 2.0
import Sailfish.Silica 1.0
import Swell 1.0

Page {
    id: page

    // The player it was opened for.
    property QtObject player

    // Also not a secondary, whose settings are not measured (spec 013).
    readonly property bool _isCurrent: player !== null && players.current === player
                                       && player.groupRole !== Player.Secondary
    readonly property bool _read: _isCurrent && player.audioState === Player.SourcesRead
    readonly property bool _failed: _isCurrent && player.audioState === Player.SourcesFailed
    // What a reset gives is not known before it is read.
    readonly property bool _resetting: _shown("reset") && _settings.reset.value === "1"
    readonly property bool _canChange: _read && player.online && !_resetting
                                       && !resetRemorse.active
    readonly property var _settings: _read ? player.audioSettings : ({})
    readonly property bool _empty: !["eq-switch", "eq-treble", "eq-bass", "balance",
                                     "channelMode", "replayGainMode", "volumeLimits",
                                     "subwoofer", "eq-crossover"].some(_shown)

    // Opened again while a change ran, which allows no read.
    property bool _refreshDue: false

    allowedOrientations: Orientation.All

    function _refresh() {
        if (status !== PageStatus.Active) {
            return
        }
        if (_isCurrent) {
            _refreshDue = player.audioBusy
            player.refreshAudio()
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

    function _setting(key) {
        return _shown(key) ? _settings[key] : null
    }

    // For a slider; without a step the player's range cannot be used.
    function _range(key) {
        return _shown(key) && _settings[key].step ? _settings[key] : null
    }

    function _setLimits() {
        var dialog = pageStack.push(Qt.resolvedUrl("VolumeLimitsDialog.qml"),
                                    { setting: _settings.volumeLimits })
        dialog.accepted.connect(function() {
            if (page._isCurrent) {
                page.player.setAudioRange("volumeLimits", dialog.lowest, dialog.highest)
            }
        })
    }

    function _reset() {
        resetRemorse.execute(qsTr("Resetting audio settings"), function() {
            if (page._isCurrent) {
                page.player.pressAudioButton("reset")
            }
        })
    }

    Connections {
        target: page.player
        onAvailabilityChanged: page._refresh()
        onAudioBusyChanged: {
            if (page._refreshDue && !page.player.audioBusy) {
                page._refresh()
            }
        }
    }
    on_IsCurrentChanged: {
        if (!_isCurrent) {
            resetRemorse.cancel()
        }
        _refresh()
    }
    onStatusChanged: _refresh()

    RemorsePopup { id: resetRemorse }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            visible: page._shown("reset")

            MenuItem {
                enabled: page._enabled("reset")
                text: page._shown("reset") ? page._settings.reset.label : ""
                onClicked: page._reset()
            }
        }

        Column {
            id: column
            width: parent.width

            PageHeader {
                title: page.player ? page.player.name || page.player.host : ""
                description: qsTr("Audio")
            }

            TextSwitch {
                // Not visible, which is false while the page is covered too.
                readonly property bool _present: page._shown("eq-switch")

                visible: _present
                enabled: page._enabled("eq-switch")
                text: _present ? page._settings["eq-switch"].label : ""
                checked: _present && page._settings["eq-switch"].value
                automaticCheck: false   // follows the player
                onClicked: page.player.switchAudioSetting("eq-switch", !checked)
            }

            // The keys, not the settings: a new reading then keeps the sliders.
            Repeater {
                model: ["eq-treble", "eq-bass", "balance"]

                SettingSlider {
                    setting: page._range(modelData)
                    enabled: page._enabled(modelData)
                    onPicked: page.player.setAudioSetting(modelData, number)
                }
            }

            Repeater {
                model: ["channelMode", "replayGainMode"]

                SettingComboBox {
                    setting: page._setting(modelData)
                    enabled: page._enabled(modelData)
                    onPicked: page.player.setAudioSetting(modelData, value)
                }
            }

            // Not a ValueButton: it has no height while the page is covered.
            BackgroundItem {
                id: limitsItem

                visible: page._shown("volumeLimits")
                enabled: page._enabled("volumeLimits")
                opacity: enabled ? 1.0 : Theme.opacityLow
                onClicked: page._setLimits()

                Label {
                    id: limitsLabel
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    color: limitsItem.highlighted ? Theme.highlightColor : Theme.primaryColor
                    text: page._shown("volumeLimits") ? page._settings.volumeLimits.label : ""
                }
                Label {
                    anchors {
                        left: limitsLabel.right
                        leftMargin: Theme.paddingMedium
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }
                    truncationMode: TruncationMode.Fade
                    color: Theme.highlightColor
                    // The player's label has the unit.
                    text: page._shown("volumeLimits")
                          ? qsTr("%1 to %2").arg(page._settings.volumeLimits.lowest)
                            .arg(page._settings.volumeLimits.highest)
                          : ""
                }
            }

            SettingComboBox {
                setting: page._setting("subwoofer")
                enabled: page._enabled("subwoofer")
                onPicked: page.player.setAudioSetting("subwoofer", value)
            }

            // Last, as it comes and goes with the subwoofers.
            SettingSlider {
                setting: page._range("eq-crossover")
                enabled: page._enabled("eq-crossover")
                onPicked: page.player.setAudioSetting("eq-crossover", number)
            }
        }

        BusyIndicator {
            anchors.centerIn: parent
            size: BusyIndicatorSize.Large
            running: page._isCurrent && page.player.online && !page._read && !page._failed
        }

        ViewPlaceholder {
            readonly property bool _offline: page._isCurrent && !page.player.online

            enabled: page._isCurrent && (page._read ? page._empty : page._failed || _offline)
            text: page._read ? qsTr("No audio settings")
                             : _offline ? qsTr("Player not reachable")
                                        : qsTr("The player could not load this")
            hintText: _offline && !page._read ? qsTr("Swell will try again when it is back") : ""
        }

        VerticalScrollDecorator {}
    }
}
