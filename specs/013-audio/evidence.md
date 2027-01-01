# Evidence — 013 audio settings

## 2027-01-01, one change at a time (NAD C 379, BluOS 4.18.26)

15:46–15:47 (UTC+1), with the maintainer's approval, a radio stream playing at
volume 38. Each setting was put back.

| Path | Sent | New value on the settings page |
| --- | --- | --- |
| `/setting` | `eq-bass=-3`, `eq-treble=-3`, `eq-switch=OFF`, `=ON`, `balance=-3` | in the first read, about 10 ms later |
| `/audiomodes` | `channelMode=mono`, `replayGainMode=none` | the same |
| `/audiomodes` | `volumeLimits=-78,0` | not in the first read, in the next, at 0.27 s |

- Every post: port 11000, HTTP 200, empty body, 2 to 5 ms.
- Treble and bass stayed -3 while the tone controls were off.
- With the limits -78,0 `/Status` had volume 37 and still -49.5 dB; set back, 38.
  `syncStat` rose by 2 each time and by nothing else.
- The `/Status` etag changed once, within 1.6 s after the first change (bass);
  the cause is not known. `/SyncStatus` was not read.
- The playing time in `/Status` ran on during every change. That does not exclude
  a short drop in the sound.
- Afterwards the settings page was byte-identical to the one before.
- Not tried: refused values.

16:32–16:34, the same run again with the maintainer listening, now with -7 for
bass, treble and balance. The same replies, and the settings page again
byte-identical afterwards. Differences:

- `volumeLimits=-78,0` was in the first read this time; the volume in `/Status`
  was still 38 then, and 37 at 0.27 s.
- The `/Status` etag again changed once in the first step, within 3.1 s, some
  9 s after the stream was started.
- Heard by the maintainer: the changes, clearly, and the sound dropping out for a
  moment "two or three times". At which steps was not noted; nor was the side of
  the balance.

16:37–16:38, with approval, the player paused at volume 38 (-49.5 dB), everything
put back and the settings page byte-identical afterwards:

| Sent | Volume and loudness then | With the limits back at -80,0 |
| --- | --- | --- |
| `volumeLimits=-45,0` | 0, -45.1 dB | 44, -45.1 dB |
| `volumeLimits=-80,-55` | 100, -55 dB | 31, -55 dB |
| `volumeLimits=-80,1` | 38, -49.5 dB | the same |

- `/SyncStatus` had the new volume in the first read after the first change of
  each pair, and in the next, 0.27 s later, when the limits went back. `/Status`
  had it in the next read each time.
- `subwoofer=withsub` to `/audiomodes` and then `eq-crossover=90` to
  `/alsa_setting`, and both back: in the first read. The subwoofer change raised
  `syncStat` by 1. What they do to the sound was not heard.

Read only, the same day: the settings page in English and Dutch; the labels
follow `Accept-Language`.

## Reviews

- 2027-01-01, scope and design, a separate agent, reading only: request changes.
  Applied: independent sliders for the limits; the loudness risk and what to
  measure first; a second read only when the value is late; the rule for the
  path; what is shared with the inputs; dimmed sliders; end states and tests; two
  statements that went further than the log. The changed text was not reviewed
  again.
- 2027-01-01, the result and the code of the whole change, a separate agent,
  reading only: approve with changes. Applied: nothing else can be changed while
  a reset can be cancelled; tests for the reset on the page, for the path of an
  input's setting, for a setting without a path and for the page offline; no read
  after a stop from a handler; four corrections in these documents; one property
  instead of three for a choice. Limits that changed just before the page read
  them are an end state now.
- The same agent read the corrections: approve, with a missing end state, added.
  It suspected a wrong choice shown when the player's value is not among new
  choices; a test showed it, depending on the timing, and it is fixed. The check
  for a stop from a handler has no test.

## Emulator, 2027-01-01

SailfishOS 5.2.0.23, i486 package in its sandbox, against a test double that
serves the page measured. The refusal, the slow answer and
what a reset sets are invented.

- Tone controls off: treble and bass disabled and dimmed, with their values.
- An output mode refused: notice, and the mode as it was; then accepted.
- Limits too close: the text, and the dialog cannot be accepted. Far enough:
  sent as measured; the late value shown after the second read.
- "Reset All": the controls disabled while it can be cancelled, then the first
  values.
- One subwoofer with a slow answer: the controls disabled, then the crossover.
- The player gone: the last values, disabled.
- German: Swell's own texts; the double has the player's texts in Dutch and English
  only.
- Not looked at: landscape; the page opened while the player is away.

## Tests, 2027-01-01

- SailfishOS 5.2.0.23 aarch64 target in the SDK: all 15 suites pass, none
  skipped. After the last corrections, which touched QML, a comment and a test,
  `audio`, `qmlruntime`, `xml` and `qml` were run again.
- The code taken out or changed in 19 places, one at a time: a test fails each
  time. Tests were made stricter for that.
- Address and undefined behaviour sanitizers, i486: `audio`, `client`,
  `qmlruntime`, `sources` and `xml` without a report.
- Packages for aarch64 and armv7hl build and pass the validator.
- After that the 205 of the reset was accepted and the choice above corrected.
  Both have a test that fails without it, and the same agent read them: approve.
  All 15 suites, the sanitizers on `audio` and `qmlruntime`, and the packages
  were run again on that code.
- After the device check the sliders were corrected (below). The same agent read
  it: approve, with a missing test, added. All 15 suites, the sanitizers on
  `qmlruntime` and the packages were run again on the final code.

## "Reset All", 2027-01-01

NAD C 379, BluOS 4.18.26, paused, volume 38. These were read and saved
first and compared after it: the settings pages with those of each input,
presets, playlists, queue, shares, alarms, `/Status` and `/SyncStatus`. The
playlists, queue and alarms were empty, so this says nothing about those. Two
reads without a change in between were equal.

- `POST /alsa_setting` with `reset=1` was answered with HTTP 205 without a body,
  unlike the 200 of the other changes.
- The first read after it had the new state; nothing changed in the next 25 s.
- One difference in all that was read: `replayGainMode` from `smart` to `none`.
  Volume and dB were the same, the player stayed reachable.
- The other audio settings already had the values it left: tone controls on,
  treble, bass and balance 0, output mode `default`, limits -80 to 0, no
  subwoofer, crossover 80. So this does not show that it sets them.
- Bluesound writes that it disables the tone controls and sets treble and bass
  to 0 dB, and that it restores the audio settings
  (<https://support1.bluesound.com/hc/en-us/articles/204636618>,
  <https://support1.bluesound.com/hc/en-us/articles/4416756684183>, for its own
  players, read 2027-01-01). Here the tone controls stayed on.
- Replay gain was put back; all that was read was then as before.
- Sent once more on a connection kept open, to see the answer itself: 205 after
  0.22 s with `Content-Length: 0`, as for a value, and nothing more in 6 s.

## Device, 2027-01-01

Test build 0.12.0-2, aarch64, SailfishOS 5.2.0.23, with the player measured and
music playing; done and heard by the maintainer.

- Treble, bass, balance, output mode and replay gain work. No interruption of the
  sound was noticed, unlike in the measurement of the same day.
- The balance slider to the left: the sound comes from the left.
- "Reset All" from the page, paused, after treble and bass 2, balance -2, output
  mode `mono`, limits -80 to -5 and replay gain `smart` were set: treble, bass
  and balance went to 0, the limits to -80 to 0, replay gain to `none`. The output
  mode stayed `mono`. The level stayed -49.5 dB; the volume number, 38 before the
  limits were changed and 41 with them, was 38 again.
- After it the controls came back without a failure notice, and the page showed the
  new state.
- Output mode put back to `default`: the settings page had it, `/SyncStatus` kept
  `channelMode="mono"`. Swell does not use that field.
- The maintainer saw that the page did not show all of it at once. In a test the
  choices and limits followed the first read, the sliders only the second, a
  second later. Corrected, with a test that fails without it. With build
  0.12.0-3 the maintainer saw it right on the phone.
- The maintainer finds the wait with disabled controls a bit long. The player is
  not what takes the time: it answers a change in 2 to 5 ms and a read in 5 to 9
  ms. Swell reads the page at most once a second, so a change soon after another
  waits up to a second, and a reset, read twice, at least one. That is Swell's own
  choice: API v1.7 section 2 sets the limit for polling the status.
- Not tried with the reset: tone controls off, and subwoofers with a crossover.
- What was changed was put back; the audio page was then as before.

## Settings without waiting, 2027-01-01

Asked for by the maintainer after the device check; build 0.12.0-3 does not have
it.

- The design had an assistant review: request changes. Its first form had a limit
  on posts and one read for a batch, from a wrong reading of API v1.7 section 2.
- The result had an assistant review: approve, small corrections made.
- Against the double: changes wait for each other, the last value of a setting
  counts, back to the value under way sends nothing more, the others go on after a
  refusal and are dropped without an answer, and the page shows a choice at once.
  Each part taken out makes a test fail (12 places).
- The address sanitizer found a use after free: a player let go during a change
  called a slot in a half-destroyed `QmlPlayer`. The destructor no longer calls
  `stop()`; a test shows the fault under the sanitizer without that. No reports
  after that.
- Device, build 0.12.0-4, which still silenced the signals in the destructor
  instead: checked by the maintainer with quick changes, a reset and the
  mini-player; all worked, and the player had its earlier settings afterwards.
- Emulator, with the double answering after three seconds: treble, bass and the
  tone controls changed right after each other show at once, and are posted one
  after another.
- Seen there, also without this change: back from the volume limits the page is at
  its top. Silica's `ComboBox` has no height and its `Slider` a smaller one while
  their page is covered, so the content becomes shorter and the position is lost.
  Left as it is.
