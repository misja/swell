# Evidence — 011 music library

## 2026-12-29, shares and reindexing (NAD C 379, BluOS 4.18.26)

12:38–13:00 (UTC+1), with curl, with the maintainer's approval. A library of
1224 albums and 15670 songs on one existing share; a throwaway share with 3
songs in 1 album, open to guests, added and removed again. `/Status` was read
every 2 s with a long poll beside it. All requests on the API port (11000);
the posts urlencoded.

| Request | Reply (HTTP 200 each) | Time |
| --- | --- | --- |
| `/cp/AddShare`, `sharename` only | `<addshare><message>Share added</message></addshare>` | 0.2 s |
| the same with empty `username` and `password` | the same | 0.2 s |
| the same with an invented user and a password holding `&`, `+`, `%` | the same; the list shows the user name | 0.3 s |
| the same with an existing user and the right password | the same | 1.2 s |
| the same with an existing user and a wrong password | `<error><message>Addshare failed</message></error>` | 1.3 s |
| `/cp/AddShare`, unknown folder | `<error><message>Addshare failed</message></error>` | 1.5 s |
| `/cp/AddShare`, unknown computer | the same | 1.1 s |
| `/cp/AddShare`, `computer/share` | `<error><message>Share URL must be in the form \\computer\share</message></error>` | <0.1 s |
| `/cp/AddShare`, a share already in the list, also with another user or password | `<error><message>Share already mounted</message></error>` | <0.1 s |
| `/cp/RemoveShare`, `sharename` | `<removeshare><message>Share removed</message></removeshare>` | <0.1 s |
| `/cp/RemoveShare`, a share not in the list | `<error><message>Share not found</message></error>` | <0.1 s |
| `/Reindex` | `<indexing>1</indexing>` (root element) | <0.1 s |

- After a failed add the share is not in the list. No reply repeats what was
  sent.
- **An add and a remove start indexing by themselves**, of the whole library:
  about 80 to 90 s here. After the add there were 1 album and 3 songs more,
  after the remove the counts were as before. The library could be read
  meanwhile.
- **`indexing`** counts the songs so far, in steps of up to 500, and is 0 when
  idle. Every change came with a new etag and ended the long poll. After
  `/Reindex` it was 1 within 2.5 s, 0 for about a second, then 100 and up.
- **A request while indexing** (`/Reindex`, add, remove) is accepted: `indexing`
  shows 1 for a moment, the running round goes on, and a full round follows
  for each request. Between two rounds `indexing` can be 0 for a moment. The
  list shows an added or removed share at once.

- The server let guests in throughout: the add without an account and the one
  with the invented user came in that way. An existing user with a wrong
  password was refused.

Not measured: a share that refuses guests, added without an account; a
computer that is known but switched off, a redirect, a secondary player, other
models or firmware. `&`, `+` and `%` in a password: see Device.

## Tests, 2026-12-29

SailfishOS-5.2.0.23 target, aarch64 under qemu, against test doubles:

- All 13 suites pass, none skipped. `tests/shares` (27) is new; `tests/xml` and
  `tests/qmlruntime` are extended.
- Seen to fail without the code they cover, on the final code: a list read
  from before a change, a read replaced by a newer one, a read ended by a stop, a stopped client, the HTTP
  status of an add, "already in the list", the player's text kept out of a
  failed add, and its text for a failed reindex.
- `aStopEndsAReadThatWaits` was not seen to fail: the check for a stopped
  client in `refreshShares` covers it too.
- `theFormIsNotSentOnAfterARedirect` shows that a redirect is a failure and
  that nothing reaches the other address. It also passes with redirect
  following switched on, so it does not guard that setting.
- UndefinedBehaviorSanitizer on `shares`, `xml`, `client` and `qmlruntime`: no
  reports. AddressSanitizer was not run.
- Both packages (aarch64, armv7hl) build; the Harbour validator passes on both.
- The settings section and the dialog have no automated test beyond compiling;
  they were checked by hand in the emulator, below.

## Emulator, 2026-12-29

SailfishOS 5.2.0.23, i486 package in its sandbox, against a test double that
follows the measurements (an indexing round of 20 s is invented):

- Add with a wrong password, an unknown computer and a share already there:
  notice, and the dialog opens again filled in without the password. Add with
  `&`, `+` and `%` in the password: sent percent-encoded, "Share added", the
  row and "Indexing" appear, "Indexing" goes when the round ends, and the next
  dialog is empty.
- A slash in Computer disables Add.
- Reindex: "Indexing" replaces the button.
- Remove: undone by a tap, nothing sent; carried out when the page is left or
  the app is minimized during the remorse. Without shares: "No network shares".
- Player switched by a group change with the dialog open, and during the
  remorse: nothing sent, "Nothing was added." and "Nothing was removed.".
- Player gone: the buttons are disabled; back: the list is read again.
- The app's log held no password.
- A refused add, a share already there and a player that is gone each show their
  own notice; a Silica notice holds one line, so the texts are short.
- Found and fixed: a binding loop on `canAccept` in the refilled dialog, and a
  missing import that kept the notices of a failed add from showing.
- Neither fix has an automated test.
- The checks above ran on builds of the same day. After the switch to
  `acceptableInput`: a refused add, the refilled dialog without a binding loop,
  and an empty Computer or one with a slash, which marks the field and disables
  Add.
- On the final build, in Dutch: a remove cancelled by a tap sends nothing and
  keeps the share; Reindex sends one `/Reindex`, "Indexing" takes the button's
  place and goes when the round ends.
- Dialog and notices also seen in German.
- Not checked: landscape, a secondary's page.

## Device, 2026-12-29

Xperia 10 II, SailfishOS 5.2.0.23, against the NAD, by the maintainer: a wrong
password is refused with a notice; a share is added with a password that holds
`&`, `+` and `%`; it is removed again. Not reported on the device: reindex, a
cancelled remorse. The notices of a failed add were refined after this round
and checked in the emulator only.

## Reviews, 2026-12-29

By a separate assistant, not a human review.

- Scope and design: request changes; applied, the revised text was not
  reviewed again.
- Result and code quality: approve with changes; applied.
- Second result review, of the notices of a failed add and the whole diff:
  approve with changes; applied.
- Third result review, of the whole diff against the code rules, after the
  counter and the input check were replaced: request changes; applied. Reviewed
  again: approve with changes (a test, texts); applied.
