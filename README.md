# FooPipe

FooPipe is a privacy-focused, native multi-service media streaming application for Ubuntu Touch phones and tablets and the Linux desktop. It continues [UPipe](https://github.com/abraham-ny/UPipe) by Abraham.

## Documentation

- **[User guide](USER_GUIDE.md)**: how to find, watch, download and collect
  videos and music with FooPipe.
- **[Developer guide](DEVELOPER_GUIDE.md)**: technologies, architecture,
  storage, Ubuntu Touch challenges and step-by-step build, test and release
  instructions (starts with a TL;DR).
- **[Ubuntu Touch reference](UBUNTU_TOUCH.md)**: building on and installing to
  a phone, media-hub pitfalls, debugging.

## Project goals

- native C++ and Qt application
- QML UI suitable for Ubuntu Touch and desktop Linux
- extraction engine independent of UI and playback logic
- modular service architecture inspired by NewPipe principles
- no Android, Java, JNI, or hard server dependency

## Current status

FooPipe 0.1.28 runs on Ubuntu Touch 24.04 (tested on a Pixel 3a XL).

- **Find:** search YouTube, SoundCloud, PeerTube, Bandcamp and media.ccc.de,
  with "More results" at the end of the list.
- **Watch:** 360p playback with seeking, a full-screen mode and a card that
  always shows which video a button acts on.
- **Download:** mixed video + audio, audio only or video only; pause,
  resume, retry, cancel; play saved files offline.
- **Collect:** playlists (add from the feed card or the player, reorder,
  remove, play all with automatic next item).
- **Remember:** watch and search history; play again from the history,
  remove entries or clear it.

See the [user guide](USER_GUIDE.md) for details and limitations.

## Screenshots

Taken on a Pixel 3a XL with Ubuntu Touch 24.04.

| Feed | More results | Player |
|:---:|:---:|:---:|
| <img src="docs/screenshots/feed.png" width="240" alt="Feed with YouTube search results, durations on the thumbnails"> | <img src="docs/screenshots/more-results.png" width="240" alt="Loading more results with a random waiting message"> | <img src="docs/screenshots/player.png" width="240" alt="Player with seek bar, controls, playlist and download buttons, autoplay and up next"> |
| **Playlist** | **Downloads** | **Library** |
| <img src="docs/screenshots/playlist.png" width="240" alt="Open playlist with Play all and up, down and remove buttons"> | <img src="docs/screenshots/downloads.png" width="240" alt="Saved files with Play and Delete"> | <img src="docs/screenshots/library.png" width="240" alt="Watch and search history with play, remove and clear all"> |

## Install

Download the click for your phone from the
[latest release](https://github.com/half-refactored/FooPipe/releases/latest)
(`FooPipe-arm64.click` for most phones, such as the Pixel 3a XL) and install it
with the OpenStore app or `click install`. Building it yourself is described
in [UBUNTU_TOUCH.md](UBUNTU_TOUCH.md).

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
original copyright notice is kept in [LICENSE](LICENSE).
