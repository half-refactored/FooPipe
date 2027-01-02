# Roadmap to FooPipe 1.0

**Goal:** FooPipe 1.0.0 as a GitHub release that works reliably on phone and
tablet, promises nothing it can't do, and is ready for the OpenStore.

The work is tracked as GitHub **milestones and issues**; this file is the
overview. Every issue gets its own branch (`feature/`, `fix/`, …) and a pull
request into `dev` (see [CONTRIBUTING.md](../CONTRIBUTING.md)).

| Version | Theme | Issues | Status |
|---|---|---|---|
| [0.1.26](https://github.com/half-refactored/FooPipe/milestone/1) | Get stable on the phone | #6 – #7 | ✅ released (0.1.26 – 0.1.31) |
| [0.2.0](https://github.com/half-refactored/FooPipe/milestone/2) | Promise only what works | #8 – #15 | ✅ released (0.2.0 – 0.2.3), #15 open |
| [0.3.0](https://github.com/half-refactored/FooPipe/milestone/3) | Tablet ([design](UI_DESIGN.md)) | #16 – #23 | ✅ mostly in 0.2.0; #20, #22, #23 open |
| [0.4.0](https://github.com/half-refactored/FooPipe/milestone/4) | Speed | #24 – #25, #54 – #56 | in progress |
| [0.5.0](https://github.com/half-refactored/FooPipe/milestone/5) | Languages and polish | #26 – #28 | open |
| [1.0.0](https://github.com/half-refactored/FooPipe/milestone/6) | Release | #29 – #33 | #29, #30 done (0.1.31) |
| [After 1.0](https://github.com/half-refactored/FooPipe/milestone/7) | mpv backend, Content Hub, volume | #34 – #36 | later |

What changed in each release: [CHANGELOG.md](../CHANGELOG.md). Older
planning notes and research: [history/](history/).

Issues labelled **decision** need the maintainer's choice before the work
starts: #15 armhf, #16 reference tablet, #26 languages, #31 OpenStore timing,
#32 mpv after 1.0.

## Definition of done (every version)

- CI green, new logic has a test
- Phone layout unchanged (and from 0.3.0: tested on the tablet)
- Tested on the phone before the release
- CHANGELOG updated

## Release steps

See [CONTRIBUTING.md → Releasing](../CONTRIBUTING.md#releasing).

## Risks

| Risk | Countermeasure |
|---|---|
| YouTube changes break yt-dlp | Current yt-dlp in every release; smoke test against a live video before each release |
| OpenStore rejects YouTube downloads | Check rules before 1.0 (#31); OpenStore build without downloads if needed |
| armhf has no Deno, so no YouTube | Decision #15 |
| Only one tablet to test on | Desktop window and Lomiri VM first, tablet to confirm |
