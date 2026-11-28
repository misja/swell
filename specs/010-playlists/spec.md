# Feature specification — 010 playlists: saving the queue, deleting a playlist

Status: 2026-11-28, draft. Scope/design review by a separate agent pending.
No code yet.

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
  - `delete` was not seen in other inline menus (23:02, first item at each
    level, three levels deep): Library root, sections and artist lists;
    Radio; Radio Paradise; TuneIn. Album and track menus were not reached.
- **azzurro** (jzbz/azzurro 6852dc7): the same `/Save` and `/Delete` shapes
  (`docs/protocol.md`, "Saved playlists have no id"); renaming or editing a
  playlist is offered nowhere by the player.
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
  - Presets delete with a remorse (spec 008); the rename dialog follows
    Jolla's `Sailfish/FileManager/RenameDialog.qml` (spec 008 I).

## Decisions (the maintainer, 2026-11-28)

1. An existing name: the dialog warns that it replaces that playlist
   (measured: a save under an existing name replaces it).

## Scope

Scope/design review by a separate agent, 2026-11-29: go with changes,
applied below (handoff, swell-review-76).

### Library (`bluos/`)

- `Client::saveQueue(name)` sends `/Save?name=<pct>` (`encoded(QUrlQuery)`).
  An empty trimmed name is refused without a request. Success only on a
  parsed `<saved><entries>N</entries></saved>` → `queueSaved(name)`;
  `<error>`, an HTTP error or no answer → `commandFailed`.
- `Client::fetchPlaylistNames()` reads `/Playlists` (API v1.7) and reports
  the names, for the replace warning. Its parser follows the measured reply
  (to measure, see Open).
- Deleting needs nothing new: `runAction` sends the player's `delete` URL.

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
  in progress.
- `SavePlaylistDialog.qml` on the pattern of the preset rename dialog
  (`Dialog`, `DialogHeader`, `TextField`, `EnterKey`): only a non-empty
  trimmed name can be accepted. When the name equals an existing playlist's
  (exact, trimmed), a label says that playlist is replaced. The names come
  from `fetchPlaylistNames` when the dialog opens.
- `queueSaved` → a notice "Saved as %1".
- The queue's `id` rises after a save; `QueueModel` reads it again as for
  any id change. Checked on the device that the list does not jump.
- Strings in de, nl and en: "Save as playlist", "Name", the replace
  warning, "Saved as %1", "Delete".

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
| Last playlist deleted | the `delete` URL | the player's answer for the empty `BluOS:` list (to measure); the Music root keeps its Playlists row until Music is opened again |
| Names cannot be read | `/Playlists` fails | no warning; saving still possible |

## Open (to measure before building)

- `/Playlists` with at least one playlist, including a name with special
  characters: the parser follows it.
- The `BluOS:` list once the last playlist is gone.
- Whether the player matches names ignoring case or spaces. Until measured,
  the warning uses an exact trimmed match: an open risk.

## Out of scope

- Adding one track to an existing playlist (`/AddToPlaylistOptions` →
  `/AddToPlaylist`, a playlist picker): a later step, measured and scoped on
  its own (#76).
- Renaming or editing a playlist: the player offers neither.
- Saving to another service (`/AddToPlaylistOptions?saveQueue=1`).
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
5. Tests: the exact `/Save` and `/Delete` requests; the answers above with a
   double that follows the measurement; the end states; translations de,
   nl, en.
6. On the device: save, play, an existing name (per decision 1), delete,
   cancel.
