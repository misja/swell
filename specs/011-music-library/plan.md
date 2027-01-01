# Plan — 011 music library

Written on 2026-12-29 after the build, from the spec's Scope.

## Changes

- `bluos/xml`: `Status.indexing`, `Share`, `Shares`, `parseShares`, `hasRoot`.
- `bluos/client`:
  - properties `indexing`, `sharesRead`, `sharesBusy`; `shares()`;
  - `refreshShares`, `addShare`, `removeShare`, `reindex`;
  - `shareAdded`, `shareAddFailed(ShareError)`, `shareRemoved`;
  - `postForm`, a POST that follows no redirect; `own`, taken out of
    `request`, for the ownership and deadline of both.
- `src/qmlplayer`: `shares` as a list of maps.
- `qml/pages/LibraryPage.qml`: the shares and reindexing. Until spec 012 a
  section of `PlayerSettingsPage.qml`.
- `qml/pages/AddShareDialog.qml`: the form.
- `qml/harbour-swell.qml`: the notices of a failed add.
- `translations/`: the new strings, in Jolla's terms where they exist.

Platform parts: `Dialog`, `PasswordField`, `RemorsePopup`, `ContextMenu`,
`ButtonLayout` and `Notices`, all of Sailfish.Silica.

## Alternatives

- **The player's own page in a WebView** (#40): it does not work in the
  WebView of the target.
- **Drawing the player's settings tree**: ruled out by #40; the exception is
  for shares and reindexing only.
- **One field for `\\computer\folder`**, as the player has: backslashes on a
  phone keyboard. Two fields instead.
- **Keeping the dialog open until the player answers**: a Silica dialog closes
  when it is accepted. It opens filled in again instead.
- **One fixed notice for a failed add**: it did not say what to check.
- **Sending `/Reindex` after an add or a remove**: the player indexes by
  itself, and would do it once more.
- **A number that tells an old list from a new one**: built first, then
  replaced. A read in flight is aborted when a change or a newer read starts,
  with a `QTimer` for the one-second rule and a `QPointer` to the reply, as for
  `/Status`.
- **A check of our own in `canAccept`**: built first, then replaced by
  `acceptableInput` on the fields, as Jolla's `ManualProxyDialog.qml` does.

## Tests

- `tests/xml`: the parsers.
- `tests/shares`: the requests and replies, against a double that follows
  evidence.md.
- `tests/qmlruntime`: the values as QML sees them.
- By hand in the emulator: the section, the dialog and the notices.
