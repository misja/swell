# Feature specification — 011 music library: network shares and reindexing

Status: 2026-12-29, scope agreed; built. The scope and result
reviews by a separate agent applied (evidence.md, Reviews). Checked on the
device and in the emulator (AC 7).

## Owner and linked issue

- Accountable owner: the primary assistant.
- Decision owner: the maintainer.
- Issue: misja/swell#108.
- Review: a separate agent reviews scope and design before implementation,
  and the result before the PR.

## Problem

A player builds its Library from network shares. Adding a share, removing
one and reindexing after files changed need the official app.

## Facts

- **The published API** (v1.7) has no request for shares or reindexing. Its
  `/Status` example holds `<indexing>0</indexing>` without an explanation.
- **Read from the player** (NAD C 379, BluOS 4.18.26, 2026-12-27 and
  2026-12-29, GET only, one share configured without a user name):
  - `:11001/Settings?id=library` lists "Network shares", "Reindex music
    collection" (`url="/Reindex" class="button"`), "Optimize Artwork" and
    "Enable Server Mode".
  - `:11001/Settings?id=addShare` describes the form: `url="/cp/AddShare"`,
    `class="form"`, `notification="Share added"`, and the fields
    - `sharename`, required, pattern `^\\\\(.*?)\\(.*)$`, "Enter share name
      (as \\ComputerName\share)";
    - `username`, "User name (if required)";
    - `password`, "Password (if required)", `style="password"`.
  - `:11000/cp/Shares` and `:80/Shares` give the same list:

        <shares count="1">
        <share>
        <sharename>\\computer\share</sharename>
        <username></username>
        </share>
        </shares>

    No password element. `:11000/Shares` is a 404.
  - `:11000/Settings?…` redirects (301) to port 11001.
  - The share list in `:11001/Settings?id=networkShares` is an HTML form that
    posts to `:80/findremoveshares`; the settings tree describes no other way
    to remove a share.
  - `/Status` holds `<indexing>0</indexing>` while nothing is indexed.
- **Measured** (2026-12-29, evidence.md), all on the API port:
  - `POST /cp/AddShare` and `/cp/RemoveShare` answer `<addshare>` and
    `<removeshare>`, or `<error><message>…`; `GET /Reindex` answers
    `<indexing>1</indexing>`.
  - An add and a remove index the whole library again by themselves.
  - `indexing` is the number of songs so far, 0 when idle; each change ends
    the long poll. After `/Reindex` it shows within about 3 s.
  - A request while indexing is accepted; a full round follows for each.
- **The player's web app** (its bundle, 2026-12-27) sends such a form as a
  `POST` with an `application/x-www-form-urlencoded` body. A reply with an
  `<error>` (text, or `<message>` and `<detail>`) is a failure; any other
  success reply shows the form's `notification`.
- **The player's own page cannot be used:** `/sharecfg` redirects to that web
  app, which does not start on Gecko 115 (#40).
- **Other clients** (supporting only): azzurro 6ef9ada posts `sharename`,
  `username` and `password` to `:80/AddShare`, `sharename` to
  `:80/RemoveShare`, and gets `/Reindex`. coral/bluos-api-rs has the same
  requests and marks both posts as tested against a mock only. azzurro reads
  `indexing` as the number of songs indexed so far, 0 when idle, without a
  total.
- **BluOS support** (read 2026-12-27): accented and special characters in
  folder names and passwords do not work
  ([article](https://support.bluos.net/hc/en-us/articles/360000464227)); the
  library is reindexed by hand after files change
  ([article](https://support.bluos.net/hc/en-us/articles/360000481727)).
- **Swell before this change:**
  - `Client::request` sends a `GET` or a JSON `POST`, always to the API port,
    and follows redirects. `Status` has no `indexing`.
  - Without following, Qt reports a redirect as a finished reply without an
    error; only the HTTP status tells it apart.
  - Qt 5.6 may send a request again by itself when the connection drops
    before a status line (spec 006).
  - `commandFailed` shows a fixed notice, "The player did not accept that.",
    and logs the error text. `parseError` reads only `<message>`.
  - `statusChanged` follows the etag of `/Status`.
  - Only the current player is polled; a stopped client sends nothing.

## Decisions (the maintainer)

1. (2026-12-27) An exception to #40, which rules out own forms on the
   undocumented settings tree: only for shares and reindexing.
2. (2026-12-27) In scope: list, add and remove shares, reindex, and show that
   the player is indexing.
3. (2026-12-29) After a failed add the dialog opens filled in with the last
   computer, folder and user name, not the password: the player says only
   "Addshare failed", whatever was wrong.

## Scope

### Library (`bluos/`)

- `Client::refreshShares()` reads `/cp/Shares` into `shares` (name and user
  name of each). `sharesRead` tells an empty list from one that was never
  read; a failed read keeps the last list.
- `Client::addShare(name, userName, password)` posts to `/cp/AddShare`, the
  address the player's form gives, urlencoded with every reserved character
  percent-encoded; empty user name and password are sent empty. Success is an
  `<addshare>` reply, `shareAdded(name)`.
- `Client::removeShare(name)` posts `sharename` as `/cp/Shares` gave it to
  `/cp/RemoveShare`; an empty name is refused. Success is a `<removeshare>`
  reply, `shareRemoved(name)`.
- `Client::reindex()` gets `/Reindex`. Success is an `<indexing>` reply.
- These three run only while online and one at a time: `sharesBusy` is true
  meanwhile, and another one is then refused (`commandFailed`, nothing sent).
- For an add, an `<error>` or no answer is `shareAddFailed`: refused,
  already in the list (the player's `Share already mounted`), or no answer,
  also when offline and nothing is sent. A redirect, an HTTP error or another
  reply is `commandFailed`.
- For the others, anything but HTTP 200 with the reply named above is
  `commandFailed`; for a remove that includes a redirect.
- Swell does not retry; Qt may resend when the connection drops. After each of
  the three, also a failed one, the list is read again and shows the result. A
  `refreshShares()` meanwhile sends nothing, as that read follows.
  Otherwise a newer read replaces one in flight.
- `Status` and `Client` get `indexing` as the player sends it: the number of
  songs so far, 0 when idle, whoever started it. The app shows "Indexing" when
  it is above 0, without the number.
- **The password** is in the dialog's field until the dialog is destroyed and
  in the request until it ends. No property of `Client` holds it, and it is
  not stored or logged. A failed add never passes on the player's own text,
  which might repeat what was sent. The two posts do not follow redirects, so a
  form goes to this player only. It travels unencrypted, as from the player's
  own web app.

### App (`src/`, `qml/`)

- `QmlPlayer` gives the shares to QML as a list of maps, as it does the
  presets.
- `LibraryPage`, opened from `PlayerSettingsPage` (spec 012; until then a
  section of that page):
  - under "Network shares", once the list was read, one row per share, showing
    its name; tap or long press → "Remove"; without shares "No network shares";
  - under "Actions" (Jolla's word, from its ambience settings) "Add network
    share", opening the dialog, and
  - "Reindex"; while the player indexes, "Indexing" instead, so a second one
    cannot be started from here. This also holds when the indexing already
    ran before Swell opened, or was started by another app.
- Removing runs one remorse of the page's own (`RemorsePopup`), as on
  `PresetsPage`: a list that is read again recreates the rows. Add, Remove and
  Reindex are disabled while it runs, while `sharesBusy` and while offline.
- The list is read when the page becomes active, when the current player
  changes and when it comes online.
- Add and Remove stay available while the player indexes, as it accepts them.
  Swell sends no `/Reindex` after them. "Indexing" can give way to "Reindex"
  for a moment at the start of a round and between two; no timer hides that.
- `AddShareDialog.qml`, a Silica `Dialog` with a flickable as
  `SavePlaylistDialog`, has four fields: Computer, Shared folder, User name,
  and Silica's `PasswordField`. It accepts when the first two are filled in
  and Computer holds no slash or backslash. The name sent is
  `\\<computer>\<folder>`. All but the password are trimmed.
- The dialog and the remorse keep the player they were opened for. If it is no
  longer the current one, nothing is sent and a notice says so, as on
  `PresetsPage`.
- The library page keeps the computer, folder and user name last sent, and
  gives them to the dialog when it opens again. They are cleared by
  `shareAdded` and when the current player changes, and go with the page.
- `shareAdded` → notice "Share added", on the library page. A failed add
  says that the share is already in the list, that the player did not answer,
  or to check the share and password: the player answers a wrong computer,
  folder or password alike. Other failures show the usual fixed notice.
- The way to the page is hidden while the shown player is a secondary: its
  `/Status` is a copy of its primary's. An open page closes; where Swell knows
  the primary, the settings page is then the primary's.
- Own additions, named: two fields instead of the player's one, so nobody
  types backslashes on a phone keyboard; "already in the list" recognised by the
  player's text, as nothing else tells it apart.
- Strings in de, nl and en, with Jolla's terms where they exist.

## End states

| Situation | Sent | Shown |
| --- | --- | --- |
| Page opened, player switched or back online | `/cp/Shares` | the shares, or "No network shares" |
| List cannot be read | `/cp/Shares` | the last list; never read: no list and no "No network shares" |
| Offline, never read | nothing | "Player not reachable" |
| Share added | `/cp/AddShare` | notice; the list read again; "Indexing" |
| Dialog cancelled | nothing | unchanged |
| Add refused by the player | `/cp/AddShare` | notice to check the share and password; the list read again; the dialog opens filled in, without the password |
| Share already in the list | `/cp/AddShare` | notice that it is already there; also possible for a new share when Qt resent the request |
| Wrong password | `/cp/AddShare` | as refused (measured); an unknown user may be let in as a guest by the server (measured) |
| Redirect, HTTP error or another reply to an add or a remove | the request, once | failure notice |
| No answer in time | the request | an add: notice that the player did not answer; otherwise the failure notice; the list read again shows whether it was carried out |
| Offline when the dialog is accepted or the remorse runs out | nothing | an add: notice that the player did not answer; a remove: failure notice |
| Player switched meanwhile | nothing | a notice that nothing was added or removed |
| Player switched, or the page left, after sending | the request | a failure or "Share added" is not shown for a player that is no longer current, nor "Share added" once the page is left; the list is read again on return |
| Remove, remorse runs out | the remove request | the row goes when the list is read again; "Indexing" |
| Remove, remorse cancelled | nothing | unchanged |
| Page left during the remorse | the remove request at once, as on `PresetsPage` | — |
| Remove fails | the remove request | failure notice; the row stays |
| A second action while one runs | nothing | its control is disabled |
| Add or remove while indexing | the request | as otherwise; another round follows |
| Reindex | `/Reindex` | "Indexing" once `/Status` says so |
| Reindex again before `/Status` shows the first | `/Reindex` | "Indexing"; a second round follows |
| Indexing already runs when the page opens | nothing | "Indexing"; no Reindex |
| Reindex fails | `/Reindex` | failure notice |
| Reindex done before a status shows it, or without shares | `/Reindex` | nothing changes |
| Indexing started elsewhere | nothing | "Indexing" once `/Status` says so |
| Player joins a group as secondary | nothing | the page closes, and a running remorse is carried out at once; the settings page is the primary's, or has no way to the library when the primary is unknown |

Library pages that are open are not read again when indexing ends.

## Open

- Not measured: how long an add takes when the computer is switched off (the
  deadline is the usual 10 s; the list is read again after it).
- Players with other firmware or without a library: whether `/cp/Shares`
  exists there. Without an answer the page shows no list.

## Out of scope

- Finding computers and shares on the network.
- Other protocols (NFS, SFTP, DLNA/UPnP, iTunes sharing): the player's form
  takes only `\\computer\share` and offers no choice of protocol. BluOS
  documents Windows (SMB) sharing, and
  [no UPnP or DLNA](https://support.bluos.net/hc/en-us/articles/360000219867-Does-BluOS-support-UPnP).
- Optimize Artwork, Server Mode and USB storage.
- Changing the user name or password of a share: remove it and add it again.
- Drawing other parts of the settings tree (#40).

## Acceptance criteria

1. A share added in Swell is in the player's list, and its music is in the
   Library after indexing.
2. A removed share is gone; cancelling the remorse keeps it.
3. Reindex starts indexing, and the page shows it while it lasts.
4. A failure is shown; nothing is sent while the player is offline or no
   longer the current one.
5. The password is in no stored file, log, signal or `Client` property, and is
   not sent on after a redirect.
6. Tests: the exact requests, with `&`, `+`, `%`, `\` and `é` in the values;
   the list with none, one and two shares; the measured replies on a double,
   anything else marked invented, including an error that repeats the
   password; a redirect is a failure; one request at a time; no retry by
   Swell; the end states; translations de, nl, en.
7. On the device: add, a wrong password, remove. In the emulator: cancel a
   remove, reindex (the maintainer, 2026-12-29).
