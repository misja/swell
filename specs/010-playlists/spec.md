# Feature specification — 010 playlists: saving the queue, deleting a playlist

Status: 2026-12-02, built. Two scope reviews and a result review by a
separate agent applied (handoff, swell-review-76-2, swell-review-76-result).
Checked on the device 2026-12-02 (AC 6).

## Owner and linked issue

- Accountable owner: the primary assistant.
- Decision owner: the maintainer.
- Issue: misja/swell#76.
- Review: a separate agent reviews scope and design before implementation,
  and the result before the PR.

## Problem

The queue can be played, reordered and cleared, not kept. A user who has
put a queue together needs the official app to save it as a playlist, and
to delete a saved playlist again.

## Facts

- **The published API** (v1.7 §5): `/Save?name=<name>` saves the current
  queue as a playlist; the answer is `<saved><entries>N</entries></saved>`.
  Deleting a playlist is not in the PDF.
- **Measured** (NAD C 379, BluOS 4.18.26, 2026-11-28 22:37 and 22:46, a
  throwaway playlist, removed afterwards; #76):
  - `/Save?name=<name>` → `<saved><entries>8</entries></saved>`; the queue's
    length is unchanged, its `id` rises (64 → 66 after two saves).
  - The same name with a different queue (2026-11-28 23:02: 8 entries in
    order A saved, the last moved to the front, saved again) → the same
    answer, one playlist, holding 8 tracks in the new order. A save under an
    existing name **replaces** that playlist; it does not append and is not
    ignored. The playlist's tracks are `type="track"` items of
    `/Browse?key=BluOS:MG/BluOS-Playlist?playlist=<name>`.
  - `/Save?name=` (empty) → `<error>No name</error>`.
  - The Music root (`/Browse`) has a "Playlists" row (`BluOS:`) once a
    playlist exists. `/Browse?key=BluOS:&withContextMenuItems=1` lists a
    playlist as `type="playlist"` with an inline menu: `add-now`,
    `add-shuffle`, `add-next`, `add-last` and `delete`
    (`/Delete?name=<name>&service=BluOS`).
  - `/Delete?name=<name>&service=BluOS` → `<deleted><name></deleted>`;
    `/Playlists` is empty again.
  - A name with `&`, `#` and `é` is stored as entered; the inline `delete`
    URL carries it percent-encoded (`/Delete?name=<pct>&service=BluOS`) and
    deletes it (23:02).
  - 2026-11-30 21:13–21:14 (queue of 8, paused, no playlists before; the
    throwaway playlists removed afterwards, queue and state unchanged):
    - With no playlist, `/Browse?key=BluOS:&withContextMenuItems=1` → 200,
      `<browse serviceName="BluOS" type="playlists">` without items;
      `/Playlists` → `<playlists service="BluOS"></playlists>`.
    - `/Playlists` lists each playlist as `<name image="…">text</name>` in
      `<playlists service="BluOS">`; the text is the name as stored (`&amp;`
      for `&`; `#`, `é` as UTF-8). In `/Browse` the name is form-encoded in
      `browseKey`, `contextMenuKey`, `playURL` and the menu's action URLs
      (`+` for a space, `%26`, `%23`, `%C3%A9`).
    - Names are compared exactly after trimming: a name differing only in
      case (also `é`/`É`) or by a double inner space is a separate
      playlist; a leading or trailing space added no playlist (with the
      same queue, not told apart whether it replaced or was ignored).
    - Each save raised the `/Playlist` id (77 → 81 after four saves) and set
      the queue's `name` attribute to the saved name. `/Status` kept its
      `pid` (75) and etag throughout (until 21:13:49); not measured when it
      follows.
  - `delete` was not seen in other inline menus (23:02, first item at each
    level, three levels deep): Library root, sections and artist lists;
    Radio; Radio Paradise; TuneIn. Album and track menus were not reached.
  - 2026-12-01 (a queue of 9 from 2 albums, its first entry from the other
    album, saved under a new name by another controller): the playlist's
    `image` in `/Playlists` is the `/Artwork` URL of the queue's first entry
    at the save, not of the album most entries come from.
  - The queue's `name` attribute and `modified` (2026-11-30, and
    2026-12-01 21:37–21:51 with each action the inline menus offer; the
    queue put back afterwards, same tracks):
    - Set by a save and by a playlist's `playURL` (`/Load?service=BluOS&
      name=<name>`, the app's "Play all"); the `/Load` reply is
      `<loaded service="BluOS"><entries>N</entries></loaded>`.
    - Removed by an album's `playURL` (`/Add?playnow=1&…`): the queue is
      replaced and has no `name`.
    - Unchanged by every add: an album's `add-now`, `addAll-next`,
      `addAll-last` and a playlist's `add-now`, `add-next`, `add-last`, on a
      named queue (also adding another playlist) and on an unnamed one. Each
      add sets `modified="1"`, also on an unnamed queue; a save or `/Load`
      removes it. It also stays when the playlist is deleted.
    - With every add and `/Load` the `/Status` `pid` equalled the new
      `/Playlist` id at the next read (3 s).
- **Swell today:**
  - Music already shows a playlist with play, shuffle and add, from the
    inline menu (`bluos/client.cpp:247`, `bluos/xml.cpp:233-242`).
  - Since #88 the library passes on every action; `QmlBrowseModel::offered`
    (`src/qmlbrowsemodel.cpp`) leaves `delete` out, so no Delete is offered.
  - `Client::runAction` (`bluos/client.cpp:218-234`) sends a player's action
    URL unchanged; a reply without `<error>` is `actionDone(type)`, otherwise
    `commandFailed`.
  - `BrowsePage.onActionDone` shows "Added to the queue" for every action
    that does not start playback; a delete would land there.
  - No `/Playlists` request or parser exists yet.
  - After a save of a queue whose rows are all loaded (50 or fewer), the
    rows keep the old id (spec 002, #96), while a remove and a move need the
    player's id to equal it (`Client::processRemovals`,
    `Client::moveQueueEntry`): both are refused with "The queue has changed"
    until the next play or pause. Confirmed on the test double
    (2026-12-02), not on the device.
  - Presets delete with a remorse (spec 008); the rename dialog follows
    Jolla's `Sailfish/FileManager/RenameDialog.qml` (spec 008 I).

## Decisions (the maintainer)

1. An existing name: the dialog warns that it replaces that playlist
   (measured: a save under an existing name replaces it).
2. (2026-12-01) As simple as possible: follow the Sailfish guidelines and
   the interfaces Jolla's own apps offer, here Media player's new-playlist
   dialog; less is more. Another controller's save dialog (save, save as
   new, overwrite, a choice of service) was found confusing.

## Scope

Scope/design review by a separate agent, 2026-11-29: go with changes,
applied below (handoff, swell-review-76).

### Library (`bluos/`)

- `Client::saveQueue(name)` sends `/Save?name=<pct>` with the name it gets,
  every reserved character percent-encoded (`QUrl::toPercentEncoding`, as
  for preset names: `QUrlQuery` leaves `+` alone, and the player writes `+`
  for a space in its own URLs); the dialog trims it. Success only on a
  parsed `<saved><entries>N</entries></saved>` → `queueSaved(name)`;
  `<error>` (measured: `No name` for an empty name), an HTTP error or no
  answer → `commandFailed`. While a queue remove or move runs nothing is
  sent (`commandFailed`): the save holds the same edit state, and the menu
  item is disabled then.
- After `<saved>` the library reads the queue's new id as after its own
  delete (`Client::adoptQueueId`): one window read; the id is adopted when
  the player's queue has the same length and the same entry there,
  otherwise the queue is read again. A remove or move after the save is then
  checked against the new id (the maintainer, 2026-12-02, option a of the
  second scope review). A save by another controller is not covered: see
  Open.
- `Client::refreshPlaylistNames()` reads `/Playlists` (API v1.7) into the
  `playlistNames` property, for the replace warning; a failed read empties
  it. Its parser follows the measured reply
  (the text of the `<name>` elements of `<playlists>`, `&amp;` decoded,
  2026-11-30); it does not read `image`.
- Deleting needs nothing new: `runAction` sends the player's `delete` URL.
  `delete` is passed on wherever the player offers it; it was seen only on
  BluOS playlists (measured 2026-11-28), elsewhere unmeasured.

### App (`src/`, `qml/`)

- `QmlBrowseModel::offered` adds `delete`; `BrowsePage._actionText` gives it
  "Delete".
- Choosing Delete runs Silica's row remorse (`ListItem.remorseDelete`,
  Silica `ListItem.qml:65`), as the Queue rows do; Silica brings its own
  translated text. The closure keeps the player, as `_deletePreset` does.
  After the remorse the action's URL is sent. `onActionDone` gets a
  `delete` branch that reads the list again (`browseModel.load()`, as for
  favourites); a failure shows the usual notice. Cancelling sends nothing.
- The Queue page's pull-down menu gets "Save as playlist", enabled when the
  queue has entries, the player is online, and no reordering or removal is
  in progress, and Clear's remorse is not running (leaving the page would
  clear the queue at once; as PresetsPage keeps its delete remorse). It
  is the menu's top item. With an empty queue the pull-down menu is hidden (spec 002).
  It is offered whatever plays; a save while a stream, an input or Spotify
  plays is unmeasured.
- `SavePlaylistDialog.qml` follows Jolla Media player's new-playlist dialog
  (`com/jolla/mediaplayer/NewPlaylistDialog.qml`, jolla-mediaplayer 1.3.27,
  Sailfish OS 5.2.0.22): `Dialog` with `canNavigateForward`, an empty
  `DialogHeader { }` (Silica's own texts), an empty `TextField` with the
  placeholder "Playlist name", `EnterKey`; only a non-empty trimmed name
  can be accepted; the trimmed name is sent. All orientations, as Swell's
  other pages. No pre-filled
  name, no further choices. When the name equals an existing playlist's
  (exact, trimmed: as the player compares, measured 2026-11-30), the
  field's `description` says that playlist is replaced, without
  `errorHighlight` since saving stays possible: Jolla's dialogs say things
  about a typed name there (jolla-email 1.1.58 `RenameFolderDialog.qml`,
  `NewFolderDialog.qml`; sailfish-browser 3.0.3 `BookmarkEditDialog.qml`;
  the maintainer, 2026-12-02). The names are read when the dialog opens; a playlist added elsewhere meanwhile gets no
  warning. The dialog keeps the player it was opened for, as
  `_deletePreset` keeps its player.
- Own additions, named: the replace description (decision 1) and the
  `/Playlists` read behind it; the menu item's place at the top (the
  maintainer, 2026-12-02); the library's refusal during a queue edit.
- `queueSaved` → a notice "Saved as %1".
- The queue's `id` rises after a save; `QueueModel` handles it as spec 002
  describes (#96), and the library adopts it (above). To check on the
  device: the list does not jump, and a row can be removed and moved right
  after the save.
- Strings in de, nl and en: "Save as playlist" (menu item); "Playlist
  name" (placeholder); "This replaces the playlist %1." (description);
  "Saved as %1" (notice); "Delete" (menu item). The dialog header and the
  remorse text are Silica's. German and Dutch follow Jolla Media player's
  catalogs on the device (2026-12-02): "Name der Wiedergabeliste", "Naam
  van afspeellijst", Wiedergabeliste/afspeellijst, Löschen/Verwijderen.

## End states

| Situation | Sent | Shown |
| --- | --- | --- |
| Save with a new name | `/Save?name=` | notice; Playlists row in Music |
| Save with an existing name | `/Save?name=` after the dialog's warning | that playlist replaced (measured) |
| Save cancelled (swipe back) | nothing | unchanged |
| Empty name | nothing (dialog cannot accept) | — |
| Player answers `<error>` or fails | `/Save?name=` | failure notice |
| Offline | nothing | menu item disabled |
| Delete, remorse runs out | the `delete` URL | list read again, playlist gone |
| Delete, remorse cancelled | nothing | unchanged |
| Delete fails | the `delete` URL | failure notice; list unchanged |
| Last playlist deleted | the `delete` URL | the list read again is empty (measured: `type="playlists"` without items); the Music root keeps its Playlists row until Music is opened again |
| Names cannot be read, or not yet | `/Playlists` fails or is pending | no warning; saving still possible |
| Playlist added elsewhere while the dialog is open | `/Save?name=` | no warning; the player replaces it (measured) |
| Player switched or offline while the dialog is open | the save goes to the player it was opened for | offline: failure notice. Switched: no notice, as notices follow the current player |
| Save times out (10 s) though the player may have saved | `/Save?name=` | failure notice; if it was saved, a remove or move is refused until the next play or pause, as after another controller's save (Open) |
| Clear while the save runs | `/Save?name=`, `/Clear` | the empty queue; the save ends without adopting an id |
| Remove or move right after the save | the edit, checked against the adopted id | as before the save |
| Delete, player switched or offline during the remorse | the `delete` URL to the player of the list, or nothing if it is gone | failure notice when it fails |
| Delete, Music page left during the remorse | the `delete` URL at once (device, 2026-12-02: the countdown went, the playlist was deleted) | the list is not read again (only the page in front reacts) |
| A second delete's remorse runs when the first one's list is read again | the second `delete` URL after its countdown (device, 2026-12-02: it ran on, both deleted) | the list read again |
| Stream, input or Spotify playing | `/Save?name=` | offered; unmeasured |

## Open

- A save by another controller of a queue whose rows are all loaded leaves
  the rows at the old id, and Swell refuses a remove or move until the next
  play or pause (Facts, Swell today). This feature covers only Swell's own
  save; the other case is outside #76.
- Unmeasured: `/Save` and `/Playlists` error forms other than `No name`; a
  name-length limit; how long `/Save` takes on a long queue; whether a
  queue with streaming-service tracks saves completely; a leading or
  trailing space (replaced or ignored, not told apart).

## Out of scope

- A cover per track in a playlist: `/Browse` gives each track an
  `/Artwork` URL with an empty `songid`, which finds none (measured
  2026-12-02); the placeholder shows, for every BluOS playlist. #102.

- Adding one track to an existing playlist (`/AddToPlaylistOptions` →
  `/AddToPlaylist`, a playlist picker): a later step, measured and scoped on
  its own (#76).
- Renaming or editing a playlist: the player offers neither.
- Saving to another service (`/AddToPlaylistOptions?saveQueue=1`).
- The queue's `name`, `modified` and a playlist's `image` (measured above):
  not shown or read. No pre-filled name and no save over the loaded
  playlist (decision 2).
- Spotify (the maintainer, 2026-11-29): a separate case, not part of this
  feature. Its queue is not the player's queue (Spotify Connect); what Save
  does while Spotify plays is neither designed nor measured here.

## Acceptance criteria

1. "Save as playlist" on the Queue page saves the queue under the given
   name; the playlist appears under Music → Playlists and plays.
2. An empty name cannot be accepted; cancelling sends nothing.
3. A failure is shown; offline the item is disabled.
4. A saved playlist's menu in Music offers Delete; after the remorse it is
   gone; cancelling keeps it.
5. Tests: the exact requests, with a name holding `&`, `#` and `é`:
   `/Save?name=` percent-encoded and the `delete` URL sent as the player
   gave it; `offered("delete")`; `/Playlists` parsed with `&amp;` and empty;
   the answers above with a double that follows the measurement (only
   measured behaviour modelled; anything else marked invented); the end
   states; a remove and a move right after the save are sent; translations
   de, nl, en.
6. On the device: save, play, an existing name (per decision 1), delete,
   cancel, remove a row right after the save.
