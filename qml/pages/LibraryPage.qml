// SPDX-License-Identifier: MIT
// The music library of the current player: its network shares and reindexing
// (spec 011), and its settings (spec 015).
import QtQuick 2.0
import Sailfish.Silica 1.0
import Swell 1.0

Page {
    id: page

    readonly property QtObject _player: players.current
    // A secondary's /Status, and with it indexing, is its primary's copy.
    readonly property bool _hasLibrary: _player !== null && _player.groupRole !== Player.Secondary
    readonly property bool _unreachable: _hasLibrary && !_player.online && !_player.sharesRead
    readonly property bool _canChangeShares: _player !== null && _player.online
                                             && !_player.sharesBusy && !removeRemorse.active
    readonly property var _settings: _hasLibrary && !_unreachable ? _player.librarySettings
                                                                     : ({})
    readonly property var _settingKeys: ["resizeall", "server"]
    // The share last sent, for the dialog after a failed add; never the password.
    property var _lastShare: ({})

    allowedOrientations: Orientation.All

    function _shown(key) {
        return _settings[key] !== undefined && !_settings[key].hidden
    }

    function _refresh() {
        if (status === PageStatus.Active && _hasLibrary) {
            _player.refreshShares()
            _player.refreshLibrarySettings()
        }
    }

    // A player that became a secondary leaves nothing to show.
    function _closeWithoutLibrary() {
        if (status === PageStatus.Active && !_hasLibrary) {
            pageStack.pop()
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
        onAvailabilityChanged: page._refresh()
        onShareAdded: {
            page._lastShare = {}
            Notices.show(qsTr("Share added"), Notice.Short)
        }
    }
    // What was typed belongs to the player it was for.
    on_PlayerChanged: {
        _lastShare = {}
        _refresh()
    }
    on_HasLibraryChanged: _closeWithoutLibrary()
    onStatusChanged: {
        _refresh()
        _closeWithoutLibrary()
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
                description: qsTr("Music library")
            }

            SectionHeader {
                text: qsTr("Network shares")
                visible: page._hasLibrary && page._player.sharesRead
            }
            Repeater {
                model: page._hasLibrary ? page._player.shares : []

                SettingsRow {
                    icon: "image://theme/icon-m-file-folder"
                    text: modelData.name
                    onClicked: openMenu()
                    menu: Component {
                        ContextMenu {
                            MenuItem {
                                text: qsTr("Remove")
                                enabled: page._canChangeShares
                                onClicked: page._removeShare(modelData.name)
                            }
                        }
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

            SectionHeader {
                text: qsTr("Actions")
                visible: page._hasLibrary && !page._unreachable
            }
            SettingsRow {
                visible: page._hasLibrary && !page._unreachable
                enabled: page._canChangeShares
                icon: "image://theme/icon-m-add"
                text: qsTr("Add network share")
                onClicked: page._addShare()
            }
            // Not while the player indexes: it would do it all once more
            // (measured, spec 011).
            SettingsRow {
                visible: page._hasLibrary && !page._unreachable
                         && !(page._player.indexing > 0)
                enabled: page._canChangeShares
                icon: "image://theme/icon-m-sync"
                text: qsTr("Reindex")
                onClicked: page._player.reindex()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                height: Theme.itemSizeSmall   // as the row it replaces
                verticalAlignment: Text.AlignVCenter
                truncationMode: TruncationMode.Fade
                color: Theme.highlightColor
                text: qsTr("Indexing")
                visible: page._hasLibrary && !page._unreachable && page._player.indexing > 0
            }

            SectionHeader {
                text: qsTr("Settings")
                visible: page._settingKeys.some(page._shown)
            }
            Repeater {
                model: page._settingKeys

                SettingSwitch {
                    setting: page._shown(modelData) ? page._settings[modelData] : null
                    enabled: page._player !== null && page._player.online && setting !== null
                             && setting.available
                    onClicked: page._player.switchLibrarySetting(modelData, !checked)
                }
            }
        }

        ViewPlaceholder {
            enabled: page._unreachable
            text: qsTr("Player not reachable")
            hintText: qsTr("Swell will try again when it is back")
        }

        VerticalScrollDecorator {}
    }
}
