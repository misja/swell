# Feature specification — 012 inputs: their settings, and Bluetooth

Status: 2027-01-01. Agreed by the maintainer and built; the reviews, tests and
what is still to be checked are in evidence.md and tasks.md.

## Owner and linked issue

- Accountable owner: the primary assistant.
- Decision owner: the maintainer.
- Issue: misja/swell#111.
- Review: a separate agent reviews scope and design before implementation,
  and the result before the PR.

## Problem

A player has more inputs than are in use, and each has settings of its own.
Changing those, and how Bluetooth behaves, needs the official app.

## Facts

- **The published API** (v1.7) gives the inputs
  (`/RadioBrowse?service=Capture`), but no request to hide one.
- **Read from the player** (NAD C 379, BluOS 4.18.26, 2026-12-31):
  - `/Settings?id=capture` ("Customize sources") holds a `menuGroup` for each
    input, hidden or not, with its name and icon, and
    `id="capture-<input id>"`. It does not say which are hidden.
  - The page of one input, `/Settings?id=capture-<input id>`, holds the
    setting `capture-<input id>-hide`, "Hide source", `class="boolean"`, value
    `ON` or `OFF`, in a group with `url="/setting"`. It also holds the name,
    the icon, MQA pass-through, A/V mode, lip-sync delay and compressed
    grouped audio.
  - An input is in `/RadioBrowse?service=Capture`, with the same input id,
    exactly when its "Hide source" is `OFF` (9 of 9).
  - Bluetooth is in that list under another id, `input0`. The settings page
    also has a ninth input named "Bluetooth" (`xdynamic-Source9`), hidden.
    What that one is, is not known.
  - The capture page also holds `bluetoothAutoplay`, `class="list"`,
    `url="/audiomodes"`: Manual (0), Automatic (1), Guest (2), Disabled (3),
    with one explanation of all four. By that text Guest and Disabled take
    Bluetooth out of the list of sources, Guest disconnects it when another
    source is chosen, and Disabled lets no device connect.
  - The names of the modes and the explanation follow `Accept-Language`, also
    in the form Qt sends by itself from the system's language
    (`nl-NL,en,*`). Names of inputs do not.
  - `:11000/Settings?…` redirects (301) to port 11001.
- **Measured** (2026-12-31, evidence.md), on the API port:
  - `POST /setting` with `capture-xdynamic-Source7-hide=OFF` or `=ON`, and
    `POST /audiomodes` with `bluetoothAutoplay=0` or `=1`: HTTP 200, empty body.
  - The list of inputs has the change at once. The Bluetooth value was still
    the old one in a read right after, and the new one in the next (seen
    once). After the other change the first read had the new one.
  - A Bluetooth change raises `syncStat` in `/SyncStatus`. After an input
    change `syncStat` stays the same.
  - `POST /setting` with `capture-xdynamic-Source7-name=<name>`: HTTP 200,
    empty body, the new name at once on the settings page and on the input's
    own page. `syncStat` stays the same.
  - The player then handles the name a second time, 0.8 to 1.3 s later, and
    this changes some names for good: `é` and `ü` became `?`, `+` a space,
    `%41` an `A`, and everything from `&` on was dropped. That fits decoding it
    once more as form data. A plain name, `"`, `'`, `<`, `>`, `#` and a `%`
    before a space stayed. With `=` and `;` in the name the input was not on
    the settings page for a moment; whether that comes from the name is not
    known.
- **Which inputs have a name setting:** those of the settings page. Home's list
  can hold others: Bluetooth as `input0`, and a streaming service that is
  connected.
- **Other clients** (supporting only): the player's web app sends `ON` or
  `OFF` under the setting's name to its url. nodeplay
  (`nodeplay/api.py`, `set_setting`, read 2026-12-31) does the same as a
  urlencoded `POST` to port 11000.
- **The official app** (Android, seen 2026-12-31): Player → "Customize sources"
  lists Bluetooth with its mode first, then the nine inputs. The explanation of
  the modes shows only in the dialog that picks one. Each input opens a page of
  its own with all its settings, "Hide source" at the bottom. azzurro (6ef9ada)
  has the same list and pages, with an explanation as small wrapped text under
  its setting.
- **An input's settings page** (read 2026-12-31) describes each setting: its
  class, value, explanation and what it depends on. Lip-sync delay is 50 to
  150 ms in steps of 10 and needs A/V mode on; A/V mode and MQA pass-through
  exclude each other. MQA pass-through is on the digital inputs and the CD
  player only. The icon is one of 21.
- **The player's own page cannot be used:** it does not start on Gecko 115
  (#40).
- **Swell now:** Home reads the inputs again each time it becomes active, so
  it follows a change made elsewhere. A preset that selects an input shows that
  input's icon while the input is in the list, otherwise the preset's own.
  `refreshInputs()` does nothing while a read is in flight, and the same path
  is read at most once a second.
- **Silica** (SDK target 5.2.0.23): `TextSwitch` has `checked`, `busy` and
  `automaticCheck`. `ComboBox` has `currentIndex`, `description` and a menu. A
  pick writes `currentIndex`, which ends a binding on it, unless
  `automaticSelection` is off. Replacing its items can set it to 0, and
  disabling it with the menu open or closing clears the item
  (`private/ComboBoxController.qml`). `automaticSelection` is there in
  Sailfish OS 5.1 too, the oldest release Swell installs on (silica 1.2.154).

## Decisions (the maintainer, 2026-12-31)

1. A further exception to #40, which rules out own forms on the undocumented
   settings tree: only for the settings of the inputs and for the Bluetooth
   mode.
2. Bluetooth is in scope, with the player's four modes.
3. All settings the player has for an input are in scope: hidden, name, icon,
   A/V mode, lip-sync delay, compressed grouped audio and MQA pass-through.
   First only hiding was; the name and then the rest were added the same day.
4. The ninth input, also named "Bluetooth", is shown, as in the official app.
5. 2027-01-01, after trying it on the phone: the settings page is an overview,
   and the music library (spec 011) gets a page of its own.

## Scope

### Library (`bluos/`)

- `Client::refreshSources()` reads `/Settings?id=capture` and the inputs.
  `sources` lists every input of the settings page with its id, name and icon,
  as the player sends them, and whether it is hidden: not in the list of
  inputs. `sourcesState` is unread, read or failed; a failed read after a good
  one keeps the last list and stays read.
- `Client::setSourceHidden(id, hidden)` posts
  `capture-<id>-hide=ON|OFF` to `/setting`, for an id in `sources` only.
  An unknown id or mode is `commandFailed`, and so is a change before the
  first read; nothing is sent.
- `bluetoothModes` (value and name), `bluetoothMode` and
  `bluetoothExplanation` come from the same page; empty when the player has no
  such setting. `Client::setBluetoothMode(value)` posts
  `bluetoothAutoplay=<value>` to `/audiomodes`, for a value in the list only.
- Both use `postForm` (no redirect followed). Success is HTTP 200 without an
  `<error>`. Anything else is `commandFailed`.
- One change at a time, and only while online. `sourcesBusy` is true from the
  post: for an input until the read that follows it has ended, up to about a
  second later, for Bluetooth until the answer. Another change is then
  refused, and nothing is sent. A read of what the change concerns that began
  before the post is aborted and does not count, as with the shares.
- After an input change the inputs are read again, whatever the answer. When
  the player accepted it but the input is not in the state sent, that is
  `commandFailed` too.
- After a successful Bluetooth change `bluetoothMode` is the value sent, without
  reading it: a read right after can still give the old value. A read of the
  settings page asked for then waits a second, by the limit on reads. The
  inputs are read again, as Guest and Disabled take Bluetooth out of them.
  After a failure the settings page is read again too.
- `sources`, `bluetoothModes` and `bluetoothMode` have a signal each, sent only
  when the content changes.
- No retry by Swell.

### Library, the settings of one input

- `Client::readSource(id)` reads `/Settings?id=capture-<id>` for an id in
  `sources`. `sourceSettings` holds all that page describes, in its order and in
  the player's words: key (`name`, `icon`, `lowLatency`, ...), label, class,
  value, explanation, help address, the choices or the range with step and unit,
  whether what it depends on is met, and whether the player wants it hidden when
  it is not. It is emptied when another input is asked for; a failed read of the
  same one keeps the last values. `sourceSettingsState` is unread, read or
  failed.
- `Client::setSourceSetting(id, key, value)` posts
  `capture-<id>-<key>=<value>` to `/setting`, for the input that was read and a
  setting that is available, and only a value the page offers: one of the
  choices, a step in the range, `ON` or `OFF`, or any text. Otherwise it is
  `commandFailed` and nothing is sent. The rules of the other changes hold.
  Hiding has its own call, as it needs no read of the input's page.
- An id that is not in `sources` fails at once, without a request.
- After the answer, whatever it is, the input's page is read again;
  `sourcesBusy` lasts until that read has ended. When it fails or does not show
  the value sent, that is `commandFailed`. This only shows that the player
  accepted a name, not that it keeps it: the player changes a name only about a
  second later. Then the inputs are read, for the name and the icon.
- All reads of `/Settings` share the limit of one a second, so a page or the
  result of a change can take that long.
- A change records whether it hides or sets, and whether its result is being
  read. Only the read that belongs to it ends it, and `stop()` ends it only
  while that read is due or runs.
- The library sends any text; which names are offered is the app's choice.

### App (`src/`, `qml/`)

- `PlayerSettingsPage` becomes an overview: the player's name, model and
  firmware version, a section "Settings" with a row "Inputs" and a row "Music
  library", and the firmware update. Each row opens a page; the shares and
  reindexing (spec 011) move to `LibraryPage`, where they work as before.
  Options for one input go on that input's page, options for all on
  `InputsPage`.
- These rows, and those on `LibraryPage`, are a theme icon and a text, as in
  Jolla's settings (`SettingsPageLink.qml`, and "Add user" in `users.qml`). The
  theme has no icon for an audio input; the inputs have an arrow going in. A tap
  on a share opens its menu, as on a fingerprint in Jolla's settings.
- `InputsPage`:
  - under "Visible inputs" an `IconTextSwitch` for each input, with its icon, on
    when it is shown, in the player's order. `automaticCheck` is off: the switch
    follows the player. A long press opens a menu with "Settings", which opens
    `InputPage`. This is the form of the network list in Jolla's WLAN settings
    (`WlanItem.qml`: tap to switch, "Details" in the menu). A line above the
    list says "Press and hold an input for its other settings";
  - then, under "Bluetooth", a `ComboBox` "Mode" with the player's modes, not
    shown when the player has no such setting. It follows the player:
    `automaticSelection` is off, and the item is set when the page is there
    and when the modes, the mode or the player change, as jolla-camera's
    settings page does;
  - last the player's explanation of the modes, as small plain text. Not as the
    `description` of the `ComboBox`: with it the page jumps to the top after
    another page was open, as a `ComboBox` has no height while its page is
    covered (`ValueButton.qml`).
- The pages get on and off as true and false, and a range's value as a number:
  `QmlPlayer` translates the player's `ON` and `OFF` both ways
  (`switchSourceSetting`).
- `InputPage` has a fixed place for each setting Swell knows, shown when the
  player lists it, with the player's label, explanation and value:
  - name: a row that opens the dialog that renames a preset;
  - icon: a row with the icon that opens a page with a grid of the choices;
  - A/V mode, MQA pass-through and compressed grouped audio: a `TextSwitch`
    with the explanation as its description, following the player;
  - lip-sync delay: a `Slider`, last because it goes away with A/V mode. It is
    sent when it is let go and only when changed, and follows the player except
    while it is held or a change runs.
  Not a page for any setting the player may describe: #40 rules that out.
- The rows for name and icon have a fixed height. A `ValueButton` has none
  while its page is covered, and cannot show an icon.
- Hiding is not repeated on this page: the list has it, in the opposite sense
  of the player's "Hide source". The help address of A/V mode is not shown.
- A setting whose condition is not met is disabled, or left out when the player
  says so (lip-sync delay without A/V mode).
- The page keeps the player it was opened for, and closes when another player
  becomes the current one: ids can be the same on another player.
- Icons are drawn in the colours of the ambience (`HighlightImage`); they are
  white.
- About a second later the player has changed `é`, `&`, `+` and `%41` in a name
  (evidence.md); `é` and `&` also when the official app sent it. For an input
  the dialog therefore accepts printable ASCII without `&`, `+`, `%`, `=` and
  `;`. Refusing every `%` is simpler than a rule for `%41`; `=` and `;` are
  refused because what they do is not known. With another character in the
  field the dialog cannot be accepted, and the field's description says "Use
  only the letters A–Z, digits and simple punctuation, not & + % = ;". Renaming
  a preset stays as it is.
- The app calls them inputs, as Home does; the official app says sources.
- Everything is disabled while a change runs and while offline.
- The pages read when they become active and when the player comes online,
  `InputsPage` also when the current player changes; when a change runs at that
  moment, it reads after it.
- The section "Settings" is hidden while the shown player is a secondary: what
  its list of inputs holds is not measured, and for its library see spec 011.
  Offline the rows work, as the pages show that state.
- A failure shows the usual fixed notice.
- Texts from the player are shown as it sends them. Swell's own strings are in
  de, nl and en, with Jolla's terms where they exist.

## End states

| Situation | Sent | Shown |
| --- | --- | --- |
| Page opened, player switched or back online | the settings page and the inputs | the switches and the mode |
| Not read yet, online | the same | busy indicator |
| Not read yet, offline | nothing | "Player not reachable", as Browse shows it |
| Never read, the read fails | the same | "The player could not load this", the text Browse already uses |
| Read before, the read fails | the same | the last values |
| Player without inputs and without the Bluetooth setting | the same | "No inputs" |
| Input switched on or off | one `/setting`, then the inputs | the controls are disabled, then the new state; Home follows |
| Every input switched off | one `/setting` each | all off; Home has no inputs, or only Bluetooth |
| The input that is playing is switched off | one `/setting` | the switch is off; what the player does with the sound is not measured |
| An input, shown or hidden, renamed | one `/setting`, then the input's page, then the inputs | the controls are disabled, then the new name; Home follows |
| Player switched while the dialog is open | nothing | "Nothing was renamed.", as for a preset |
| Name empty or unchanged | nothing | the dialog cannot be accepted |
| Name with a character the player does not keep | nothing | the dialog cannot be accepted and says what can be used |
| An input's page opened | its settings page | busy indicator, then the settings |
| It cannot be read, or the input is gone | the same; nothing when the inputs read before lack it | "The player could not load this" |
| The player becomes a secondary while the list or an input's page is open | nothing | the page closes, once it is the page on top |
| Another player becomes the current one while an input's page is open | nothing | the page closes; a dialog or the icons on it stay until left, and then change nothing |
| A setting changed there | one `/setting`, then the input's page, then the inputs | the controls are disabled, then the player's state |
| A setting this input does not have | nothing | not shown |
| A value outside the list or range | nothing | cannot be chosen |
| Bluetooth mode chosen | one `/audiomodes`, then the inputs | the new mode; Home follows |
| The mode that is already set | nothing | unchanged |
| Refused, HTTP error, redirect, no answer, or an input that did not change | the request, once | failure notice; the state as read again |
| A second change while one runs | nothing | the controls are disabled |
| Offline | nothing | the controls are disabled |
| Player let go by Swell during a change | nothing more | carried out or not; no notice |
| Player switched or page left after sending | the request | carried out; a failure is not shown for a player that is no longer current |
| Changed in another app while the page is open | nothing | the old state, until the page is opened again |

## Open

- `=` and `;` in a name: the input was briefly missing from the settings page,
  and the result was not read. Not tried again; the dialog refuses both.
- Punctuation other than `"`, `'`, `<`, `>` and `#` was not tried; that it is
  kept is assumed.
- Whether an input renamed to a plain name can also be missing from the settings
  page for a moment. The change reads the input's page again at once; the list
  is read again when it is opened.
- Other firmware may keep more characters; the dialog refuses them there too.
- Not measured: the new name in the list of inputs (the input renamed was
  hidden); an empty or a very long name; whether a preset made from the input
  keeps the old name.
- Not measured: Guest and Disabled; hiding the input that plays; a preset that
  selects a hidden input; how the player answers a value it refuses. If that is
  an empty 200 too, a refused Bluetooth mode shows until the next read.
- Not measured: what a change does to the sound of the input that plays;
  a value outside the list or range; MQA pass-through on while A/V mode is on.
- Other models and firmware: whether each input's id is the same in both
  lists. Where it is not, an input that is shown would have its switch off.

## Out of scope

- Other parts of the settings tree (#40).
- Hiding inputs in Swell only: the setting is the player's (spec 001).
- Following a change by another app while the page is open.

## Acceptance criteria

0. An input renamed has the new name in Swell and in the official app,
   also after some seconds. The dialog accepts no name with a
   character the player is known to change.
1. An input switched off is gone from Home and from the official app; switched
   on, it is back.
2. The Bluetooth mode chosen is the one the official app shows.
3. A failure is shown, and the page then has the player's state.
4. Tests: the exact requests; the lists with hidden and shown inputs; no
   Bluetooth setting; the late Bluetooth value; a refusal, a redirect, no
   answer and an input that did not change; a read in flight during a change;
   one change at a time; the `ComboBox` after a pick, a refusal and a new read;
   the end states. For renaming: the exact request, a hidden input, a
   refusal, no answer, a failed read, a name that did not change, a settings
   read from before the change, a stop during the result read, the dialog's
   rule, and a preset renamed as before. The double follows evidence.md,
   anything else is marked invented. Translations de, nl, en.
5. In the emulator: the page and its states. On the device: one input off and
   on, seen in the official app too; Bluetooth to Manual and back; one input
   renamed and back.
6. An input's page shows the settings that input has on the player, and
   no others. Each one changed in Swell shows the same in the official app.
   What depends on another setting follows it.
7. Tests for the page of an input: the parser on the pages measured;
   the exact request for each class; a value outside the list or range is not
   sent; the dependencies; a refusal, no answer and a value that did not
   change; the input or the player switched during a read or a change.
8. On the device: on one hidden input the icon, A/V mode, lip-sync delay
   and compressed grouped audio changed and set back.
