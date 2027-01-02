# Evidence — 015 settings of the music library, and a restart

## 2027-01-01, measured on the player

NAD C 379 with BluOS 4.18.26, playing a radio station, no USB drive, with the
maintainer's approval and presence. 23:29–23:33 (UTC+1).

| Path | Sent | Reply | New value |
| --- | --- | --- | --- |
| `/setting` | `resizeall=OFF`, `ON` | 200, empty | in the first read |
| `/setting` | `server=ON`, `OFF` | the same | the same |

- The sound went on and `indexing` stayed 0. The settings were as before afterwards.
- `server=OFF` added `notifyurl` to `/Status`; its document has a message, a path to
  clear it and the action `dialog`. `server=ON` did not.
- `POST /reboot` on port 80 with `yes=1`: 200 at once. The API answered at 0.02 s,
  refused the connection at 2.0 s, did not answer at 8 s, and answered at 20.3 s with a
  `/Status` without a state, 1 s later with `stop`. The sound stopped and did not come
  back. `prid` went from 79 to 0; settings and presets were the same. Once.

## 2027-01-02, checks of the build

- SDK, SailfishOS 5.2.0.23: all 15 suites pass on aarch64 and i486, 0 failed, 0 skipped.
  Afterwards tests were added to firmware and qmlruntime; those two then passed on both.
- Address and undefined-behaviour sanitizers (i486) on the suites audio, client,
  firmware, group, model and qmlruntime: no reports.
- Faults put in on purpose, 38: the tests find all but one, which only sends a request
  too many.
- The packages for aarch64, armv7hl and i486 pass the validator.
- Emulator, against a double with the measured times: the switches on the page, and a
  restart from the menu until the player was back.
- Device, test build 0.12.0-7 with the C 379: the maintainer changed both switches,
  restarted the player and went through the other pages with switches: all work.

## Reviews

- 2027-01-01, scope and design, a separate agent, reading only: approve with changes.
  Applied: the update check first; the restart sent once on a connection of its own; the
  polls that are open are ended; a state of its own, apart from a firmware update.
- 2027-01-02, result and code, the same agent, reading only: approve with small changes.
  Applied: the update check before a restart waits 10 s instead of 60; the restart ends in
  one place, also for a player that is not the current one; no poll before the player can
  be away; the status is used before the connection closes; no restart from a dialog
  when the player has become a secondary; tests for these.
