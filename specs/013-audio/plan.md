# Plan — 013 audio settings

## Changes

- `bluos/xml`: `parseSourceSettings` becomes a parser for a settings page, given
  the page's id and the prefix of its names, with neutral names for its types; path, step, `dependsOn` and
  `dual-range` as in the spec.
- `bluos/client`: `refreshAudio`, `audioSettings`, `audioState`, `audioBusy`,
  `setAudioSetting`; `postForm`, `accepts` and the read limit are reused.
- `src/qmlplayer`: the settings as a map by key, with the function that does it
  for an input, which now also passes the names of the choices.
- `qml/pages`: `AudioPage.qml`, `VolumeLimitsDialog.qml`, a row on
  `PlayerSettingsPage.qml`.
- `translations/`: the new strings.

## Alternatives

- **Two sliders for the volume limits on the page itself**: both
  values are one setting and go in one request, and a change in loudness needs an
  explicit accept.
- **A slider with two handles of our own**: replaces a Silica part.
- **Fixed paths in Swell**: the page gives them, and they differ per setting.
- **Two sliders that push each other**: dragging the lowest up and back would
  leave the highest raised.
- **Reading only a second after each change**: every result would be a second
  late, for the sake of one setting.
- **Disabling the controls while a change runs**: built first; the maintainer found
  the wait annoying.
- **All changes in one batch with one read**: which one was refused or late is then
  hard to tell.
- **Sharing the state and busy flag of the inputs**: their changes end with other
  reads. The parser, the check of a value and the map for QML are shared.

## Tests

- `tests/xml`: the parser. Addresses in fixtures are placeholders.
  `tests/audio`: requests and replies against a double.
  `tests/qmlruntime`: the page and the dialog.
- By hand in the emulator, then on the device.
