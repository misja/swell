# Feature specification — 013 audio settings of the player

Status: 2027-01-01. Draft, design reviewed (evidence.md); agreed by the
maintainer, being built.

## Owner and linked issue

- Accountable owner: the primary assistant.
- Decision owner: the maintainer.
- Issue: misja/swell#116.
- Review: a separate agent reviews scope and design before implementation,
  and the result before the PR.

## Problem

Changing the player's audio settings needs the official app.

## Facts

- The published API (v1.7) does not describe these settings.
- **Read from the player** (NAD C 379, BluOS 4.18.26, 2027-01-01):
  `/Settings?id=audio` holds one `menuGroup` with, in this order:

  | Name | Class | Values | Path |
  | --- | --- | --- | --- |
  | `subwoofer` | list | default, withsub, withsub2 | `/audiomodes` |
  | `eq-crossover` | range | 40 to 200 Hz, step 10 | `/alsa_setting` |
  | `replayGainMode` | list | none, track, album, smart | `/audiomodes` |
  | `channelMode` | list | default, left, right, mono | `/audiomodes` |
  | `volumeLimits` | dual-range | -80 to 12 dB, `minRange` 30 | `/audiomodes` |
  | `balance` | range | -7 to 7, no unit | `/setting` |
  | `eq-switch` | boolean | ON, OFF | `/setting` |
  | `eq-treble`, `eq-bass` | range | -7 to 7 dB | `/setting` |
  | `reset` | button | | `/alsa_setting` |

  - Only the crossover has a `step`.
  - The `url` of a setting is a path, or a full address on port 11000.
  - The crossover depends on `subwoofer` with two accepted values, as `<value>`
    elements with text inside `dependsOn`, and is to be hidden when that is not
    met. Treble and bass depend on `eq-switch`, with the value as an attribute
    as on an input's page, and are not to be hidden.
  - `volumeLimits` has the value `<lower>,<upper>`.
  - The labels follow `Accept-Language`. No setting has an explanation.
- **Measured** (evidence.md), with a radio stream playing: each change is one
  urlencoded `POST` to port 11000, answered with HTTP 200 and an empty body.
  The reset, sent while paused, was answered with 205.
  - The new value is on the page at once, except for `volumeLimits`: the first
    read, about 10 ms later, had the old one in one of two runs; the next, at
    0.27 s, had the new one. The volume number followed by then in both.
  - Bass and treble keep their value while the tone controls are off.
  - With a higher lower limit the player keeps the loudness in dB and gives the
    volume another number (38 became 37). `syncStat` rises. It also
    does after a change of the subwoofers, not after the others.
  - The limits act on the volume at once (paused). With the lower limit above the
    current loudness the player goes up to it, with the upper limit below it down
    to it, and it stays there when the limits are wider again. An upper limit a
    little higher left the loudness and the volume number as they were.
  - The subwoofers and the crossover are accepted in the same way.
- **The player's own web app** (read, not run): takes the group's `url` for a
  setting without one and 1 for a missing `step`, and sends a button as
  `<name>=1`. The page has no default values.
- **Silica** has no slider with two handles.

## Scope

### Library (`bluos/`)

- The parser of an input's page (spec 012) serves this page too. It learns: the
  path of a setting, a range without a `step` (then 1; a `step` that is not a
  whole number above 0 still makes the range unusable), `dependsOn` with several
  values, `description`, and `dual-range` with its minimum distance.
- The path of a setting is that of its `url`, otherwise that of its group. Host
  and port in it are ignored. Without a path the setting cannot be set. The
  settings of an input use this too, instead of a fixed `/setting`.
- `Client::refreshAudio()` reads `/Settings?id=audio`. `audioSettings` holds all
  the page describes, in the player's order and words; `audioState` is unread,
  read or failed. A failed read after a good one keeps the last values.
- `Client::setAudioSetting(key, value)` posts `<key>=<value>` to that path,
  always at the player's own address and API port. Only a setting that is
  available and a value the page offers; a dual range needs two whole numbers
  within the range and at least the minimum distance apart. Otherwise it is
  `commandFailed` and nothing is sent. A button is sent as 1; it has no value to
  check, and the page is read twice after it. The value it already has is not
  sent.
- One change at a time, and only while online. The page is read right after the
  answer: the limit of one request a second is for polling (API v1.7, section 2;
  spec 004, point 10). When the player accepted the change but the page does not
  have it yet, it is read once more, within that limit. When that read fails or
  does not show the value either, that is `commandFailed`. This is one rule for
  all settings; only `volumeLimits` was seen to need it.
- A change made meanwhile waits; of each setting the last value counts. Before it
  is sent it is checked again, and dropped when the setting is no longer available
  or already has the value. After a refusal the others go on; without an answer,
  or when the result cannot be read, they are dropped. `audioPending` has the
  values under way and waiting; `audioBusy` is true as long as there are any.
- No retry by Swell.

### App (`src/`, `qml/`)

- A row "Audio" in the section "Settings", below "Inputs" and "Music library",
  opens `AudioPage`.
- `AudioPage` has the player's name as its title with "Audio" below it, and a
  fixed place for each setting Swell knows, shown when the player lists it, with
  the player's label. Not a page for any setting the player may describe. In
  this order:
  - tone controls: a `TextSwitch`; treble and bass: a `Slider` each, disabled
    and dimmed while the tone controls are off;
  - balance: a `Slider` with the player's number;
  - output mode and replay gain: a `ComboBox` each;
  - volume limits: a row with the two values, that opens a dialog with two
    independent sliders, lowest and highest. While they are closer than the
    player's minimum distance the dialog cannot be accepted and says why.
    Accepting sends both at once. The dialog says that the limits change how
    loud a volume number is;
  - subwoofers: a `ComboBox`; crossover: a `Slider`, last, as it comes and goes.
- Sliders, switches and combo boxes show a choice at once and stay usable while
  it is under way (the maintainer, 2027-01-01). Otherwise they follow the player.
  A slider is sent when it is let go, and only when changed.
- The page closes when another player becomes the current one or the player
  becomes a secondary; the section is already hidden for a secondary.
- "Reset All" is in the pull-down menu with the player's label, and is sent after
  a remorse time (the maintainer, 2027-01-01; the issue left it out). Swell has no
  defaults of its own: the player does not tell them.
- The slider of the lip-sync delay and the choice of the Bluetooth mode (spec 012)
  use the same parts as this page.

## End states

| Situation | Sent | Shown |
| --- | --- | --- |
| Page opened, or back online | the settings page | the settings |
| Not read yet, online | the same | busy indicator |
| Not read yet, offline | nothing | "Player not reachable" |
| Never read, the read fails | the same | "The player could not load this" |
| Read before, the read fails | the same | the last values |
| A setting this player does not list | nothing | not shown |
| The page has none of the settings Swell knows | the same | "No audio settings" |
| A setting changed | one post, then the settings page | the new value at once, then the player's state |
| The value it already has | nothing | unchanged |
| Tone controls off | one post, then the settings page | off at once; treble and bass disabled when the player has it, with their values |
| Volume limits accepted | one post, then the settings page | the new limits; the volume number can change |
| Volume limits dialog cancelled, or the player switched meanwhile | nothing | unchanged |
| Limits changed elsewhere while the dialog is open, or just before the page read them | the values of the dialog | the new limits |
| "Reset All" chosen | after the remorse time, or at once when the page is left, one post, then the settings page twice | the controls are disabled, then the player's state |
| During that time | nothing | the controls are disabled |
| Its remorse cancelled, or the player switched during it | nothing | unchanged |
| Refused, HTTP error, redirect or not changed | the request, once; then those that wait | failure notice; that setting as read again |
| No answer, or the result cannot be read | the request, once; those that wait are dropped | one failure notice; the state as read again |
| Another change while one runs | after it, the last value of each setting | the new values at once |
| A waiting change that is no longer possible | nothing | the player's value, without a notice |
| Offline | nothing | the controls are disabled |
| Dialog accepted while offline, or the remorse of "Reset All" over while offline | nothing | failure notice |
| Limits that cannot be read, or the wrong way round | nothing | not shown |
| Page opened again while a change runs | the settings page, after the change | the new value, then the player's state |
| Player switched, or a secondary, during a change | the request | carried out; the page closes; no notice for a player that is no longer current |
| Player let go by Swell during a change | nothing more, also not what waits | carried out or not; no notice |
| Page left after sending | the request | carried out |
| Changed in another app while the page is open | nothing | the old state, until the page is opened again |

## Open

- Which changes interrupt the sound. In a run with all of them the maintainer
  heard it drop out for a moment two or three times; the playing time ran on.
- Whether "Reset All" sets the tone controls, subwoofers and crossover. It sets
  treble, bass and balance to 0, the limits to -80 to 0 and replay gain to off;
  it leaves the output mode.
- Not measured: refused values; the player while muted or with a
  fixed volume; other models and firmware.

## Out of scope

- The settings of a secondary.

## Acceptance criteria

1. The page shows the settings the player has, and no others, with the values
   the official app shows.
2. Each setting changed in Swell shows the same in the official app.
3. Volume limits are sent only after accepting, never closer than the player's
   minimum distance. Moving one never moves the other.
4. A failure is shown, and the page then has the player's state.
5. Tests: the parser on the page measured and on an input's page as before; the
   exact request and path for each class; refused values are not sent; the late
   value; a path, a full address, another host and no address; an input's page opened
   while a result is due; a refusal, a redirect, no answer, a failed read, a value that did not
   change; one change at a time; the page and the dialog; the end states. The
   double follows evidence.md, anything else is marked invented. Translations
   de, nl, en.
6. On the device: tone controls, treble, bass, balance, output mode, replay gain
   and the lower volume limit changed and set back.
