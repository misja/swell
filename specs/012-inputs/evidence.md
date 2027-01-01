# Evidence — 012 inputs

## 2026-12-31, hiding an input and the Bluetooth mode (NAD C 379, BluOS 4.18.26)

12:38–12:39 (UTC+1), with curl, with the maintainer's approval. The posts
urlencoded, to the API port (11000). Line 2 (`xdynamic-Source7`) was hidden and
Bluetooth was on Automatic; both were set back.

| Request | Reply | Read after it |
| --- | --- | --- |
| `/setting`, `capture-xdynamic-Source7-hide=OFF` | HTTP 200, empty, <0.1 s | Line 2 in `/RadioBrowse?service=Capture` at once; the setting is `OFF` |
| the same with `=ON` | the same | Line 2 gone at once; the setting is `ON` |
| `/audiomodes`, `bluetoothAutoplay=0` | the same | value 1 right after, 0 in the next read |
| the same with `=1` | the same | value 1 |

- `syncStat` in `/SyncStatus`: 115 during the input changes, 116 after the
  first Bluetooth change, 117 after the second. `/Status` still had 115 right
  after.
- A long poll on `/Status` returned about 0.3 s after the first input change.
  One observation; a cause other than the change is not ruled out. `prid` and
  `syncStat` in it were the same. A long poll on `/SyncStatus` ran its full
  20 s.
- Afterwards the settings page and the pages of all nine inputs were identical
  to those read before.
- The late Bluetooth value was seen within some milliseconds of the post. In
  the second change the page of an input was read first.
- Not tried: Guest and Disabled, refused values, a playing input.

13:18–13:19, the name of the same input, with the maintainer's approval; it
stayed hidden. Each name urlencoded, to `/setting`; HTTP 200, empty, at once
on both settings pages.

| Name sent | Name 3 s later |
| --- | --- |
| `Swell test` | the same (after 2 s) |
| `Test & é + 100% "x"` | `Test ` (after 2 s) |
| `A é ü B` | `A ? ? B`; after 0.8 s two invalid characters, after 1.3 s this |
| `A + B` | `A   B`, after 0.8 s |
| `A 100% B` | the same |
| `A %41 B` | `A A B`, after 0.8 s |
| `A "x" 'y' <z>` | the same |
| `A # B` | the same |
| `A = B; C` | not read: the input was missing from the settings page once, and the run stopped |

- `A & B` alone was not tried. `syncStat` and `prid` stayed the same.
- The official Android app does no better: `Café & Bar`, entered there by the
  maintainer, became `Caf? ` on both settings pages, and shows as such in that
  app.
- Afterwards the name was set back; the settings page, the pages of all nine
  inputs and the list of inputs were identical to those read before.

Read only, the same day:

- "Hide source" of the nine inputs against `/RadioBrowse?service=Capture`: the
  three that are `OFF` are in it, the six that are `ON` are not.
- `/Settings?id=capture` with `Accept-Language`: `nl`, `nl-NL`, `nl-NL,en,*`
  Dutch; `de`, `de-DE,en,*` German; `fi` Finnish; `en-GB,*` and `nl_NL.UTF-8`
  English.
- `:11000/Settings?id=capture` answers 301 to port 11001.

## 2026-12-31, the other settings of an input (same player, paused)

- On one hidden analog input A/V mode, lip-sync delay (50 to 80 and back),
  compressed grouped audio and the icon were changed and set back; on one
  hidden digital input A/V mode off, MQA pass-through on, and both back. Each
  was one `POST /setting` with `capture-<id>-<key>=<value>`.
- All twelve posts gave HTTP 200 with an empty body in 3 to 5 ms. The first
  read after it, about 10 ms later, had the new value, and no other setting of
  the input changed in the next 2 s.
- Lip-sync delay kept its value while A/V mode was off.
- Only the icon also changed `/Settings?id=capture`. `/Status` showed none of
  the changes. Both inputs were hidden, so their place in the list of inputs
  was not seen.
- Afterwards the pages of both inputs, `/Settings?id=capture` and the list of
  inputs were byte-identical to those before.
- Labels and explanations come in Dutch and German with `Accept-Language`.
- The 21 icons are white 96x96 PNG images with transparency.
- Not measured: a change to the input that is playing, a value outside the list
  or range, and MQA pass-through on while A/V mode is on.

## Tests, 2026-12-31 and 2027-01-01

SailfishOS-5.2.0.23 target, aarch64 under qemu, against test doubles:

- All 14 suites pass, none skipped. `tests/sources` (72) is new; `tests/xml`
  (55) and `tests/qmlruntime` (43) are extended.
- Seen to fail without the code they cover, one change at a time: 25 in the
  requests and reads of an input's settings in `client.cpp`, 25 in the
  pages. Hiding and the Bluetooth mode had such a run before the settings were
  added.
- Without a test: the upper end of the slider while there is no setting. Without
  it Silica logs an invalid range when the setting appears; with it the log has
  none.
- AddressSanitizer and UndefinedBehaviorSanitizer on `sources`, `client`,
  `qmlruntime` and `xml` (i486, leak detection off): one report, in the test
  double and already on main. It used a buffer after freeing it when it was
  deleted with a connection open. Fixed; the reruns have no reports.
- Both packages (aarch64, armv7hl) build; the Harbour validator passes on both.
- `tests/qmlruntime` loads the pages themselves, without a window.

## Emulator, 2026-12-31

SailfishOS 5.2.0.23, i486 package in its sandbox, against a test double that
serves the pages and icons measured. The refusal, the slow answer, the ignored
change and the failed read are invented.

- The switches match the hidden inputs; one switched on is sent as `OFF` and
  stays on. An input that does not change: notice, and the switch as it was.
- The mode after a pick, after a refused pick, and while a slow answer is
  awaited: the controls are disabled, then the player's mode. The page left and
  opened again while the answer was awaited: the mode picked.
- An input's page: name, icon, A/V mode and lip-sync delay changed, each sent as
  measured and then shown. Without A/V mode the delay is gone and MQA
  pass-through can be set; an input without MQA does not show it. The new name
  and icon are in the list and the name on Home.
- There: refused and ignored changes, a slow answer, a failed first read and a
  failed read after a good one.
- Player gone: "Player not reachable" on an input's page not read before, the
  last values on the list; back: read again.
- A player without inputs and modes shows its text.
- Dutch, German and English, the player's texts in the language of the system; a
  light and two dark ambiences; the list and an input's page in landscape, set
  in the file for this check.
- Found and fixed: the mode was missing when the page was opened a second time.
- On a light ambience the white icons on Home are hard to see. That is on main
  too and is not changed here.

2027-01-01, the settings page as an overview and the library's page, against a
test double of the library (spec 011): a share added, one refused and the dialog
filled in again, one removed with the remorse, reindexing, no shares; opened
while the player was away, and back. The last build again: the headers with a
share, without shares, while indexing and while the player is away; an input's
A/V mode off and on and its delay changed, each sent as measured. Not looked at:
a first read of the shares that fails, the headers in landscape.

## Device, 2027-01-01

Test build on a phone with SailfishOS, against the NAD C 379 (BluOS 4.18.26), by
the maintainer, who reported that all of this list worked, without values:

- an input hidden and shown again, on Home and in the official app;
- the Bluetooth mode set to Manual and back;
- a hidden input renamed, looked at again after some seconds, and renamed back;
- its icon, A/V mode, lip-sync delay and compressed grouped audio changed and
  set back.

Whether a change interrupts the sound of the input that plays was on the list
and not reported. MQA pass-through, Guest and Disabled were not on it.

The overview and the library's page were seen on the phone in a later build:
approved, with the request to set the shares apart from the actions. The headers
for that came after it. In the build with those, the last one, A/V mode and the
lip-sync delay were changed again, as their code had changed: both worked.

## Reviews

- 2026-12-31, scope and design, a separate agent, reading only: request
  changes. Applied: busy until the read after a change has ended; a `ComboBox`
  that follows the player; one state for the reading; no `setLanguage`, as Qt
  sends the language; an input change checked by the read after it; no `busy`
  per switch; hidden for a secondary; missing evidence added. The changed text
  was not reviewed again.
- 2026-12-31, the result and the documents, a separate agent, reading only:
  request changes. Applied: the mode shown when the page is opened again and
  after a player switch; the inputs read after a Bluetooth change; "Player not
  reachable" while offline; a failed read by Home no longer counts for the
  page; a hide no longer ends a read of the settings; a change started from a
  signal; tests for these, for offline and for failed Bluetooth changes;
  wording of the spec. The icons of the inputs are not passed to QML, as
  nothing shows them. The changes were reviewed again, reading only: approved.
- 2026-12-31, the design of renaming, a separate agent, reading only: approve
  with changes. Applied: only the settings page is read after a rename; what
  ends a change is tied to its kind; what the check after a rename proves; the
  exception to #40; the refused characters with their basis; a dialog open
  while the player is switched; the tests; the open points. The text for a
  refused name says what can be used instead of listing the characters found.
  The changed text was not reviewed again.
- 2026-12-31, the result of renaming, a separate agent, reading only: approve
  with changes, all applied: among them the inputs read again after a rename,
  the text for a refused name and invented behaviour of the double marked. The
  changed code was not reviewed again.
- 2026-12-31, where the explanation of the Bluetooth modes goes, a separate
  agent, reading only: not in an `ExpandingSection`, but below the inputs with
  Bluetooth. Tried in the emulator: the inputs fill the first screen, the menu
  opens near the end of the page, and half-way down the page kept its position
  after the rename dialog. The end of the page and landscape were not tried.
- 2026-12-31, the design of all settings of an input, a separate agent, reading
  only: approve with changes. Applied: the switch stays on the list, as in
  Jolla's WLAN settings; fixed places for the known settings; fixed rows for
  name and icon; the slider and the switches follow the player; the player or
  the input gone while the page is open; the shared read limit; icons on a
  light ambience; end states, criteria and tests. The changed text was not
  reviewed again.
- 2026-12-31, the result and the code of the whole change, a separate agent,
  reading only: approve with changes, all applied: a read asked for when a
  Bluetooth change ends waits, as it could bring back the old mode; an input
  that is gone is a failed read instead of a busy indicator without end; the
  inputs read before a setting changed do not count; the names of choices are
  kept; the range of the slider; tests for the slider, the icons, the switches
  and the read after a change. The corrections were reviewed again, reading
  only: approved. Three small points applied after it, not reviewed again: a
  read started when a setting's change ends is not repeated, a test on two
  inputs, the line numbers in the translations.
- 2027-01-01, the way to the inputs on the settings page, a separate agent,
  reading only: approve with changes, applied: the section and the button shown
  and hidden together, the button enabled while offline, and centered as "Start
  update" is.
- 2027-01-01, a row with an icon instead of that button, a separate agent,
  reading only, with a picture of both: the row.
- 2027-01-01, the rows with icons, for the Music library too, design and result,
  a separate agent, reading only: approve with small changes, applied.
- 2027-01-01, the settings page as an overview and the library on a page of its
  own, design, a separate agent, reading only: build it; applied: the page
  closes for a secondary, "Player not reachable", no header "Player".
- 2027-01-01, its result, the same way: approve with changes, applied: the page
  also closes when Swell knows the primary, which the spec of the library now
  says; tests for a group, for a page behind a dialog and for a player not
  reached yet.
- 2027-01-01, the headers on the library's page, a separate agent, reading only:
  both, the one above the shares only once they were read; applied.
- 2027-01-01, the whole change against the project's rules, a separate agent new
  to it, reading only: approve with changes. Applied: the pages for the inputs
  close for a secondary too; the list of names read before a setting changed
  does not count; the hint and the name on an input's page while offline; tests
  for these and for the rows of the settings page; one function to end a read;
  the move of the library among the decisions; what was done on the device.
  Not applied: another name for `RenamePresetDialog`.
- 2027-01-01, those corrections and `ON` and `OFF` moved from the page to
  `QmlPlayer`, the same agent, reading only: approve; applied after it: a
  range's value as a number, no reads for a secondary, a stricter test.
