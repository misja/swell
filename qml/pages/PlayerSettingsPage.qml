// SPDX-License-Identifier: MIT
// The current player's settings, from Home's pull-down menu: the music
// library's network shares and reindexing (spec 011), and firmware (spec 006),
// whether the player offers an update, starting it, and how it goes.
import QtQuick 2.0
import Sailfish.Silica 1.0
import Swell 1.0

Page {
    id: page

    readonly property QtObject _player: players.current
    readonly property bool _updating: _player !== null && _player.availability === Player.Updating
    // The last start sent nothing (Player.upgradeStartRefused).
    property bool _refused: false

    // A secondary's /Status, and with it indexing, is its primary's copy.
    readonly property bool _hasLibrary: _player !== null && _player.groupRole !== Player.Secondary
    readonly property bool _canChangeShares: _player !== null && _player.online
                                             && !_player.sharesBusy && !removeRemorse.active
    // The share last sent, for the dialog after a failed add; never the password.
    property var _lastShare: ({})

    allowedOrientations: Orientation.All

    function _refreshShares() {
        if (status === PageStatus.Active && _player) {
            _player.refreshShares()
        }
    }

    // The dialog keeps the player it was opened for.
    function _addShare() {
        var player = _player
        var dialog = pageStack.push(Qt.resolvedUrl("AddShareDialog.qml"), _lastShare)
        dialog.accepted.connect(function() {
            if (!player || players.current !== player) {
                Notices.show(qsTr("Nothing was added."), Notice.Short)
                return
            }
            page._lastShare = {
                computer: dialog.computerName,
                folder: dialog.folderName,
                userName: dialog.accountName
            }
            player.addShare(dialog.shareName, dialog.accountName, dialog.password)
        })
    }

    // The remorse is the page's, not the row's: a list read again recreates
    // the rows. Leaving the page carries it out at once (RemorsePopup.qml:186).
    function _removeShare(name) {
        var player = _player
        removeRemorse.execute(qsTr("Removing %1").arg(name), function() {
            if (!player || players.current !== player) {
                Notices.show(qsTr("Nothing was removed."), Notice.Short)
                return
            }
            player.removeShare(name)
        })
    }

    Connections {
        target: _player
        onUpgradeStartRefused: page._refused = true
        onAvailabilityChanged: page._refreshShares()
        onShareAdded: {
            page._lastShare = {}
            Notices.show(qsTr("Share added"), Notice.Short)
        }
    }
    // A refusal, and what was typed, belong to the player they were for.
    on_PlayerChanged: {
        _refused = false
        _lastShare = {}
        _refreshShares()
    }

    // Opening the page asks again.
    onStatusChanged: {
        if (status === PageStatus.Active && _player) {
            _player.checkUpgrade()
            _player.refreshShares()
        }
    }

    RemorsePopup { id: removeRemorse }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            PageHeader {
                title: _player ? (_player.name !== "" ? _player.name : _player.host) : ""
                description: qsTr("Settings")
            }

            SectionHeader { text: qsTr("Player") }

            DetailItem {
                label: qsTr("Model")
                value: _player ? _player.modelName : ""
                visible: value !== ""
            }
            DetailItem {
                label: qsTr("Firmware version")
                value: _player ? _player.firmwareVersion : ""
                visible: value !== ""
            }

            SectionHeader {
                text: qsTr("Music library")
                visible: page._hasLibrary
            }

            Repeater {
                model: page._hasLibrary ? page._player.shares : []

                ListItem {
                    id: shareItem

                    contentHeight: Theme.itemSizeSmall
                    menu: Component {
                        ContextMenu {
                            MenuItem {
                                text: qsTr("Remove")
                                enabled: page._canChangeShares
                                onClicked: page._removeShare(modelData.name)
                            }
                        }
                    }

                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        truncationMode: TruncationMode.Fade
                        color: shareItem.highlighted ? Theme.highlightColor : Theme.primaryColor
                        text: modelData.name
                    }
                }
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                text: qsTr("No network shares")
                visible: page._hasLibrary && page._player.sharesRead
                         && page._player.shares.length === 0
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                text: qsTr("Indexing")
                visible: page._hasLibrary && page._player.indexing > 0
            }

            Item {
                width: 1
                height: Theme.paddingLarge
                visible: page._hasLibrary
            }

            ButtonLayout {
                visible: page._hasLibrary

                Button {
                    text: qsTr("Add network share")
                    enabled: page._canChangeShares
                    onClicked: page._addShare()
                }
                // Not while the player indexes: it would do it all once more
                // (measured, spec 011).
                Button {
                    text: qsTr("Reindex")
                    visible: page._hasLibrary && !(page._player.indexing > 0)
                    enabled: page._canChangeShares
                    onClicked: page._player.reindex()
                }
            }

            SectionHeader { text: qsTr("Firmware") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                text: {
                    if (!_player) {
                        return ""
                    }
                    switch (_player.upgradePhase) {
                    case Player.UpgradeChecking:
                    case Player.UpgradeStarting:
                        return qsTr("Starting update")
                    case Player.UpgradeInstalling:
                        return qsTr("The player is updating. This takes a few minutes.")
                    case Player.UpgradeRestarting:
                        return qsTr("Restarting")
                    case Player.UpgradeDone:
                        return qsTr("Updated to %1").arg(_player.firmwareVersion)
                    case Player.UpgradeNotStarted:
                        return qsTr("The update did not start. Restart Swell to try again.")
                    case Player.UpgradeUnfinished:
                        return qsTr("The update did not finish. Restart Swell to try again.")
                    }
                    if (_updating) {
                        return qsTr("The player is updating. This takes a few minutes.")
                    }
                    if (page._refused) {
                        return qsTr("The update was not started.")
                    }
                    if (_player && _player.upgradeAvailable) {
                        return _player.upgradeVersion !== ""
                                ? qsTr("Firmware %1 is available.").arg(_player.upgradeVersion)
                                : qsTr("A firmware update is available.")
                    }
                    // Only once the player has answered a check.
                    return _player && _player.upgradeChecked ? qsTr("No update found.") : ""
                }
                visible: text !== ""
            }

            Item { width: 1; height: Theme.paddingLarge }

            // Only with an update on offer, and not once a start was sent;
            // disabled while a start is not possible (offline, say).
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: _player !== null && _player.upgradeAvailable && !_updating
                         && !_player.upgradeStarted && _player.upgradePhase !== Player.UpgradeChecking
                enabled: _player !== null && _player.canStartUpgrade
                text: qsTr("Start update")
                onClicked: {
                    page._refused = false
                    pageStack.push(Qt.resolvedUrl("UpgradeDialog.qml"), {
                        player: _player,
                        version: _player.upgradeVersion
                    })
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
