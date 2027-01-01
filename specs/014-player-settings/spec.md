# Feature specification — 014 settings of the player itself

Status: 2027-01-01. Built, reviewed and checked on the device (evidence.md).

## Owner and linked issue

- Accountable owner: the primary assistant.
- Decision owner: the maintainer.
- Issue: misja/swell#120.
- Review: a separate agent reviews scope and design before implementation,
  and the result before the PR.

## Problem

Changing a player's name, its indicator brightness and the unit of the volume on
its display needs the official app.

## Facts

- The published API (v1.7) does not describe these settings.
- **Read from the player** (NAD C 379, BluOS 4.18.26, 2027-01-01):
  `/Settings?id=player` holds one `menuGroup` with, in this order:

  | Name | Class | Values | Path |
  | --- | --- | --- | --- |
  | `wifi` | none, a web page on port 80 | | |
  | `nodename` | text, `pattern` `.{1,255}`, `patternError` | | `/Name` |
  | `capture` | a group without content | | |
  | `ledbrightness` | list | default, dim, off | `/setting` |
  | `lcd-volumedisplay` | boolean, with an explanation | ON, OFF | `/setting` |

- **Measured** (evidence.md): each change is one urlencoded `POST` to port 11000,
  and the page has it at the first read.
  - A name is kept as sent, other than that of an input (spec 012). The player
    takes spaces off its ends. It refuses more than 255 bytes with an `<error>`,
    while its pattern and its text speak of characters.
  - A `/Status` request held open returns within 0.06 s of a rename, with another
    `syncStat`. Swell then reads `/SyncStatus`, which has the name.
  - The volume on the display changes to percent and back. The name is not on the
    display. Of the indicator brightness nothing was seen.
- Which settings there are differs per player: Bluesound's support pages name
  models without one of the choices of the indicator. Azzurro (6ef9ada,
  2026-12-26) shows what the player lists, without a table of models.

## Scope

### Library (`bluos/`)

- `refreshPlayerSettings()`, `playerSettings`, `playerState`, `playerPending`,
  `playerBusy` and `setPlayerSetting(key, value)` do for `/Settings?id=player`
  what those of spec 013 do for the sound, with the same code. The two pages have
  their own state and changes, and share the limit of one request a second.
- A setting passes on `pattern` and `patternError`. The library does not apply
  them.

### App (`src/`, `qml/`)

- A row "Name and display", the first of the section "Settings", opens
  `PlayerPage`: a page of its own, as `PlayerSettingsPage` also serves a
  secondary and the firmware and is shown without reading settings.
- It has the player's name as its title, and with the player's labels, each only
  when the player lists it:
  - the name: a row that opens the dialog that renames presets and inputs. It
    takes spaces off the ends, does not accept an empty or unchanged name, and
    refuses what the player's pattern does not allow with the player's text;
  - the indicator brightness: a `ComboBox`;
  - the volume on the display in percent: a `TextSwitch` with the player's
    explanation.
- A choice shows at once and the controls stay usable, as in spec 013. The new
  name shows in the title and elsewhere once the player has it.
- No exception for a model where a setting shows no effect.

## End states

| Situation | Sent | Shown |
| --- | --- | --- |
| Page opened, or back online | the settings page | busy indicator, then the settings |
| Not read yet, offline | nothing | "Player not reachable" |
| Never read, the read fails | the same | "The player could not load this" |
| None of the three listed | the same | "No player settings" |
| A setting changed | one post, then the settings page | the new value at once, then the player's |
| Name accepted | one post, then the settings page | the new name in the row at once, elsewhere when the player has it |
| Name empty, unchanged or not within the pattern | nothing | cannot be accepted; for the pattern the player's text |
| Name within the pattern, more than 255 bytes | one post, then the settings page | failure notice; the old name |
| Refused, no answer, or not changed | as spec 013 | as spec 013 |
| Offline | nothing | the controls are disabled |
| Name accepted while offline | nothing | failure notice |
| Name accepted after the player was switched or became a secondary | nothing | "Nothing was renamed." |
| Player switched, or a secondary | nothing | the page closes |
| Changed in another app while the page is open | nothing | the title follows; the rest when the page is opened again |

## Open

- Not measured: a grouped player; a player with a light that can be seen to
  change; other models and firmware.

## Out of scope

- WiFi: a web page of the player, and a mistake there takes it off the network.
- The settings of a secondary.

## Acceptance criteria

- The three can be changed on the player, and Swell shows what the player has
  afterwards.
- A new name shows in the title of the page, Home and Players without a restart.
- A setting the player does not list is not shown.
- A change on this page does not disturb the audio settings, nor the other way
  round.
