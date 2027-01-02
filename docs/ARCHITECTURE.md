# Architecture

FooPipe follows a layered design:

- UI: QML and Qt Quick interfaces
- app controller: state and navigation management
- core network layer: HTTP and response handling
- extraction engine: service-specific parsing and media discovery
- playback abstraction: audio and video playback pipeline
- downloads: file management and progress handling
- persistence: SQLite-backed local data
- services: site implementations such as SoundCloud, PeerTube, and YouTube

The extraction engine is intentionally independent from the QML UI so the logic can be reused in multiple environments.
