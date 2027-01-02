# Plan — 015 settings of the music library, and a restart

## Changes

- `bluos/client`: a third page of settings (spec 014); the restart.
- `bluos/oneshot`: a form to post, and a signal with the answer.
- `src/qmlplayer`: the settings as a map by key.
- `qml/pages`: the section on `LibraryPage.qml`, `RestartDialog.qml`, the menu on
  `PlayerSettingsPage.qml`. The switch that three pages each had becomes
  `SettingSwitch.qml`.
- `translations/`: the new strings.

## Alternatives

- **The restart on the page of the music library or of the name**: it concerns the
  whole player.
- **A remorse timer instead of a dialog**: nothing is removed, and the sound stops for
  everyone who listens.
- **`Updating` for a restart too**: it follows `/SyncStatus` and the version, and
  tells the user that firmware is installed.

## Tests

- `tests/audio`: the settings. `tests/firmware`: the restart as measured, and each end
  state. `tests/qmlruntime`: the pages and the dialog.
- By hand in the emulator, then on the device.
