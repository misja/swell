// SPDX-License-Identifier: MIT
// The current player's inputs, from its settings (spec 012): which are shown,
// the way to the other settings of each, and how Bluetooth behaves. All are
// settings of the player, so other apps follow them too.
import QtQuick 2.0
import Sailfish.Silica 1.0
import Swell 1.0

Page {
    id: page

    readonly property QtObject _player: players.current
    // A secondary's inputs are not measured (spec 012).
    readonly property bool _hasInputs: _player !== null && _player.groupRole !== Player.Secondary
    readonly property bool _read: _player !== null && _player.sourcesState === Player.SourcesRead
    readonly property bool _hasBluetooth: _read && _player.bluetoothModes.length > 0
    readonly property bool _offline: _player !== null && !_player.online
    readonly property bool _canChange: _read && _player.online && !_player.sourcesBusy

    // Opened again while a change ran, which allows no read.
    property bool _refreshDue: false

    allowedOrientations: Orientation.All

    function _refresh() {
        if (status === PageStatus.Active && _hasInputs) {
            _refreshDue = _player.sourcesBusy
            _player.refreshSources()
        }
    }

    function _closeWithoutInputs() {
        if (status === PageStatus.Active && !_hasInputs) {
            pageStack.pop()
        }
    }

    Connections {
        target: _player
        onAvailabilityChanged: page._refresh()
        onSourcesBusyChanged: {
            if (page._refreshDue && !_player.sourcesBusy) {
                page._refresh()
            }
        }
    }
    on_PlayerChanged: _refresh()
    on_HasInputsChanged: _closeWithoutInputs()
    onStatusChanged: {
        _refresh()
        _closeWithoutInputs()
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            PageHeader {
                title: _player ? (_player.name !== "" ? _player.name : _player.host) : ""
                description: qsTr("Inputs")
            }

            SectionHeader {
                text: qsTr("Visible inputs")
                visible: sources.count > 0
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: sources.count > 0
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("Press and hold an input for its other settings")
            }

            // As the networks in Jolla's WLAN settings (WlanItem.qml): a tap
            // switches, the menu leads to the rest.
            Repeater {
                id: sources
                model: page._read ? page._player.sources : []

                ListItem {
                    id: input

                    contentHeight: visibleSwitch.height
                    enabled: page._canChange
                    menu: ContextMenu {
                        MenuItem {
                            text: qsTr("Settings")
                            onClicked: pageStack.push(Qt.resolvedUrl("InputPage.qml"), {
                                player: page._player,
                                inputId: modelData.id,
                                inputName: modelData.name
                            })
                        }
                    }

                    IconTextSwitch {
                        id: visibleSwitch

                        text: modelData.name
                        icon {
                            width: Theme.iconSizeSmallPlus
                            height: Theme.iconSizeSmallPlus
                            sourceSize.width: Theme.iconSizeSmallPlus
                            sourceSize.height: Theme.iconSizeSmallPlus
                            fillMode: Image.PreserveAspectFit
                            color: Theme.primaryColor
                            source: modelData.image
                        }
                        checked: !modelData.hidden
                        automaticCheck: false   // follows the player
                        onClicked: page._player.setSourceHidden(modelData.id, checked)
                        // It takes the press, so the item does not see it.
                        onPressAndHold: input.openMenu()
                    }
                }
            }

            SectionHeader {
                text: qsTr("Bluetooth")
                visible: page._hasBluetooth
            }
            SettingComboBox {
                enabled: page._canChange
                setting: page._player && page._hasBluetooth ? {
                    label: qsTr("Mode"),
                    value: page._player.bluetoothMode,
                    choices: page._player.bluetoothModes
                } : null
                onPicked: page._player.setBluetoothMode(value)
            }
            // Last, as it can fill a page. Not the field's description: a
            // ComboBox has no height while the page is covered, and with this
            // text the page would then lose its scroll position.
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: page._hasBluetooth
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
                text: page._player ? page._player.bluetoothExplanation : ""
            }
        }

        BusyIndicator {
            anchors.centerIn: parent
            size: BusyIndicatorSize.Large
            running: page._player !== null && page._player.online
                     && page._player.sourcesState === Player.SourcesUnread
        }

        ViewPlaceholder {
            enabled: page._read ? sources.count === 0 && !page._hasBluetooth
                                : page._offline || (page._player !== null
                                      && page._player.sourcesState === Player.SourcesFailed)
            text: page._read ? qsTr("No inputs")
                             : page._offline ? qsTr("Player not reachable")
                                             : qsTr("The player could not load this")
            hintText: page._offline && !page._read
                      ? qsTr("Swell will try again when it is back") : ""
        }

        VerticalScrollDecorator {}
    }
}
