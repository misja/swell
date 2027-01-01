# Evidence — 014 settings of the player itself

All on a NAD C 379 with BluOS 4.18.26, with the maintainer's approval.

## 2027-01-01, one change at a time

21:48–21:53 (UTC+1), two runs with the maintainer at the player, which was paused
at the start of the first and played a stream from some point in it on. Each
setting was put back, and the settings pages were then as before. `/SyncStatus`
differed in the volume, which the maintainer had turned, and no longer had
`channelMode="mono"`. The settings page had stereo before and after: probably a
value left from earlier that day, which the player renewed with the name.

| Path | Sent | Reply | New value |
| --- | --- | --- | --- |
| `/setting` | `ledbrightness=dim`, `off`, `default` | 200, empty, 5 to 7 ms | in the first read |
| `/setting` | `lcd-volumedisplay=ON`, `OFF` | the same | the same |
| `/Name` | `nodename=<other name>` | 200, `<name>…</name>`, 0.13 to 0.18 s | the same, also in `/SyncStatus` |
| `/Name` | `nodename=<the same name>` | the same after 4 ms | |

- A new name raised `syncStat` by 1; the same name did not.
- Seen by the maintainer: the volume on the display in percent instead of dB, and
  back. Nothing of the indicator, in either run; which light it is for on this
  model is not known. The manual of the C 379 names one light on the front, the
  power indicator, and nothing of BluOS setting it. The display did not dim. The
  name is not on the display.
- Heard by the maintainer: no drop in the sound.

## 2027-01-01, names

From 22:03, paused, the name put back.

- At once and after 3 s the settings page and `/SyncStatus` had the name as sent:
  `Café`, `A & B`, `A + B`, `50% = half; x`, one with quotes, `<` and `>`, one with
  an emoji, and 255 times `x`.
- A name with two spaces at each end was answered with 205 and an empty body; the
  player had it without them.
- 256 times `y`: 200 with `<error>Your player name may not exceed 255 characters in
  length.</error>`; the name stayed.
- 127 times `é` (254 bytes) was kept; 128 and 255 times `é` were refused with the
  same text. So the limit is in bytes.
- A request to `/Status` with `timeout` and `etag`, open during a rename, returned
  0.060 and 0.059 s after the rename was sent, with `syncStat` one higher.

## 2027-01-01, checks of the build

- SDK, SailfishOS 5.2.0.23 aarch64: all 15 suites pass, 0 failed, 0 skipped.
  Address and undefined-behaviour sanitizers (i486) on the suites audio, client,
  model, qmlruntime, sources and xml: no reports.
- `tests/group` `aStaleGroupLoopDoesNotRecurse` takes about as long as its limit of
  5 s and failed in some runs on i486, also on main without this change.
- Emulator, against a double: the page in English, Dutch and German, a rename, a
  refused change, and the volume limits of the audio page.
- Device, test build 0.12.0-5 with the C 379: the maintainer went through the page,
  and the pages of the sound and the inputs: all work.

## Reviews

- 2027-01-01, scope and design, a separate agent, reading only: approve with
  changes. Applied: how a new name reaches the title, measured; the player's own
  pattern and text for a name; a struct for the state of a page instead of a
  class; tests that the two pages do not mix; a name accepted while offline; the
  reasons for a page of its own.
- 2027-01-01, result and code, the same agent, reading only: approve with small
  corrections. Applied: two statements in this file; the spaces around a name in
  the comment of the library; a pattern that cannot be used counts as none; tests
  for the title after a rename, a refused name and a stop.
