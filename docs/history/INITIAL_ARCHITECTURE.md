# Initial Architecture

## High-level design

UPipe should be organized into the following layers:

1. UI layer
   - QML views
   - desktop and Ubuntu Touch navigation patterns
   - service browsing and player interfaces

2. Application controller
   - state management
   - service registry coordination
   - settings and navigation orchestration

3. Extraction engine
   - common request pipeline
   - parsers and data transforms
   - service-specific implementations

4. Networking layer
   - HTTP requests
   - redirect handling
   - cookies and headers
   - timeout and retry logic

5. Playback engine
   - media source abstraction
   - quality selection
   - playback state tracking

6. Download manager
   - download queue
   - file naming and storage rules
   - progress reporting

7. Persistence layer
   - SQLite-backed local storage for history, subscriptions, and settings

8. Testing layer
   - fixtures
   - unit tests
   - service extraction tests

## Service interface concept

Every service implements a common interface that includes operations such as:

- search
- video lookup
- stream extraction
- channel lookup
- playlist lookup
- comments and subtitles where available

The interface should be asynchronous and independent from QML. The UI should only consume models and signals, not perform network work directly.

## Data model direction

The project should use common data model classes to represent:

- Video
- AudioStream
- VideoStream
- Channel
- Playlist
- SearchResult
- Comment
- Subtitle
- Subscription
- DownloadTask

This makes service implementations more repeatable and reduces UI coupling.

## Current phase

The repository currently establishes the foundation for this architecture: build configuration, runtime scaffolding, documentation, and a minimal desktop app shell.
