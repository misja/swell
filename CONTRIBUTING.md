# Contributing to Swell

Contributions are welcome: bug reports, fixes, translations and features.
You may work with an AI assistant; the same rules apply, see below.

## Small changes

For a bug fix, a translation or a small improvement, open a pull request
directly. Say what it changes and how you checked it.

## Features

Features are spec-driven. Each has its own directory under `specs/`, for
example `specs/003-mpris/`:

- `spec.md`: the problem, scope, what is out of scope, and testable
  acceptance criteria;
- `plan.md`: how it will be built, and the alternatives considered;
- `tasks.md`: the steps, ticked off as they are done;
- `evidence.md`: what was checked and the results (tests, builds, device
  checks, reviews).

The usual route:

1. Open an issue and agree the scope with the maintainer.
2. Write the spec and plan. Look at how the platform and upstream already
   solve the problem before adding anything new.
3. For a change to the UI, agree how it looks first, in the issue: compare it
   with the page of Jolla's apps and the pages of Swell that do the same, and
   go through "Screens" below.
4. Build it, with tests.
5. Record the results in `evidence.md`.
6. Open a pull request that links the issue.

The existing specs are worked examples.

## Code

- `bluos/` is a Qt Core and Network library for the BluOS control API. It has
  no QML or UI code.
- `src/` holds the app and what the QML pages need from the library.
- `qml/` holds the pages.
- The library passes on what the player sends: every item, action and value,
  not only the ones the app uses today. What the app offers, with which text,
  and what follows (a notice, a remorse, a reload) is decided in `src/` (the
  `Qml…` subclasses) or in QML. Ask: does the player send this, or does the
  app decide it?
- Where the library keeps an app choice because moving it would need code of
  our own, it is an option the page sets (a property with a NOTIFY signal),
  named as such in a comment.
- Moves between the layers use Qt's model/view mechanisms (`data()` and
  `roleNames()` in the subclass, a proxy model where rows are filtered).
- C++ follows the Qt Coding Style. QML follows the
  [Sailfish OS coding conventions](https://docs.sailfishos.org/Develop/Apps/Coding_Conventions/).
- Code, comments and documents are in English. User-visible text goes
  through `qsTr`; translations are in `translations/`.

## Screens

These hold for every screen of Swell. A design that departs from one says why.

- While there is something to play, the mini player is at the bottom of every
  page except Now Playing, and not on dialogs. It is there once, in
  `harbour-swell.qml`; a page does nothing for it.
- A setting of the player takes effect at once, without a button to accept it.
  Dialogs are for typed text, for values that belong together (volume limits)
  and for steps that need consent (a firmware update).
- A setting shows the choice at once and stays usable while the player answers.
  If the player refuses, it returns to the player's value and a notice says so.
  The inputs pages do not do this yet.
- A settings page reads the player's values when it is opened, and again after
  a change or reset made there.
- What a player does not offer is not shown.
- A row that opens settings has an icon from the theme and a label
  (`SettingsRow.qml`), as in Jolla's settings. A list of things and the actions
  on them have a heading each.
- Removing, clearing or resetting something on the player goes through a
  remorse. Taking a favorite away does not: the same menu adds it again.
- Settings that the player describes keep the player's own text and choices.

## Wording

- English follows the platform: US spelling ("Favorites"), short labels.
- Dutch uses the terms of Jolla's own apps where they exist ("Wachtrij",
  "Toevoegen aan favorieten", "Verwijderen"), and "nummer(s)" for tracks.
- German uses the terms of Jolla's own apps in the same way ("Warteschlange",
  "Umbenennen"), and "Titel" for tracks.
- A change that adds or changes a user-visible string updates the German,
  Dutch and English translations in the same pull request.
- No ellipsis in menu items, buttons or status texts ("Add player",
  "Connecting").
- Remorse texts say what is happening ("Wachtrij wordt gewist",
  "Wordt verwijderd").
- Group members are primary and secondary in Swell's own words; the API's
  master and slave names stay only where the player needs them.

## Building and testing

Use the [Sailfish SDK](https://docs.sailfishos.org/Tools/Sailfish_SDK/). From
the repository, with a build target selected:

```
sfdk build
sfdk build-shell sh -c "mkdir -p build/tests && cd build/tests && qmake ../../tests/tests.pro && make && make check"
```

All test suites must pass. New behaviour comes with tests. The tests use an
in-process fake player, so no real player is needed.

To install on a device registered in the SDK, copy the RPM with
`sfdk -c device=<device> deploy --manual`, then on the device run
`sdk-deploy-rpm ~/RPMS/<rpm>` in the user session and confirm on the phone.

## Working with an AI assistant

`AGENTS.md` has the instructions for coding assistants. In short:

- Swell is developed with AI assistants; the maintainer's pull requests do
  not repeat that. In yours, say briefly what an assistant helped with and
  how you checked the result.
- Only report tests and checks that actually ran, with their results.
- A review by an AI assistant is not a human review. The maintainer reviews
  every change before it is merged.
- Never commit secrets, credentials or data from real devices; use synthetic
  values.

## Releases

The maintainer decides on merges and releases.

- Versions are semantic. `Version` in `rpm/harbour-swell.spec` and `VERSION`
  in `harbour-swell.pro` match.
- A release has `Release: 1` and an annotated tag `vX.Y.Z` on its merge
  commit. The tag subject becomes the RPM changelog entry
  (`sfdk-changelog --auto-add-annotations`). Test builds for a device bump
  `Release` instead.
- The GitHub release carries RPMs for aarch64 and armv7hl with
  `SHA256SUMS`. Build each architecture from a clean checkout of the tag:
  objects left from the other architecture break `%install`. armv7hl is
  tested in the SDK only.
