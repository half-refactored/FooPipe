# FooPipe

FooPipe is a privacy-focused, native multi-service media streaming application for Ubuntu Touch phones and tablets and the Linux desktop. It continues [UPipe](https://github.com/abraham-ny/UPipe) by Abraham.

## Documentation

- **[User guide](docs/USER_GUIDE.md)**: how to find, watch, download and collect
  videos and music with FooPipe.
- **[Developer guide](docs/DEVELOPER_GUIDE.md)**: technologies, architecture,
  storage, Ubuntu Touch challenges and step-by-step build, test and release
  instructions (starts with a TL;DR).
- **[Ubuntu Touch reference](docs/UBUNTU_TOUCH.md)**: building on and installing to
  a phone, media-hub pitfalls, debugging.
- **[Privacy](PRIVACY.md)**: FooPipe collects nothing; which servers it
  contacts and what stays on the device.
- **[Third-party notices](THIRD_PARTY_NOTICES.md)**: licenses of the bundled
  yt-dlp and Deno.
- **[Design](docs/UI_DESIGN.md)**, **[subscriptions](docs/SUBSCRIPTIONS.md)**,
  **[roadmap](docs/ROADMAP.md)** and **[device testing](docs/DEVICE_TESTING.md)**;
  building: [docs/BUILDING.md](docs/BUILDING.md); older notes in
  [docs/history/](docs/history/).

## Project goals

- native C++ and Qt application
- QML UI suitable for Ubuntu Touch and desktop Linux
- extraction engine independent of UI and playback logic
- modular service architecture inspired by NewPipe principles
- no Android, Java, JNI, or hard server dependency

## Current status

FooPipe 0.2.2 runs on Ubuntu Touch 24.04 phones and tablets.

### Tested devices

| Device | Ubuntu Touch | Video | Notes |
|---|---|---|---|
| Google Pixel 3a XL | 24.04-1.x stable | ✅ | Reference phone |
| OnePlus Nord N100 | 24.04-2.x daily | ✅ | Small screen (720 px wide) |
| Lenovo Tab M10 (TB-X605) | 24.04-1.x daily | ✅ from system build **708** | Tablet; on older builds video makes the system's media service hang – update the system, or use *Settings › Player › Audio only* |

On devices that can't play video, FooPipe offers to play the sound only.
The layout adapts to phones and tablets in portrait and landscape and to
computer monitors ([docs/UI_DESIGN.md](docs/UI_DESIGN.md)).

- **Find:** search YouTube, SoundCloud, PeerTube, Bandcamp and media.ccc.de,
  with "More results" at the end of the list.
- **Watch:** playback with seeking, quality setting, full screen, a mini
  player while you browse, and an "Up next" list.
- **Download:** mixed video + audio, audio only or video only; pause,
  resume, retry, cancel; play saved files offline.
- **Collect:** playlists (add from the feed card or the player, reorder,
  remove, play all with automatic next item).
- **Follow:** subscribe to YouTube and PeerTube channels, media.ccc.de
  conferences and SoundCloud and Bandcamp artists; what's new appears under
  Subscriptions.
- **Remember:** watch and search history; play again from the history,
  remove entries or clear it.

See the [user guide](docs/USER_GUIDE.md) for details and limitations.

## Screenshots

Taken on a Pixel 3a XL with Ubuntu Touch 24.04.

| Feed | Selected | Player |
|:---:|:---:|:---:|
| <img src="docs/screenshots/feed.png" width="240" alt="media.ccc.de feed with recent talks and their conferences"> | <img src="docs/screenshots/selected.png" width="240" alt="Selected talk: Play across the card, Download and Playlist below"> | <img src="docs/screenshots/player.png" width="240" alt="Player with video, seek bar, the playing stream's resolution and codecs, Playlist and Download buttons, autoplay and up next"> |
| **More results** | **Playlist** | **Downloads** |
| <img src="docs/screenshots/more-results.png" width="240" alt="End of the feed with the More results button"> | <img src="docs/screenshots/playlist.png" width="240" alt="Open playlist with Play all and up, down and remove buttons"> | <img src="docs/screenshots/downloads.png" width="240" alt="Saved files with Play and Delete"> |
| **Library** | | |
| <img src="docs/screenshots/library.png" width="240" alt="Watch and search history with play, remove and clear all"> | | |

## Install

Download the click for your phone from the
[latest release](https://github.com/half-refactored/FooPipe/releases/latest)
(`FooPipe-arm64.click` for most phones, such as the Pixel 3a XL) and install it
with the OpenStore app or `click install`. Building it yourself is described
in [UBUNTU_TOUCH.md](docs/UBUNTU_TOUCH.md).

## Build

```bash
cmake -S . -B build
cmake --build build
./build/FooPipe
```

## Roadmap

1. Desktop build validation
2. Networking and extraction engine abstractions
3. Fixture-based testing
4. SoundCloud implementation
5. Additional services and YouTube research
6. Ubuntu Touch packaging and OpenStore readiness

## Developer

FooPipe is developed by half-refactored, with tablet support and OpenStore
publishing as the next goals.

## Credits

FooPipe is an independent continuation of
[UPipe](https://github.com/abraham-ny/UPipe) by Abraham (abraham-ny,
https://abrahamonline.netlify.app), released under the MIT License. The
original copyright notice is kept in [LICENSE](LICENSE). The bundled
yt-dlp and Deno keep their own licenses, see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
