# Development Log

## Phase 1 – Environment inspection and project foundation

- Inspected the local development environment.
- Confirmed Qt 5.15 and CMake are available.
- Confirmed Clickable and GStreamer are not installed in the current environment.
- Established that the project must first be built and tested as a desktop Qt app before Ubuntu Touch packaging is attempted.

## Phase 2 – Service research

- Captured the multi-service architecture and complexity model for YouTube, SoundCloud, PeerTube, Bandcamp, media.ccc.de, and others.
- Confirmed that each service should implement a common interface with explicit supported operations.

## Phase 3 – Architecture and core design

- Established the modular app and extraction model.
- Set up a reusable service registry and a shared parsing utility layer.

## Phase 4 – Project skeleton and build system

- Created the Qt/QML desktop shell and validated the build.

## Phase 5 – Core networking and extraction engine

- Added the HTTP client foundation and service registry.
- Added shared data models and fixture-based validation.

## Phase 6 / 7 – Service expansion

- Implemented the first service: SoundCloud.
- Implemented a second service skeleton: PeerTube.
- Implemented a third service skeleton: Bandcamp.
- Implemented a fourth service skeleton: media.ccc.de.
- Verified all service fixture tests are passing under the project build.

## Phase 8 – Playback and download abstraction

- Added a platform-neutral playback state engine.
- Added a download manager abstraction with queued task handling.
- Verified the playback/download logic with fixture-like regression tests.

## Architectural decisions

- Use Qt 5 for the initial desktop build because it is the available system toolchain.
- Keep the app shell and extraction engine decoupled.
- Use CMake as the canonical build system.
- Keep a modular service layer that can expand to YouTube, SoundCloud, PeerTube, Bandcamp, and others.

## Current status

The project has moved from the planning stage into a real service-layer implementation. The repository now includes architecture documents, build targets, parsing utilities, and multiple fixture-backed service skeletons.
