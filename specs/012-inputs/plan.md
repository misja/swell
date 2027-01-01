# Plan — 012 inputs

## Changes

- `bluos/xml`: `Source`, `BluetoothMode`, `CaptureSettings`,
  `parseCaptureSettings`.
- `bluos/client`: `sources`, `sourcesState`, `sourcesBusy`, `bluetoothModes`,
  `bluetoothMode`, `bluetoothExplanation`; `refreshSources`,
  `setSourceHidden`, `setBluetoothMode`; `postForm` reused, the reads as for
  the shares; `refreshInputs` reads in that way too, so that a read from
  before a change can be ended.
- `src/qmlplayer`: the lists as lists of maps; `switchSourceSetting`, so that
  the player's `ON` and `OFF` stay out of the pages.
- `qml/pages/PlayerSettingsPage.qml`: an overview with rows to the pages.
- `qml/pages/LibraryPage.qml`: the Music library section, moved there.
- `qml/pages/SettingsRow.qml`: a row with an icon.
- `qml/pages/InputsPage.qml`: new.
- `RenamePresetDialog.qml` with a property for the names to accept and the text
  for others, not set for a preset.
- `translations/`: the new strings.
- The settings of one input: `parseSourceSettings`; `Client::readSource`,
  `sourceSettings`, `setSourceSetting`; `InputPage.qml` and `InputIconPage.qml`,
  the grid of icons.

Platform parts: `IconTextSwitch`, `TextSwitch`, `Slider`, `ComboBox`,
`ContextMenu`, `GridItem`, `HighlightImage`, `BusyIndicator` and
`ViewPlaceholder`, all of Sailfish.Silica.

## Alternatives

- **Reading "Hide source" of every input**: exact on every model, but it is
  one path, read at most once a second: about 8 s for nine inputs. The two
  lists say the same on the player measured.
- **A plain row "Inputs" under Player**: built first. On the phone it was hard to
  find and did not look like something to tap.
- **A section "Inputs" with one row "Set up inputs"**, beside a section for the
  library: says the same twice.
- **A button "Set up inputs"**: clear, tried on the phone, but the rows of Jolla's
  settings look calmer.
- **A `ValueButton` with the inputs shown**: names only one of the things behind
  it.
- **The switches on `PlayerSettingsPage` itself**: nine rows above the library
  and the firmware.
- **A context menu "Hide" on Home**: a hidden input would have no place to be
  shown again.
- **Bluetooth as a switch**: it has four modes, two of which hide it.
- **Own texts for the modes**: the player sends them translated, and Qt already
  sends the language.
- **Reading Bluetooth again when `syncStat` changes**: `syncStat` also changes
  for other things, and `/Status` has it late. The value sent is kept.

- **Renaming on Home**: its list lacks the hidden inputs and has entries without
  a name setting.
- **Sending any name, as the official app does**: the name then changes by
  itself a second later.
- **Encoding the name twice**, as the player decodes it twice: relies on a fault
  in the player, and gives a wrong name where that is fixed. Not tried.

- **The explanation of the Bluetooth modes in an `ExpandingSection`** (tried in
  the emulator): its header is the largest text on the page, for the least
  important part. Below the inputs the text can stay as it is.
- **A list that opens a page for each input, without a switch**, as in the
  official app: hiding six inputs then takes about 18 actions instead of 6.
- **A page that draws any setting the player describes**: more than the
  exception to #40 allows.
- **The other settings in a spec of their own**: the maintainer wants
  everything about the inputs in this one.

## Tests

- `tests/xml`: the parser.
- `tests/sources`: the requests and replies, against a double that follows
  evidence.md.
- `tests/qmlruntime`: the values as QML sees them, and `InputsPage`,
  `InputPage` and `InputIconPage` themselves, without a window.
- By hand in the emulator, then on the device.
