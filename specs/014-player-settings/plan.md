# Plan — 014 settings of the player itself

## Changes

- `bluos/client`: the state of a page of settings in one private struct, of which
  there are two; the functions of spec 013 take it as argument. The public ones
  for the sound stay as they are.
- `bluos/xml`: `pattern` and `patternError` of a setting.
- `src/qmlplayer`: the settings as a map by key.
- `qml/pages`: `PlayerPage.qml`, a row on `PlayerSettingsPage.qml`, a pattern for
  `RenamePresetDialog.qml`. The row with a label and a value, which the pages of
  an input and the sound each had, becomes `SettingValue.qml`.
- `translations/`: the new strings.

## Alternatives

- **A class of its own for a page of settings**: needs a way back into `Client`
  for its requests, the limit and the signals.
- **A second copy of the code**: each fault to be corrected twice.
- **One generic public function for a page**: changes the functions for the sound
  without a gain for the app.
- **The three settings on `PlayerSettingsPage` itself**: rows would appear in it
  after the read, between sections that also serve a secondary.

## Tests

- `tests/xml`: the page. `tests/audio`: requests and replies, and the two pages
  next to each other. `tests/qmlruntime`: the page and the dialog.
- By hand in the emulator, then on the device.
