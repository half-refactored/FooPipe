# Contributing

Contributions are welcome, provided they remain aligned with the architecture and licensing rules in this repository.

## Requirements

- keep the extraction engine independent from QML
- do not add Android or Java dependencies
- validate builds before claiming completion
- document new dependencies in DEPENDENCIES.md and THIRD_PARTY_NOTICES.md

## Workflow

1. Follow the documented architecture and maintain modularity.
2. Add relevant tests for new extraction or networking logic.
3. Run the relevant build and test commands.
4. Update documentation when the structure changes.

## Branches

FooPipe uses a classic branch model. Nobody commits directly to `main` or `dev`;
every change goes through a pull request so CI builds and tests it first.

| Branch | Purpose | Branches from | Merges into |
|---|---|---|---|
| `main` | Released code only. Every release is a `vX.Y.Z` tag on `main`. | – | – |
| `dev` | Integration branch for the next release. Default target for pull requests. | `main` | `main` (for a release) |
| `feature/<name>` | New functionality, e.g. `feature/tablet-support` | `dev` | `dev` |
| `fix/<name>` | Bug fix for the next regular release, e.g. `fix/mediaccc-video` | `dev` | `dev` |
| `hotfix/<name>` | Urgent fix for a released version | `main` | `main` **and** `dev` |
| `maintenance/<name>` | Build, CI, scripts, docs, dependency updates | `dev` | `dev` |
| `refactoring/<name>` | Code restructuring without behaviour change | `dev` | `dev` |

Names are lowercase with hyphens. Delete a branch after it is merged.

### Releasing

1. Bump the version in `manifest.json`, `foopipe.desktop` (`Name=`),
   `CMakeLists.txt`, `app/main.cpp` and `app/Application.cpp`, and add a
   `CHANGELOG.md` entry, on `dev`.
2. Open a pull request `dev` → `main` and merge it once CI is green.
3. Tag the merge commit: `git tag -a vX.Y.Z -m "FooPipe X.Y.Z"` and push the
   tag. CI then builds the click packages and publishes the GitHub release.

A hotfix is released the same way from `main`, then merged back into `dev`.

## Developer tools

- `scripts/setup-dev-env.sh` installs CMake, the compiler and Qt 5 on an
  Ubuntu/Debian PC (`--clickable` adds Clickable).
- `docs/DEVICE_TESTING.md` and `scripts/devices/`: drive the reference phones and the tablet remotely over adb (tap, swipe, screenshots, media-hub log).
- `scripts/install-on-phone.sh [version]` installs a released click on a phone
  connected over USB with developer mode on.
