# Feature specification — 015 settings of the music library, and a restart

Status: 2027-01-02. Built, reviewed and checked on the device (evidence.md).

## Owner and linked issue

- Accountable owner: the primary assistant.
- Decision owner: the maintainer.
- Issue: misja/swell#123, part of misja/swell#122.
- Review: a separate agent reviews scope and design before implementation,
  and the result before the PR.

## Problem

Setting how the player stores artwork, its server mode, and restarting it need the
official app.

## Facts

- The published API (v1.7) describes the restart: `POST /reboot` with `yes=1`, on
  port 80. It does not describe the two settings.
- **Measured** (NAD C 379, BluOS 4.18.26, evidence.md):
  - `/Settings?id=library` lists `resizeall` and `server`, both boolean with a label
    and an explanation, path `/setting`. A change is in the first read.
  - Server mode off gives a message of the player in `/Status` (`notifyurl`).
  - After a restart was sent the player answers for less than 2 s, then refuses, is
    silent, and is back after about 20 s. Playback does not resume.
- Qt 5.6 sends a request again when the connection closes without an answer
  (spec 006).

## Scope

### Library (`bluos/`)

- `refreshLibrarySettings()`, `librarySettings`, `libraryState`, `libraryPending`,
  `libraryBusy` and `setLibrarySetting(key, value)`: as spec 014, for
  `/Settings?id=library`.
- `restart()` asks the player first whether it updates, and then sends the restart
  once, on a connection of its own. `canRestart` says whether it would.
  `restartRefused` follows when the player updates.
- A new `availability`, `Restarting`: from the player's answer until it answers
  again, at most 2 minutes (invented). The first poll waits 10 s, as the player
  still answers right after a restart was sent.

### App (`src/`, `qml/`)

- The page of the music library has a section "Settings" with a switch for each of
  the two that the player lists, as on the other pages of settings.
- "Restart player" is in the pull-down menu of the player's settings page. A dialog
  asks first.

## End states

| Situation | Sent | Shown |
| --- | --- | --- |
| Neither setting listed, or the page cannot be read | the settings page | no section "Settings" |
| A setting changed, refused or not changed | as spec 013 | as spec 013 |
| Offline | nothing | the switches are disabled, no menu |
| Restart accepted in the dialog | the update check, then one post | the menu goes |
| No answer to the update check within 10 s | the post | the same |
| The player updates | the update check | "The player is updating." |
| Answer 200, or none | | "Restarting" on Home, Players and the settings page |
| Another answer, or no connection | | "The player did not accept that." |
| Back | | as before the restart; nothing plays |
| Accepted, but it never goes away | | as before, after 10 s |
| Away for more than 2 minutes | polls go on | "Not reachable" |
| Restarted elsewhere | | "Not reachable", then as before |
| Swell closed, or the player switched, during the update check | nothing more | no restart |
| The same after the post | nothing more | the restart goes on |
| A secondary | nothing | no menu |

## Open

- Port 80 belongs to the address: of several players on one address all may restart.
- Not measured: a player in a group, one with a USB drive, a refused restart, other
  models.

## Out of scope

- The player's own messages: misja/swell#126. Until then Swell does not show the one
  about the USB drive.

## Acceptance criteria

- Both settings can be changed, and Swell shows what the player has afterwards.
- A restart is sent at most once, and not while the player updates.
- While the player restarts Swell says so, and it is usable again without a restart
  of Swell.
