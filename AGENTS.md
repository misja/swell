# Agent instructions — Sailfish workspace

Baseline version: 2.1.0 (2026-12-25).

Instructions for coding assistants. Contributors start with CONTRIBUTING.md;
the reasons behind these rules are in docs/development/principles.md, the
roles in docs/development/agent-governance.md. The maintainer decides on
merges and releases. Project artifacts are English; discussion is in the
maintainer's language. These rules apply to every delegated agent too: carry
them into each delegated task and across sessions.

For Swell: this file is the Sailfish workspace baseline
(https://github.com/misja/sailfish-workspace), copied as the workspace asks;
the docs/development documents it names are in that repository.
CONTRIBUTING.md describes how Swell is built, tested and changed. Swell has
no ADRs; its decisions are in specs/. The rules on OBS, runtime isolation and
crypto do not apply to Swell.

## Before work

- Read the local handoff for the work, the open issues and pull requests, and
  the relevant accepted ADR.
- Follow the staged-role workflow: record a bounded scope, acceptance
  criteria, the accountable owner and the required reviewer in the existing
  issue or handoff. One owner per task; consulting a role does not transfer
  ownership. One spec/plan/task set per feature. The session handoff stays in
  a local file outside the repositories. No duplicate process documents,
  parallel backlogs or speculative repositories.
- Research first: upstream documentation and source, the platform's own
  facilities and packaging in the version in use, and the general
  software-engineering patterns and standard solutions that fit. A familiar
  name or pattern is not evidence of behaviour: verify it in that version.
  Record in the existing issue or handoff what already solves the problem and
  the gap that remains. A design that keeps needing guards and special cases
  needs a better model, not more guards.
- Make routine choices within the scope yourself. A blocker gets one clarification
  round-trip, then goes to its decision owner with one recommendation, its
  reason and the options it was weighed against.

## Design

- Prefer the least intrusive solution on maintained upstream behaviour and
  Sailfish/RPM facilities. No project-specific framework, process
  coordinator or replacement for an existing facility to preserve an
  unexamined earlier choice; a departure needs a concrete necessity and
  maintenance justification and the maintainer's agreement before it is
  built. Normal users never inspect or kill processes for package
  operations.
- A library for a device or service passes on everything it sends; the app
  decides what it offers. App choices left in the library are app-set
  options, named. Moving a responsibility between them is the maintainer's
  decision, with options and cost stated first.
- Test doubles, demos and fixtures behave as measured on the device or
  service (dated, cited); unmeasured behaviour is marked invented and is an
  open risk. Specs list every end state of a stateful feature; results say
  what ran on the device and what on a double.
- Support only the project's recorded target versions: add no version checks,
  conditional code or skipped tests for older ones. Package version
  requirements and upstream's own conditions stay.
- Pin source, tool and template versions; cite dated evidence; separate
  facts, observations, assumptions and open questions. No silent upstream
  updates or automatic Chum webhooks.

## Review and checks

- A separate agent reviews substantial scope/design decisions before
  building, checking necessity, simpler alternatives and maintenance cost;
  reviewers challenge invented requirements as well as implementations.
  Crypto, runtime/package isolation and release-critical changes also get a
  separate review of the result. Delegation is authorized for these reviews;
  other distinct agents only on explicit delegation.
- The builder does not review its own work; tests, changed role labels and
  merge approval do not replace the review. Resolve findings first; report a
  missing reviewer instead of proceeding.
- Run checks appropriate to the change, regression tests included; record
  failures and limitations. Never call unexecuted tests passed. Know which
  question a run answers and that it can answer it; stop when it is
  answered, and repeat only for a stated reason.
- A conclusion that rests on finding nothing needs proof that the check can
  find a known case.
- A reviewer's finding is a lead: verify it before acting on it or repeating
  it. A test added for a fix is seen to fail without it; say so when a fix
  has no test.
- Before a pull request, changes to our C or C++ code get a test run with
  sanitizers, every report attributed, and a code-quality review of the
  whole diff by a separate agent; delegation is authorized. Scale both to
  the change; say what could not run.
- AI tools cannot approve their own work, waive acceptance criteria or
  authorize deployment or publication. Name automated checks, assistant
  review and human review as what they are; assistant review is not a human
  security audit or release approval.

## Pull requests

- The maintainer approves the diff and the text before a pull request is
  opened; later changes to either are shown first too.
- Open pull requests that do not build on each other merge cleanly in any
  order, and each passes its tests alone. Resolve overlaps in the branches,
  not at merge time.
- Corrections to an open pull request go into that pull request.
- No line in the pull request says it was made with AI; CONTRIBUTING
  discloses that for our repositories.

## Permissions

- Autonomous: routine, reversible local work within the reviewed scope.
- Explicit, scoped approval: software installation, remote repository
  creation and push, OBS writes and publication, device, system and
  destructive changes, security exceptions. Architecture approval does not
  grant these.
- Never inspect, import, export or log real private keys, password stores,
  OTP seeds/URIs, passwords or recovery codes; use synthetic fixtures and
  published test vectors.
- Preserve Jolla packages, binaries and libraries. Private runtime isolation
  covers ELF loading, helper paths, RPM resolution, configuration, agent
  sockets and upgrade/removal.

## Public text

- Repositories and everything published from them are public; local facts
  stay local. Name roles ("the maintainer"), never other people from our own
  process; names appear only in outside information reproduced as is
  (licences, cited sources). No real IP/MAC addresses, host, device, room or
  share names: use placeholders. Required identity stays only in
  copyright/licence notices, packaging metadata, git authorship and
  account-based URLs/IDs. Check before every push, PR, issue or release.
- Write for the reader: say what is, briefly. Leave out what the reader
  already knows, intentions, praise and hand-maintained detail; keep our
  process out of user-facing text; no chat residue in commits, PRs or
  handoffs. In pull requests, issues and comments, give a
  measurement in one sentence; details go in the spec's evidence, raw logs
  stay local.

Child repositories carry this file themselves: a parent file outside their
Git root is not assumed loaded. In a fork of an upstream project the rules
apply too, but the file stays local and is never committed: exclude it
through `git rev-parse --git-path info/exclude`, and copy it into each new
worktree. Copy changes with the baseline version and the reviewed diff.

## Swell: platform mechanisms in code

Code here is reviewed, maintained and learned from by people (workspace
principles, "Platform mechanisms in code").

- Before writing a component, model, loader or workaround, look up the
  standard mechanism in the SDK target itself (the `qmldir` of
  Sailfish.Silica, the target's Qt headers) and cite it.
- Prefer Silica components, Qt model classes, properties with NOTIFY
  signals, explicit parameters and reacting to the actual change. Avoid
  look-alike components, hidden or zero-height rows, binding tricks or
  counters, behaviour derived from string contents, and timers that guess.
- If the platform has no mechanism and other apps do without, Swell does
  without too. Otherwise state the gap and ask the maintainer before
  building an own solution.
- Name any remaining own solutions in the pull request, unprompted.
