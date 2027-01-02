# Dependencies and Platform Requirements

## Required runtime and build layers

### Core toolchain

- CMake
- C++17 compiler (preferably C++20 when available)
- Qt 5.15 or later for the current environment
- Qt Network
- Qt QML / Quick
- Qt Quick Controls 2
- Qt SQL

### Media playback runtime

- Qt Multimedia QML module (`QtMultimedia 5.12` or newer)
- A working Qt Multimedia backend; the desktop build uses GStreamer 1.x
- GStreamer playback plugins for the codecs/formats returned by yt-dlp and provider URLs
- Ubuntu Touch packages must provide the matching Qt Multimedia QML module and backend plugins

### Service and parser support

- JSON parsing via Qt JSON or QJsonDocument-compatible APIs
- HTML parsing via a lightweight native parser or a controlled extraction pipeline
- URL validation and redirection handling via Qt Network

## Recommended implementation strategy

- Build the first project version with Qt 5.15 desktop toolchain.
- Keep provider extraction separate from the Qt Multimedia playback sink.
- Add service implementations incrementally instead of building all services at once.

## Ubuntu Touch / Lomiri notes

- Clickable is required for packaging, but it is not installed in this environment.
- Lomiri-specific libraries may be used when the target SDK is available.
- The project must remain compatible with Linux desktop even before Ubuntu Touch packaging is validated.

## Licensing and compatibility

All third-party dependencies must be reviewed before inclusion. The default project code will be released under MIT unless a dependency imposes a stricter requirement. No GPL-only code should be bundled without a clear compliance review.
