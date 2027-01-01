// SPDX-License-Identifier: MIT
// The settings of the player itself (spec 014): its name, indicator and display,
// with its own labels and choices. Those it does not list are not shown.
import QtQuick 2.0
import Sailfish.Silica 1.0
import Swell 1.0

Page {
    id: page

    // The player it was opened for.
    property QtObject player

    // Also not a secondary, whose settings are not measured (spec 014).
    readonly property bool _isCurrent: player !== null && players.current === player
                                       && player.groupRole !== Player.Secondary
    readonly property bool _read: _isCurrent && player.playerState === Player.SourcesRead
    readonly property bool _failed: _isCurrent && player.playerState === Player.SourcesFailed
    readonly property bool _canChange: _read && player.online
    readonly property var _settings: _read ? player.playerSettings : ({})
    readonly property bool _empty: !["nodename", "ledbrightness",
                                     "lcd-volumedisplay"].some(_shown)

    // Opened again while a change ran, which allows no read.
    property bool _refreshDue: false

    allowedOrientations: Orientation.All

    function _refresh() {
        if (status !== PageStatus.Active) {
            return
        }
        if (_isCurrent) {
            _refreshDue = player.playerBusy
            player.refreshPlayerSettings()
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

    function _rename() {
        var dialog = pageStack.push(Qt.resolvedUrl("RenamePresetDialog.qml"), {
            name: _settings.nodename.value,
            pattern: _settings.nodename.pattern,
            refusedText: _settings.nodename.patternError
        })
        dialog.accepted.connect(function() {
            if (!page._isCurrent) {
                Notices.show(qsTr("Nothing was renamed."), Notice.Short)
                return
            }
            page.player.setPlayerSetting("nodename", dialog.newName)
        })
    }

    Connections {
        target: page.player
        onAvailabilityChanged: page._refresh()
        onPlayerBusyChanged: {
            if (page._refreshDue && !page.player.playerBusy) {
                page._refresh()
            }
        }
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
                title: page.player ? page.player.name || page.player.host : ""
                description: qsTr("Name and display")
            }

            SettingValue {
                visible: page._shown("nodename")
                enabled: page._enabled("nodename")
                label: page._shown("nodename") ? page._settings.nodename.label : ""
                value: page._shown("nodename") ? page._settings.nodename.value : ""
                onClicked: page._rename()
            }

            SettingComboBox {
                setting: page._shown("ledbrightness") ? page._settings.ledbrightness : null
                enabled: page._enabled("ledbrightness")
                onPicked: page.player.setPlayerSetting("ledbrightness", value)
            }

            TextSwitch {
                // Not visible, which is false while the page is covered too.
                readonly property bool _present: page._shown("lcd-volumedisplay")

                visible: _present
                enabled: page._enabled("lcd-volumedisplay")
                text: _present ? page._settings["lcd-volumedisplay"].label : ""
                description: _present ? page._settings["lcd-volumedisplay"].explanation : ""
                checked: _present && page._settings["lcd-volumedisplay"].value
                automaticCheck: false   // follows the player
                onClicked: page.player.switchPlayerSetting("lcd-volumedisplay", !checked)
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
            text: page._read ? qsTr("No player settings")
                             : _offline ? qsTr("Player not reachable")
                                        : qsTr("The player could not load this")
            hintText: _offline && !page._read ? qsTr("Swell will try again when it is back") : ""
        }

        VerticalScrollDecorator {}
    }
}
