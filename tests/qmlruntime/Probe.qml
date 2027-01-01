// SPDX-License-Identifier: MIT
// The expressions HomePage, BrowsePage and LetterIndex use on the models,
// and the app's Mpris component, each read as one string so the test
// compares plain text.
import QtQuick 2.0
import QtQml.Models 2.1
import Swell 1.0
import "../../qml"
import "../../qml/pages"

Item {
    id: probe

    readonly property QtObject _player: players.current

    // HomePage: presets and inputs
    readonly property int presetCount: _player ? _player.presets.length : -1
    readonly property int inputCount: _player ? _player.inputs.length : -1

    function presetAt(i) {
        var p = _player.presets[i]
        return [p.id, p.name, String(p.image), p.inputId].join("|")
    }
    function inputAt(i) {
        var p = _player.inputs[i]
        return [p.id, p.text, String(p.image), p.url].join("|")
    }
    // PresetTile._inputImage
    function inputImage(inputId) {
        for (var i = 0; i < _player.inputs.length; ++i) {
            if (_player.inputs[i].id === inputId) {
                return String(_player.inputs[i].image)
            }
        }
        return ""
    }
    function presetTile(i) {
        return presetTiles.itemAt(i).keys
    }
    function inputTile(i) {
        return inputTiles.itemAt(i).keys
    }

    Repeater {
        id: presetTiles
        model: probe._player ? probe._player.presets : []
        Item {
            readonly property string keys: [modelData.id, modelData.name, String(modelData.image),
                                            modelData.inputId].join("|")
        }
    }
    Repeater {
        id: inputTiles
        model: probe._player ? probe._player.inputs : []
        Item {
            readonly property string keys: [modelData.id, modelData.text, String(modelData.image),
                                            modelData.url].join("|")
        }
    }

    // LibraryPage: the shares (spec 011).
    function shares() {
        return _player.shares.map(function(s) { return s.name + "|" + s.userName }).join(" ")
                + " " + _player.shares.length + " " + _player.sharesRead
                + " " + (_player.indexing > 0)
    }
    // harbour-swell.qml: why an add failed.
    property string shareError
    function addShare(name) {
        shareError = ""
        _player.addShare(name, "", "")
        return ""
    }
    function lastShareError() { return shareError }
    Connections {
        target: _player
        onShareAddFailed: shareError = error === Player.ShareExists ? "exists"
                                       : error === Player.ShareNoAnswer ? "no answer"
                                       : error === Player.ShareRefused ? "refused" : "?"
    }
    function refreshShares() {
        _player.refreshShares()
        return ""
    }

    // InputsPage: the inputs and the Bluetooth modes (spec 012).
    function sources() {
        return _player.sources.map(function(s) {
            return [s.id, s.name, s.hidden].join("|")
        }).join(" ") + " " + (_player.sourcesState === Player.SourcesRead)
    }
    function bluetooth() {
        return _player.bluetoothModes.map(function(m) { return m.value + "|" + m.name }).join(" ")
                + " " + _player.bluetoothMode + " " + _player.bluetoothExplanation
    }
    function refreshSources() {
        _player.refreshSources()
        return ""
    }
    function hideSource(id) {
        _player.setSourceHidden(id, true)
        return ""
    }

    // HomePage and PlayerSettingsPage: firmware (spec 006).
    function firmware() {
        return [_player.upgradeAvailable, _player.upgradeVersion, _player.upgradeChecked,
                _player.firmwareVersion, _player.upgradePhase === Player.NoUpgrade, _player.upgradeStarted,
                typeof _player.availability].join(" ")
    }
    // UpgradeDialog.canAccept (copied from it) for the player it was opened
    // for: the current one, or the one held by holdPlayer().
    property QtObject _held
    function holdPlayer() {
        _held = _player
        return ""
    }
    function upgradeCanAccept(version) {
        var player = _held !== null ? _held : _player
        return String(player !== null && player === players.current && player.canStartUpgrade
                      && player.upgradeVersion === version)
    }
    // UpgradeDialog.onAccepted, then the start button's visible and enabled
    // (copied from PlayerSettingsPage.qml; keep both in step).
    function startUpgrade(version) {
        _player.startUpgrade(version)
        return ""
    }
    function upgradeButton() {
        var visible = _player.upgradeAvailable && _player.availability !== Player.Updating
                && !_player.upgradeStarted && _player.upgradePhase !== Player.UpgradeChecking
        return visible + " " + _player.canStartUpgrade
    }
    // HomePage's update notice (copied from HomePage.qml, updateNotice
    // visible and enabled; keep both in step): visible, and whether it opens
    // the dialog.
    function upgradeNotice() {
        var visible = _player.upgradeAvailable || _player.upgradeStarted
                || _player.upgradePhase === Player.UpgradeChecking
        var enabled = _player.canStartUpgrade
        return visible + " " + enabled
    }
    function upgradePhase() {
        switch (_player.upgradePhase) {
        case Player.NoUpgrade: return "none"
        case Player.UpgradeChecking: return "checking"
        case Player.UpgradeStarting: return "starting"
        case Player.UpgradeInstalling: return "installing"
        case Player.UpgradeDone: return "done"
        }
        return String(_player.upgradePhase)
    }

    // NowPlayingPage and PlayersPage: group values (spec 005).
    function group() {
        return [_player.groupRole === Player.Alone, _player.secondaryIds.length, _player.primaryReconnecting,
                _player.groupVolume, _player.groupBusy].join(" ")
    }
    Repeater {
        id: playerRows
        model: players
        Item {
            readonly property string keys: [model.groupRole, model.leaderId === "", model.memberNames.length,
                                            model.memberNames.join(","), model.volume, model.memberIds.length,
                                            model.canJoin, model.muted].join(" ")
        }
    }
    function playerRow() {
        return playerRows.itemAt(0).keys
    }

    // NowPlayingPage: shuffle and repeat (spec 009), the expressions the two
    // Switches and their push-up menu use.
    function setRepeatTo(name) {
        _player.setRepeat(Player[name])
        return ""
    }
    // NowPlayingPage: the seek slider's condition (#73).
    function seekable() {
        return _player.seekable
    }
    // The menu's condition (_queueModes): content, and the queue as the source.
    function queueModes() {
        return !(_player.online && !_player.hasContent) && !_player.streaming
    }
    function shuffleRepeat() {
        return [!_player.streaming, _player.shuffle, _player.repeat !== Player.RepeatOff,
                _player.repeat === Player.RepeatTrack].join(" ")
    }

    // QueuePage and the mini-player: the player's queue, a typed pointer.
    readonly property QtObject _queue: _player ? _player.queue : null
    function queue() {
        return [_queue !== null, typeof _queue.known, typeof _queue.length, typeof _queue.pid,
                typeof _queue.streaming, typeof _queue.currentIndex].join(" ")
    }

    // BrowsePage: rows and their context menus
    BrowseModel {
        id: listModel
        client: probe._player
        key: "List"
    }
    Repeater {
        id: rows
        model: listModel
        Item {
            readonly property var actions: model.actions
        }
    }
    function rowActions(i) {
        var a = rows.itemAt(i).actions
        var list = []
        for (var j = 0; j < a.length; ++j) {
            list.push([a[j].type, a[j].text, a[j].url].join(" "))
        }
        return a.length + ":" + list.join("|")
    }
    // _open(row) pushes the next page with parentActions: row.actions,
    // which _shuffleUrl reads there.
    property var parentActions: []
    function openRow(i) {
        parentActions = rows.itemAt(i).actions
    }
    function shuffleUrl() {
        for (var i = 0; i < parentActions.length; ++i) {
            if (parentActions[i].type === "add-shuffle") {
                return parentActions[i].url
            }
        }
        return ""
    }

    // The favourites row on the top level, and a row not read yet.
    BrowseModel {
        id: pagedModel
        client: probe._player
        key: "Paged"
    }
    Repeater {
        id: pagedRows
        model: pagedModel
        Item {}
    }
    readonly property int pagedCount: pagedRows.count

    BrowseModel {
        id: rootModel
        client: probe._player
        root: true
    }
    function rootRow(i) {
        // As BrowsePage reads it: model.actions.length.
        return rootModel.data(rootModel.index(i, 0), browseRoles.favourites) + " "
                + rootModel.data(rootModel.index(i, 0), browseRoles.actions).length
    }
    BrowseModel {
        id: indexModel
        client: probe._player
        key: "Index"
    }
    function unreadActions(row) {
        var a = indexModel.data(indexModel.index(row, 0), browseRoles.actions)
        return indexModel.data(indexModel.index(row, 0), browseRoles.loaded) + " " + a.length
    }

    // LetterIndex, the real component.
    LetterIndex {
        id: letterIndex
        letters: indexModel.letters
    }
    function letters() {
        var list = []
        for (var i = 0; i < letterIndex._letters.length; ++i) {
            list.push(letterIndex._letters[i].text + letterIndex._letters[i].row)
        }
        return list.join(" ")
    }

    // BrowsePage: an artist opens on its albums; its other links.
    BrowseModel {
        id: artistModel
        client: probe._player
        key: "Artist:X"
        expandFirst: true
    }
    function moreLinks() {
        var l = artistModel.moreLinks
        var list = []
        for (var i = 0; i < l.length; ++i) {
            list.push(l[i].text + " " + l[i].browseKey)
        }
        return l.length + ":" + list.join("|") + ":" + (linkButtons.count > 0 ? linkButtons.itemAt(0).keys : "")
    }
    Repeater {
        id: linkButtons
        model: artistModel.moreLinks
        Item {
            readonly property string keys: modelData.text + " " + modelData.browseKey
        }
    }

    // Mpris.qml, as harbour-swell.qml creates it.
    Mpris {
        id: mpris
        objectName: "mpris"
        player: probe._player
    }
    function mprisState() {
        return [mpris.playbackStatus, mpris.canControl, mpris.canPlay, mpris.canPause,
                mpris.canGoNext, mpris.canGoPrevious, mpris.hasShuffle, mpris.hasLoopStatus].join(" ")
    }
    function mprisMeta() {
        var m = mpris.metaData
        return [m.title, m.contributingArtist, m.albumTitle, m.artUrl, m.duration].join("|")
    }
    function mprisPosition() {
        return String(mpris.position)
    }
    // No current player at all (spec 003, AC3).
    Mpris {
        id: noPlayer
        serviceName: "harbour-swell-test"
        player: null
    }
    function mprisNone() {
        var m = noPlayer.metaData
        return [noPlayer.playbackStatus, noPlayer.canControl, noPlayer.canPlay, noPlayer.canPause,
                noPlayer.canGoNext, noPlayer.canGoPrevious, noPlayer.hasShuffle, noPlayer.hasLoopStatus].join(" ")
                + ":" + [m.title, m.contributingArtist, m.albumTitle, m.artUrl, m.duration].join("|")
    }

    readonly property bool ready: listModel.ready && rootModel.ready && indexModel.ready && artistModel.ready
    function loadAll() {
        listModel.load()
        pagedModel.load()
        rootModel.load()
        indexModel.load()
        artistModel.load()
    }

    // DragReorder over a DelegateModel (specs 008 G, 009 C), on a plain
    // ListView: the view's order during a drag, and how it is put back.
    ListModel {
        id: reorderList
    }
    DelegateModel {
        id: reorderModel
        model: reorderList
        delegate: Item {
            width: 100
            height: 10
            property string name: model.name
        }
    }
    ListView {
        id: reorderView
        width: 100
        height: 100
        model: reorderModel
    }
    Item {
        id: reorderProxy
        width: 100
        height: 10
    }
    property string reorderSent
    DragReorder {
        id: reorder
        view: reorderView
        delegateModel: reorderModel
        proxy: reorderProxy
        onMoveRequested: probe.reorderSent = from + ">" + to
    }
    function reorderReset() {
        reorderList.clear()
        var names = ["a", "b", "c", "d", "e", "f", "g"]
        for (var i = 0; i < names.length; ++i) {
            reorderList.append({ name: names[i] })
        }
        reorder.end()
        reorder.forget()
        reorderSent = ""
        return ""
    }
    function reorderOrder() {
        var names = []
        for (var i = 0; i < reorderModel.items.count; ++i) {
            names.push(reorderModel.items.get(i).model.name)
        }
        return names.join("")
    }
    // A view move, then the same move in the model (as after /Move): the
    // model's move must not move the row a second time, and the delegate stays.
    function compositor() {
        reorderReset()
        var lifted = reorderModel.items.create(1)
        reorderModel.items.move(1, 5)
        var before = reorderOrder()
        reorderList.move(1, 5, 1)
        var after = reorderOrder()
        var same = reorderModel.items.create(5) === lifted
        reorderReset()
        return [before, after, same].join(" ")
    }
    // Lift row from, let the dwell move it to, release: the move requested
    // and the order; then the page puts it back (the player refused).
    function reorderDropForward() { return reorderDrop(1, 4) }
    function reorderDropBackward() { return reorderDrop(5, 2) }
    function reorderDrop(from, to) {
        reorderReset()
        reorder._lift(reorderModel.items.create(from))
        reorderModel.items.move(from, to)
        var lifted = reorder.dragged !== null
        reorder.release()
        var dropped = reorderOrder()
        reorder.putBack()
        return [lifted, reorderSent, dropped, reorderOrder(), reorder.dragged === null].join(" ")
    }
    // Lift, move, then cancel (rotation, leaving): back, nothing requested.
    function reorderCancel() {
        reorderReset()
        reorder._lift(reorderModel.items.create(2))
        reorderModel.items.move(2, 6)
        var moved = reorderOrder()
        reorder.cancel()
        return [moved, reorderOrder(), reorderSent === "", reorder.dragged === null].join(" ")
    }
    // end(), which the pages call on a new list: the drag ends where it is,
    // and a later release sends nothing.
    function reorderEnd() {
        reorderReset()
        reorder._lift(reorderModel.items.create(1))
        reorderModel.items.move(1, 3)
        reorder.end()
        var ended = reorder.dragged === null
        var released = reorder.release()
        return [ended, released, reorderSent === ""].join(" ")
    }
}
