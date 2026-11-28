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
  - `BrowseModel::knownAction` (`bluos/browsemodel.cpp:36-46`) drops
    `delete`, so no Delete is offered.
  - Presets delete with a remorse (spec 008); the rename dialog follows
    Jolla's `Sailfish/FileManager/RenameDialog.qml` (spec 008 I).

## Decisions (the maintainer, 2026-11-28)

1. An existing name: the dialog warns that it replaces that playlist
   (measured: a save under an existing name replaces it).

## Scope

### Saving (Queue page)

- The Queue page's pull-down menu gets "Save as playlist", shown when the
  queue has entries.
- It opens a name dialog with the pattern of the preset rename dialog: a
  header, a name field, accept with the enter key, cancel by swiping back.
  Only a non-empty trimmed name can be accepted.
- `Client::saveQueue(name)` sends `/Save?name=<pct>`. `<saved>` → a notice
  "Saved as <name>"; `<error>`, an HTTP error or no answer →
  `commandFailed`, shown as the other command failures are.
- Offline: the menu item is disabled.
- The queue's `id` change after a save is handled by the existing queue
  model (re-read as for any id change); to be verified by a test.

### Deleting (Music)

- `delete` becomes a known action, with the text "Delete", only where the
  player offers it in an item's inline menu.
- Choosing it runs a remorse ("Deleting <name>"), as for presets. After the
  remorse Swell sends the action's URL; `<deleted>` → the list is read
  again; otherwise `commandFailed`.
- Cancelling the remorse sends nothing.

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
| Last playlist deleted | the `delete` URL | the Playlists row goes when the root is read again |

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
