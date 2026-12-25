<!-- Contribution template 1.5.0, 2026-12-25. -->

## Change

What does this solve, and what changes for users or developers? Link the
issue and the design where there is one.

## Validation

Which checks ran, on which version and target? Include failures and gaps.
What ran against the real device or service, and what only against a test
double? Name behaviour a double invents ([measured behaviour](https://github.com/misja/sailfish-workspace/blob/main/docs/development/principles.md#measured-behaviour)).

Does the change move a responsibility between library and app, or add an app
choice to the library? Say which, and why ([library and app](https://github.com/misja/sailfish-workspace/blob/main/docs/development/principles.md#library-and-app)).
Say which checks were automated, an assistant review or a human review. For crypto, isolation or release-critical changes, link the separate
verification.

## Review

- [ ] No names of people outside the required identity places, and no local
      values (addresses, device, room or share names) in files, commits or
      this text ([principles](https://github.com/misja/sailfish-workspace/blob/main/docs/development/principles.md#personal-information)).
- [ ] User-facing text follows [Writing](https://github.com/misja/sailfish-workspace/blob/main/docs/development/principles.md#writing).
- [ ] Workarounds and custom mechanisms used instead of platform or upstream
      facilities are named, with the reason.

State any maintainer decision this revision needs. Merge acceptance does not authorize
device or system changes, package publication or upstream submission.
