# FooPipe developer guide

This document covers how FooPipe is built and why it is built that way:
technologies, architecture, data flow, storage, the UI's conventions, and
every Ubuntu Touch problem we hit along with how it was solved. It ends with
step-by-step guides for common jobs.

For using the app, see [USER_GUIDE.md](USER_GUIDE.md). The Ubuntu Touch
build-and-install reference is in [UBUNTU_TOUCH.md](UBUNTU_TOUCH.md).

Written for FooPipe 0.2.2, tested on a Google Pixel 3a XL (`bonito`, arm64)
with Ubuntu Touch 24.04.

---

## TL;DR

- **What it is:** a native C++17 / Qt 5.15 / QML media client for YouTube,
  SoundCloud, PeerTube, Bandcamp and media.ccc.de. It is packaged as a
  **click** for Ubuntu Touch and also runs on desktop Linux.
- **How it gets streams:** YouTube and SoundCloud go through a bundled
  **yt-dlp** plus **Deno** (needed for YouTube's JavaScript challenge).
  PeerTube, Bandcamp and media.ccc.de go through their JSON/HTML APIs.
- **How it plays:** QML `MediaPlayer`. On the phone that means the `aal`
  plugin, then **media-hub**, then GStreamer. Only progressive streams play,
  so YouTube is limited to format 18 (360p).
- **Where the code is:**
  - `app/Application.*` is the facade QML talks to (`foopipeApp`).
  - `ui/Main.qml` is the whole UI.
  - `core/` holds the database, downloads, yt-dlp runner, HTTP and the
    playback state.
  - `services/` holds one parser per service.
- **Threading:** slow work runs on a `std::thread`, and the result comes back
  to the GUI thread with `QMetaObject::invokeMethod(..., Qt::QueuedConnection)`.
  Every job carries a **request id**, and stale results are dropped.
- **Storage:** SQLite at `~/.local/share/foopipe.half-refactored/foopipe.db`. Downloads go
  to `~/.local/share/foopipe.half-refactored/Downloads`. New columns are added in
  `ensureSchema()` with `ALTER TABLE`.
- **The five rules that cost us the most time:**
  1. Never bind to `MediaPlayer.seekable`, `hasVideo` or `volume` on Ubuntu
     Touch; they never update. And don't trust `EndOfMedia` right after a
     source change.
  2. Keep one `VideoOutput` alive and visible.
  3. Don't emit a change signal hundreds of times a second; the GUI freezes.
  4. Don't capture the screen with `mirscreencast` while testing; it freezes
     the captured app.
  5. Bump the version for every install.
- **Build and install on the phone** (details in
  [§9.2](#92-build-and-install-on-the-phone)):

  ```bash
  # inside the phone's Libertine "noble" container
  cmake -S . -B build && nice -n 19 cmake --build build --parallel 2
  QT_QPA_PLATFORM=offscreen ctest --test-dir build
  DESTDIR=/tmp/foopipe-stage cmake --install build
  # on the phone
  click build --no-validate /tmp/foopipe-stage
  busctl --system call com.lomiri.click /com/lomiri/click com.lomiri.click Install s ~/foopipe.half-refactored_<version>_arm64.click
  ```

---

## Contents

1. [Technology stack](#1-technology-stack)
2. [Repository map](#2-repository-map)
3. [Architecture](#3-architecture)
4. [Data flows](#4-data-flows)
5. [Storage](#5-storage)
6. [The UI (Main.qml)](#6-the-ui-mainqml)
7. [Ubuntu Touch challenges and solutions](#7-ubuntu-touch-challenges-and-solutions)
8. [Testing](#8-testing)
9. [Manual: step-by-step guides](#9-manual-step-by-step-guides)
10. [Known limitations and ideas](#10-known-limitations-and-ideas)
11. [Other documents](#11-other-documents)

---

## 1. Technology stack

| Layer | Technology | Used for |
|---|---|---|
| Language | **C++17** (`CMAKE_CXX_STANDARD 17`) | Everything outside the UI |
| Framework | **Qt 5.15**: Core, Gui, Qml, Quick, QuickControls2, Multimedia, Sql, Network, Test | Ubuntu Touch 24.04 ships Qt 5.15 |
| UI | **QML** with Qt Quick Controls 2, `Default` style | One file, `ui/Main.qml`, compiled in through `qml.qrc` |
| Playback | **Qt Multimedia** `MediaPlayer` + `VideoOutput` | Desktop: GStreamer. Phone: `aal` plugin, then **media-hub** (`com.lomiri.MediaHub.Service`) |
| Database | **SQLite** through `QtSql` (`QSQLITE`) | Settings, history, subscriptions, playlists |
| Networking | `QNetworkAccessManager` (`core/networking/HttpClient`, `DownloadManager`) | APIs, thumbnails, ranged downloads |
| Extraction | **yt-dlp** (standalone aarch64 build), called with `QProcess` | YouTube and SoundCloud search and streams |
| JS runtime | **Deno** | Lets yt-dlp solve YouTube's player challenge, which unlocks format 18 |
| Build | **CMake** + **CTest** | Native and click builds |
| Packaging | **click** + **AppArmor** (`foopipe.apparmor`: `networking`, `audio`, `video`) | Installing on Ubuntu Touch |
| Phone build host | **Libertine** container (`noble`, arm64) | Building on the phone itself |
| Optional | **Clickable** (`clickable.yaml`) | Cross-building from a PC with Docker |
| CI | GitHub Actions (`.github/workflows/release.yml`) | Native build and tests on every push. A `v*` tag also builds arm64/armhf/amd64 clicks with Clickable, bundling checksum-verified yt-dlp and Deno (none for armhf), and publishes a GitHub release |
| Shell | **Lomiri** on **Mir**; Qt platform plugin `ubuntumirclient` | Window management, launcher, app lifecycle |

---

## 2. Repository map

```
app/
  main.cpp              start-up: scale factor, style, app name, QML engine
  Application.h/.cpp    FooPipeApplication: the facade QML calls (search, play,
                        download, playlists, history, settings)
core/
  database/             DatabaseManager: SQLite schema, queries, migrations
  downloads/            DownloadManager: ranged chunked downloads, states
  extraction/           YtDlpRunner (bundled yt-dlp + Deno), ServiceRegistry,
                        ParsingUtils (yt-dlp JSON helpers, thumbnails)
  networking/           HttpClient (thin QNetworkAccessManager wrapper)
  playback/             PlaybackEngine: playback state and source shared with QML
models/MediaModels.h    SearchResult, Video, AudioStream, VideoStream,
                        DownloadTask, Playlist
services/               ServiceInterface + one folder per service
                        (youtube, youtube_music, soundcloud, peertube,
                        bandcamp, mediaccc): parse search and media JSON
ui/Main.qml             the whole UI (≈2,750 lines)
tests/unit/             7 Qt Test suites; tests/fixtures/ holds recorded JSON
bundle/                 (gitignored) yt-dlp/ and deno for the click
assets/                 icon
manifest.json, foopipe.desktop, foopipe.apparmor   click metadata
```

---

## 3. Architecture

```
┌──────────────────────────── ui/Main.qml ────────────────────────────┐
│ pages (StackLayout by activeView) · selection card · player · dialogs │
│ MediaPlayer + VideoOutput (one instance, never recreated)            │
└───────────────▲───────────────────────────────┬──────────────────────┘
       properties/signals                 Q_INVOKABLE calls
┌───────────────┴──── app/Application (foopipeApp) ┴──────────────────────┐
│ request ids · worker threads · state for QML (status, results,        │
│ extractedVideo, playbackSource/State, downloads, playlists, history)  │
└──┬──────────────┬───────────────┬───────────────┬──────────────┬─────┘
   │              │               │               │              │
DatabaseManager DownloadManager YtDlpRunner    HttpClient   PlaybackEngine
 (SQLite)       (QNAM, ranges)  (QProcess)     (APIs)       (state only)
                                   │
                         services/* parsers (JSON → models)
```

### 3.1 The facade

`FooPipeApplication` is registered as the context property `foopipeApp`
(`app/main.cpp`). QML never talks to `core/` directly:

- **Properties with NOTIFY signals:** `searchResults`, `extractedVideo`,
  `playbackSource`, `playbackState`, `workInProgress`, `status`,
  `downloadTasks`, `playlists`, `watchHistory`, `recentSearches`,
  `serviceCatalog`, `version`.
- **`Q_INVOKABLE` methods:** `searchAsync`, `playMediaAsync`,
  `extractVideoAsync`, `cancelPendingPlayback`, `downloadUrl`,
  `pause/resume/cancelDownload`, `downloadedFiles`, `playLocalFile`,
  `deleteDownloadedFile`, `createPlaylist`, `deletePlaylist`,
  `addToPlaylist`, `playlistItems`, `removePlaylistItem`, `movePlaylistItem`,
  `removeWatchHistoryItem`, `clearWatchHistory`, `removeRecentSearch`,
  `clearSearchHistory`, `get/setSetting`, and others.

### 3.2 Threads and request ids

yt-dlp takes several seconds for a search and about 18 s to open a YouTube
video on the phone. That work runs on a `std::thread`. The result is posted
back with `QMetaObject::invokeMethod(this, lambda, Qt::QueuedConnection)`, so
every state change happens on the GUI thread.

Users switch videos while one is still loading. Without protection, the slow
first result would arrive last and start the wrong video. So every
asynchronous job takes a number:

```cpp
const int request = ++m_playRequestId;
std::thread([=] {
    QVariantMap video = extractVideo(serviceId, target);
    QMetaObject::invokeMethod(this, [=] {
        if (request != m_playRequestId) return;   // superseded or Stop pressed
        ...
    }, Qt::QueuedConnection);
}).detach();
```

There are three counters: `m_playRequestId`, `m_extractRequestId` (download
formats) and `m_searchRequestId`. `cancelPendingPlayback()` increments the
play counter, which is how **Stop** cancels a load.

### 3.3 Playback bridge

`PlaybackEngine` (C++) only holds the **source URL and state**; it does not
play anything. QML's `MediaPlayer` follows it:

```qml
Connections {
    target: foopipeApp
    function onPlaybackSourceChanged() { mediaPlayer.stop(); mediaPlayer.source = foopipeApp.playbackSource }
    function onPlaybackStateChanged()  { /* 1 = play, 2 = pause, else stop */ }
}
```

The QML player must live in QML so that its `VideoOutput` can supply the GL
consumer media-hub needs ([§7.2](#72-media-hub-the-phones-player)). Seeking,
position and duration are handled in QML.

### 3.4 Service routing

| Service | Search | Media / streams |
|---|---|---|
| YouTube, YouTube Music | `yt-dlp --flat-playlist --dump-single-json ytsearch10:<query>` | `yt-dlp --dump-single-json --no-playlist <url or id>` |
| SoundCloud | `yt-dlp … scsearch10:<query>` (the parser also reads SoundCloud API JSON) | yt-dlp |
| PeerTube | `peertube.tv/api/v1/search/videos` | PeerTube video API |
| Bandcamp | `bandcamp.com/search` | album/track pages |
| media.ccc.de | `api.media.ccc.de/public/events/(recent|search)` | event API |

Each `services/<name>/` class implements `ServiceInterface`. Its
`parseSearch` and media parsers turn JSON into the structs in
`models/MediaModels.h`, so they can be tested against fixtures without
network. `YtDlpRunner` finds the bundled binary next to the executable,
passes `--ignore-config --no-warnings --cache-dir ~/.cache/foopipe.half-refactored`
and `--js-runtimes deno:<path>`, and applies a timeout.

---

## 4. Data flows

### 4.1 Search

1. `runSearch()` in QML calls `foopipeApp.searchAsync(service, query)`.
2. A worker thread calls `search()`, which runs yt-dlp or the HTTP API and a
   parser.
3. The result is checked against `m_searchRequestId`, then
   `searchResults` changes and the list rebuilds.
4. Each result map holds `id`, `title`, `author`, `url`, `thumbnailUrl`,
   `type`, `durationSeconds`.
5. **More results:** `searchAsync(service, query, page)` with `page > 1`
   fetches the next page and appends only results whose `id` isn't listed
   yet. Then `feedPageLoaded(page, added)` tells QML how many were new; 0
   means the end.

   | Service | Paging |
   |---|---|
   | YouTube / SoundCloud | `ytsearch<page·10>:` / `scsearch<page·10>:` with `--playlist-items <first>-<last>` |
   | PeerTube | `start=(page−1)·20` |
   | media.ccc.de, Bandcamp | `page=<n>` |

   yt-dlp has no offset for searches, so it searches `page·10` entries and
   prints only the last 10. Page 2 took 7 s on the Pixel 3a XL.

### 4.2 Play

1. `playSelected()` stores `loadedMediaId` and `loadedTitle`, opens the player
   page (`activeView = 6`) and calls `playMediaAsync(service, id, url)`.
2. The worker calls `extractVideo()`, which returns `videoStreams` and
   `audioStreams`, each with `url`, `hasAudio`, `protocol` and so on.
3. The GUI thread drops stale results (request id) and sets
   `extractedVideo`, which also fills the download dialog.
4. It picks the first **video stream with audio** (progressive), else audio,
   else video. Then `PlaybackEngine::setSource`, then `play()`.
5. It saves a watch-history row plus its details (URL, author, thumbnail,
   duration).
6. QML gets `playbackSourceChanged`; `MediaPlayer` loads the stream and
   media-hub plays it.

### 4.3 Download

1. `downloadSelected()` opens the dialog and calls `extractVideoAsync`.
2. Formats are filtered to `protocol` `http`/`https`/empty (HLS/DASH can't
   be saved as one file) and sorted: mixed, then audio, then video.
3. `foopipeApp.downloadUrl(url, name)` hands the job to `DownloadManager`.
4. `DownloadManager` downloads in **10 MB `Range` requests**
   (`requestNextChunk` / `onChunkFinished`). It reads the total from
   `Content-Range`, follows redirects (`NoLessSafeRedirectPolicy`), and
   writes to the file as data arrives.
5. States: `downloading → paused / finished / failed`, each with an error
   message.
   - Pause keeps the bytes already written, and resume appends to them.
   - Retry starts over.
   - Cancel deletes the partial file.
6. Progress signals are limited to **4 per second** (`emitProgress()`); see
   [§7.6](#76-gui-freezes-from-signal-floods).

### 4.4 Playlists

- Rows live in `playlist_items` with a dense `position` (0, 1, 2, …).
- **Add:** the duplicate check is on (`playlist_id`, `service_id`,
  `media_id`); the item is appended at `MAX(position) + 1`.
- **Remove:** delete the row, then shift every later position down by one.
- **Move:** swap positions with the neighbour inside a transaction.
- **Playback:** QML copies the items into `playQueue`. At `EndOfMedia` it
  plays `playQueueIndex + 1`. When the playing playlist is edited,
  `syncQueue()` re-reads it and finds the current item by `loadedMediaId`.
- **Service:** items carry `serviceId`, and `mediaService(result)` uses it
  instead of the selected service. That lets a SoundCloud item play while
  YouTube is selected.

### 4.5 Autoplay

- `autoplayEnabled` is set from the `autoplay` setting, which defaults to
  `true`. The player's Autoplay switch and the Settings switch both go
  through `setAutoplay()`. Each uses `Binding on checked`, so it keeps
  following the setting after the user toggles it.
- `upNext()` returns the next playlist item when a playlist plays.
  Otherwise it returns the feed result after `loadedMediaId`, or `null`.
- `handleMediaEnd()` decides whether media really ended. It runs on
  `EndOfMedia` and (via `Qt.callLater`) on every stop, because at a real end
  media-hub **stops first** and the stop resets `lastPosition` to 0. So it
  compares `playedPosition` / `playedDuration`, which are reset only on a
  source change. It ignores:
  - ends not near the duration,
  - the first 3 s after a source change,
  - anything while new media loads (`awaitingPlayback`, `workInProgress`),
  - a Stop the user pressed (`userStopped`),
  - a second report for the same source (`endHandled`).

  Then `playNextAutomatically()` runs if autoplay is on and `upNext()` isn't
  null; otherwise playback stops.
- *Up next* in the player binds to `upNext()`. QML re-evaluates it when
  `playQueue`, `searchResults` or `loadedMediaId` change.

### 4.6 Waiting messages

`waitingMessages` holds 42 short jokes. A timer that runs while
`workInProgress || awaitingPlayback` picks a different one every 4.5 s.
They show in the player's loading cover, the empty feed, the download
dialog and the "More results" button.

### 4.7 History

- **Watch history:**
  - `playMediaAsync` writes the row (position 0) plus its details.
  - A 5 s QML timer saves the real position (`lastPosition / 1000`) while
    playing.
  - Playing again from the Library builds a result map from the row and
    calls `playSelected()`.
- **Search history:** added on each search when the setting allows it;
  duplicates are removed when the list is read.

---

## 5. Storage

| What | Where (confined click) |
|---|---|
| Database | `~/.local/share/foopipe.half-refactored/foopipe.db` |
| Downloads | `~/.local/share/foopipe.half-refactored/Downloads/` |
| yt-dlp / Deno cache | `~/.cache/foopipe.half-refactored/` |
| Program, yt-dlp, Deno | `/opt/click.ubuntu.com/foopipe.half-refactored/current/` (read-only) |

On desktop, Qt's `AppDataLocation` for the application name `foopipe.half-refactored`
is used; downloads go to the user's Downloads folder.

### 5.1 Schema

```sql
settings        (key TEXT PRIMARY KEY, value TEXT)
search_history  (id, query, service_id, created_at)
subscriptions   (id, service_id, channel_id, name, UNIQUE(service_id, channel_id))
playlists       (id, name UNIQUE, created_at)
playlist_items  (id, playlist_id, position, service_id, media_id, title,
                 author, url, thumbnail_url, duration_seconds, added_at)
watch_history   (id, service_id, media_id, title, position_seconds, updated_at,
                 url, author, thumbnail_url, duration_seconds,   -- added in 0.1.21
                 UNIQUE(service_id, media_id))
```

### 5.2 Migrations

`DatabaseManager::ensureSchema()` runs at every start:

- `CREATE TABLE IF NOT EXISTS` for every table.
- For columns added later, it reads `PRAGMA table_info(<table>)` and runs
  `ALTER TABLE … ADD COLUMN` for each missing one. See the `watch_history`
  block.

Never change an existing column; add a new one with a default.
`test_database.cpp` (`historyDetailsRemoveAndClear`) creates an old-format
database and checks the upgrade. Copy that pattern when you add columns.

---

## 6. The UI (Main.qml)

### 6.1 Structure

- `activeView` selects the page. The pages are:

  | `activeView` | Page |
  |---|---|
  | 0 | Feed |
  | 1 | Downloads |
  | 2 | Subscriptions |
  | 3 | Playlists |
  | 4 | Library |
  | 5 | Settings |
  | 6 | Player |

  Pages 0–5 live in a `StackLayout`. The player is a separate item outside
  it, so its `VideoOutput` is never destroyed.
- **Top bar:** service menu, search field, settings button.
- **Bottom bar:** the five main pages.
- **Overlays:** the download banner (above the bottom bar), the toast
  (`showToast(text)`, on `Overlay.overlay`), and dialogs (download, delete
  file, add to playlist, delete playlist, clear history).

### 6.2 Conventions

- **`AccentButton`** is an inline component: a pill-shaped button in the
  service colour (`serviceAccent`).
  - `primary: true` fills it; use that for the main action.
  - `primary: false` outlines it.
  - `glyph` puts a symbol before the label.
- **List models with buttons use a count, not an array:**

  ```qml
  model: runningDownloads.length
  delegate: Item { readonly property var task: runningDownloads[index] || ({}) }
  ```

  An array model rebuilds every delegate whenever the array property
  changes, so taps on a button inside a delegate get lost while the data
  updates.
- **Which media is meant:**
  - `selectedResult` is what the card shows.
  - `loadedMediaId` / `loadedTitle` is what's in the player.
  - `playerBusy` is true while something is loaded and not stopped.
  - `selectedIsLoaded` compares the two. The card, list badges and buttons
    are all derived from these.
- **Seeking:** use `seekTo(ms)`.
  - It clamps to `duration − 500`, records `lastPosition` and `pendingSeek`,
    and ignores garbage positions for 3 s.
  - Use `canSeek` (`duration > 0`), never `mediaPlayer.seekable`.
- **Full screen:** `setPlayerFullScreen(bool)` switches the window between
  `Window.FullScreen` and its previous visibility. Items to hide carry
  `visible: !playerFullScreen`.
- **Ubuntu Touch detection:** `Qt.platform.pluginName === "ubuntumirclient"`.

### 6.3 Checking QML without a phone screen

```bash
adb push ui/Main.qml /tmp/MainCheck.qml
adb shell 'QT_QPA_PLATFORM=offscreen timeout 8 qmlscene /tmp/MainCheck.qml 2>&1 | grep MainCheck.qml'
```

Errors about `foopipeApp` being undefined are expected (there is no C++ side).
Anything else, such as syntax errors or unknown properties, is a real
problem.

---

## 7. Ubuntu Touch challenges and solutions

Each item below cost real debugging time on the device. The short versions
are in [UBUNTU_TOUCH.md](UBUNTU_TOUCH.md).

### 7.1 Confinement (AppArmor) and the click sandbox

| Problem | Solution |
|---|---|
| No audio or video at all ("Video playback will not function") | `foopipe.apparmor` needs the `audio` and `video` policy groups, not only `networking` |
| `yt-dlp` can't be started | A confined app may only execute files from its own package. Bundle yt-dlp and Deno in `bundle/`; CMake installs them |
| Settings never saved | Qt used `~/.local/share/abraham-ny/…`. Only folders named after the click (`foopipe.half-refactored`) are writable, so set the application name to `foopipe.half-refactored` and the organization to empty |
| Downloads fail | `~/Downloads` is not writable. Use `AppDataLocation/Downloads` when `APP_ID` is set |
| New permissions ignored | The AppArmor profile is regenerated only for a **new version**. Bump the version on every install |

### 7.2 media-hub, the phone's player

The `aal` Qt Multimedia plugin forwards to media-hub over D-Bus. It differs
from desktop GStreamer in nine ways:

1. **`hasVideo` never becomes true** (`videoAvailableChanged` is never
   emitted). Don't hide the `VideoOutput` based on it.
2. **The `VideoOutput` must exist, be visible and persist.** media-hub starts
   only after it hands over a GL consumer
   (`Setting GLConsumer instance → Actually calling m_hubPlayerSession->play()`).
   A `Loader` that recreates it leaves a black screen.
3. **Only progressive streams play.** media-hub can't merge separate audio
   and video, so YouTube plays format 18 (360p).
4. **The URL must accept a whole-file request.** URLs from yt-dlp's fast
   `android_vr` client accept only bounded ranges and return **403**. FooPipe
   uses yt-dlp's default clients, which take about 18 s instead of about 7 s.
5. **`seekable` stays false**, because `seekableChanged` is never emitted.
   Reading it in code returns true, but bindings never update. Use
   `duration > 0`.
6. **Seeks less than 250 ms apart are dropped.** While a seek runs,
   `position` reads garbage (for example `-140462611`), and a seek to exactly
   `duration` counts as end of media. FooPipe seeks once on slider release and
   keeps the last plausible position.
7. **A new source produces a false "end of media".** `setMedia()` calls
   `stop()` and `playbackComplete()`, so QML sees `EndOfMedia` for the *old*
   media as soon as the new one is set. Playlist playback took that as a
   natural end and skipped to the next item, so the videos flipped. The
   handler now accepts `EndOfMedia` only near the duration and not within
   3 s of a source change (`sourceChangedAt`).
8. **The last frame stays.** `VideoOutput` keeps showing the old video's
   last frame until the new stream renders. While `awaitingPlayback` is
   set, an opaque cover with the new thumbnail sits on top of it.
9. **Volume and speed are fixed.**
   - `setVolume` is discarded, and `volume` reports 1.0 as `1`, shown as 1 %.
   - The media-hub session reports `MinimumRate` = `MaximumRate` = 1.0, so
     there's no speed control.
   - The session's MPRIS `Volume` property is writable. Per-app volume might
     be possible through D-Bus; it hasn't been tried.

### 7.3 YouTube extraction

- Without a JavaScript runtime, yt-dlp only offers audio for YouTube. With
  **Deno** (`--js-runtimes deno:`) it also gets format 18.
- Deno solves YouTube's JS challenges for every video. Most of that is
  preprocessing the player script, which only changes when YouTube ships a
  new player. yt-dlp can cache the preprocessed player but has it switched
  off; `yt-dlp-plugins/foopipe/…/foopipe_challenge_cache.py` switches it on
  (passed with `--plugin-dirs`), and `YtDlpRunner::pruneChallengeCache` keeps
  the two newest entries (about 5 MB each). N100: Deno from ~7 s to ~2.5 s.
- The `android_vr` client (~4 s, no Deno) now needs a GVS PO token; without
  one its stream URLs answer 403 to every request, bounded ranges included
  (tested 2027-01-02), so the proxy idea from #24 no longer works.
- `--flat-playlist` gives a `thumbnails` list, not `thumbnail`;
  `ParsingUtils::ytDlpThumbnail()` picks one.
- yt-dlp's `protocol` field (`https`, `m3u8_native`, `http_dash_segments`) is
  carried into the stream maps, so the UI can tell what can be downloaded.

### 7.4 Downloading from googlevideo

- One long request gets **cut off** part-way, leaving truncated files. So
  FooPipe uses 10 MB `Range` requests. Fresh format-18 URLs accept open,
  bounded and offset ranges.
- Qt 5's `QNetworkAccessManager` doesn't follow redirects by default. FooPipe
  sets `QNetworkRequest::NoLessSafeRedirectPolicy`.
- SoundCloud often offers **only HLS**. Saving the playlist gave a 13 KB
  `.m4a`. Such formats are now hidden, and the dialog explains why.

### 7.5 Screen, style and input

- **Scale:** Lomiri describes density as `GRID_UNIT_PX` (25 on the Pixel 3a
  XL) but sets no Qt scale factor. `main.cpp` sets
  `QT_SCALE_FACTOR = GRID_UNIT_PX / 8` unless one is already set.
- **Style:** Lomiri forces the **Suru** style, which hides button labels in
  this UI. `main.cpp` sets the `Default` style.
- **Rotation and full screen:** `Window.FullScreen` hides the status bar.
  Rotation is up to Lomiri and the user's rotation lock.

### 7.6 GUI freezes from signal floods

`QNetworkReply::downloadProgress` fires on every read, hundreds of times a
second. Each signal made QML rebuild the download list on the GUI thread.

- **Effects:** the app froze during large downloads, and the rebuilt Cancel
  button lost the tap, so Cancel didn't work.
- **Fix:**
  - `DownloadManager::emitProgress()` limits progress updates to one per
    250 ms; state changes are still sent immediately.
  - Count-based list models keep delegates alive.
- **Rule:** any value that changes faster than ~5 times a second must not be
  a NOTIFY signal that QML lists bind to.

### 7.7 Testing on the device

- **`mirscreencast` freezes the captured app.** When the capture ends, Mir
  marks the window occluded and Qt stops rendering
  (`qt.scenegraph.renderloop: - not exposed, abort`). Sound and position
  continue, but the picture stays still. Use the phone's own screenshots
  (Volume Up + Volume Down) instead.
- **A full-core build freezes the phone's UI.** Use `nice -n 19` and
  `--parallel 2`.
- **No `pkcon` on 24.04.** Install through the `com.lomiri.click` D-Bus
  `Install` method.
- **An app killed from outside Lomiri** can leave a stale card in the app
  switcher. Start the app again from the launcher.
- **adb shell** needs **Settings → About → Developer Mode**, which requires a
  passcode.

---

## 8. Testing

```bash
cmake -S . -B build && cmake --build build --parallel 2
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

| Suite | File | Covers |
|---|---|---|
| `foopipe_tests` | `test_soundcloud_service.cpp` | SoundCloud search and track parsing |
| `youtube_tests` | `test_youtube_service.cpp` | yt-dlp search and media JSON, formats, thumbnails |
| `peertube_tests` | `test_peertube_service.cpp` | PeerTube search and video |
| `bandcamp_tests` | `test_bandcamp_service.cpp` | Bandcamp album parsing |
| `mediaccc_tests` | `test_mediaccc_service.cpp` | media.ccc.de search and event |
| `playback_download_tests` | `test_playback_download.cpp` | PlaybackEngine state, DownloadManager queue/pause/resume/cancel |
| `database_tests` | `test_database.cpp` | Settings, search and watch history, subscriptions, playlist items (add/duplicate/move/remove/delete), history migration and clearing, app integration with a local test server |

Fixtures in `tests/fixtures/` are recorded JSON, so the suites need no
network. Things the tests can't cover, and which must be checked on the
phone:

- media-hub playback, seeking and end of media,
- real downloads from googlevideo,
- the look and touch behaviour of the UI.

---

## 9. Manual: step-by-step guides

### 9.1 Desktop build

```bash
sudo apt install cmake g++ qtbase5-dev qtdeclarative5-dev qtquickcontrols2-5-dev \
  qtmultimedia5-dev libqt5sql5-sqlite qml-module-qtmultimedia yt-dlp
cmake -S . -B build && cmake --build build --parallel
./build/FooPipe
```

On desktop, yt-dlp from `PATH` is used if `bundle/` is empty.

### 9.2 Build and install on the phone

1. **Prepare the bundle once.** Put the aarch64 yt-dlp and Deno into
   `bundle/`; the commands are in [UBUNTU_TOUCH.md §3](UBUNTU_TOUCH.md).
2. **Create the container once.** Make the Libertine `noble` container and
   install the build packages ([UBUNTU_TOUCH.md §4](UBUNTU_TOUCH.md)).
3. **Bump the version** in all five places ([§9.3](#93-release-checklist)).
4. **Copy the sources** into the container's home:

   ```bash
   U=/home/phablet/.local/share/libertine-container/user-data/noble/foopipe-src
   tar -cf - app ui core models services tests CMakeLists.txt qml.qrc manifest.json \
     foopipe.desktop foopipe.apparmor assets bundle | adb shell "mkdir -p $U && tar -xf - -C $U"
   ```

5. **Build, test and stage** inside the container:

   ```bash
   adb shell 'export XDG_RUNTIME_DIR=/run/user/32011; nice -n 19 libertine-launch -i noble /bin/bash -c "
     cd ~/foopipe-src && cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/ &&
     nice -n 19 cmake --build build --parallel 2 &&
     QT_QPA_PLATFORM=offscreen ctest --test-dir build &&
     rm -rf /tmp/foopipe-stage && DESTDIR=/tmp/foopipe-stage cmake --install build"'
   ```

6. **Pack and install** on the phone:

   ```bash
   adb shell 'sed -i "s/@CLICK_ARCH@/arm64/" /tmp/foopipe-stage/manifest.json &&
     cd ~ && nice -n 19 click build --no-validate /tmp/foopipe-stage &&
     busctl --system --timeout=240 call com.lomiri.click /com/lomiri/click \
       com.lomiri.click Install s /home/phablet/foopipe.half-refactored_<version>_arm64.click'
   ```

7. **Check** that the launcher shows *FooPipe <version>*. Close the old
   instance before you open the new one.

Packing about 180 MB at low priority takes a few minutes; that is normal.

### 9.3 Release checklist

- [ ] Version bumped in `manifest.json`, `foopipe.desktop` (`Name=FooPipe x.y.z`),
      `CMakeLists.txt` (`project(FooPipe VERSION …)`), `app/main.cpp` and
      `app/Application.cpp` (`m_version`).
- [ ] Version mentions in `UBUNTU_TOUCH.md` and the user guide updated.
- [ ] `ctest` passes; the offscreen QML check is clean.
- [ ] Installed and tried on the phone: play, seek, download, the feature
      itself.
- [ ] `CHANGELOG.md` entry.
- [ ] No `bundle/`, `.click` or `.db` files staged in git.
- [ ] To publish: push a tag `v<version>`. CI builds the clicks (with yt-dlp
      and Deno downloaded and verified) and creates the GitHub release.

### 9.4 Adding a service

1. Add `services/<name>/<Name>Service.h/.cpp`, implementing
   `ServiceInterface` (`serviceId`, `parseSearch`, media parsing).
2. Register it in `FooPipeApplication` (`m_serviceRegistry.registerService`).
   Route it in `search()`, `extractVideo()` and `serviceSearchUrl()`.
3. Record a search and a media response into `tests/fixtures/`, and add a
   test suite plus an `add_test` in `CMakeLists.txt`.
4. Add an accent colour in `serviceAccent` / `serviceAccentSoft` (QML), and
   its default feed query in `defaultFeedQuery()`.
5. Check on the phone that its streams are **progressive** and accept
   whole-file requests ([§7.2](#72-media-hub-the-phones-player)).

### 9.5 Adding a database column

1. Add it to the `addedColumns` list (or the equivalent block) in
   `ensureSchema()`, with a default.
2. Read and write it in the relevant `DatabaseManager` methods.
3. Extend the migration test with an old-format database.

### 9.6 Adding a C++ call for QML

1. Declare a `Q_INVOKABLE` method, or a `Q_PROPERTY` with NOTIFY, in
   `Application.h`.
2. If it's slow, run it on a worker thread, return the result queued, and
   guard it with a request id.
3. Emit a NOTIFY signal only when the data really changed, and never at
   network-read frequency.
4. In QML, prefer count-based models for lists that contain buttons.

### 9.7 Debugging

```bash
adb shell journalctl --user -f SYSLOG_IDENTIFIER=aa-exec        # app output
adb shell journalctl -f SYSLOG_IDENTIFIER=media-hub-server      # stream errors, 403s
adb shell dmesg | grep 'DENIED.*foopipe'                           # sandbox denials
adb shell 'journalctl --no-pager --since -10min | grep -i foopipe' # lifecycle (start/stop)
```

Inspect media-hub sessions (`CanSeek`, `PlaybackRate`, `Volume`):

```bash
busctl --user tree com.lomiri.MediaHub.Service
busctl --user introspect com.lomiri.MediaHub.Service \
  /com/lomiri/MediaHub/Service/sessions/<N> org.mpris.MediaPlayer2.Player
```

A healthy playback in the app log:

```
setMedia() media: QUrl("https://…googlevideo.com/videoplayback?…itag=18…")
** Setting GLConsumer instance: …HybrisVideoSink
Actually calling m_hubPlayerSession->play()
PlaybackStatus changed to: "playing"
```

---

## 10. Known limitations and ideas

| Limitation | Why | Possible way forward |
|---|---|---|
| 360p only | media-hub plays only progressive streams | Bundle **mpv**/libmpv as a second backend (as GasTube does); it merges DASH and supports speed |
| 6–16 s to start a YouTube video | yt-dlp start (~2 s), watch page and API (~2 s), Deno (~2.5 s with the player cache) | Prefetch on selection (#54) hides most of it; `android_vr` needs a PO token now |
| No speed control | media-hub rate fixed at 1.0 | mpv backend |
| No volume slider | `setVolume` ignored by the aal plugin | Try the session's MPRIS `Volume` over D-Bus |
| Downloads only inside the app | Sandbox | Export through **Content Hub** |
| HLS-only formats can't be downloaded | One-file downloader | Segment downloader + remux, or yt-dlp download with ffmpeg |
| Subscriptions can't be added from the UI | Not implemented | Add from the selection card (channel id is in the result) |
| Background playback, download quality, mobile-data confirm | Settings saved but unused | Wire them up, or remove them |
| No "continue where you left off" | Position is saved but not used | Seek to `positionSeconds` after playback starts from history |
| Stream info line shows the first listed stream (e.g. 256x144) | Display only | Show the stream actually chosen |

---

## 11. Other documents

| File | Contents |
|---|---|
| [USER_GUIDE.md](USER_GUIDE.md) | How to use the app |
| [UBUNTU_TOUCH.md](UBUNTU_TOUCH.md) | Phone build, install and troubleshooting reference |
| [ARCHITECTURE.md](ARCHITECTURE.md), [INITIAL_ARCHITECTURE.md](history/INITIAL_ARCHITECTURE.md) | Original design notes |
| [BUILDING.md](BUILDING.md), [INSTALLATION.md](INSTALLATION.md) | Original build and install notes |
| [SERVICE_RESEARCH.md](history/SERVICE_RESEARCH.md), [RESEARCH.md](history/RESEARCH.md) | Research on the services and NewPipe |
| [DEPENDENCIES.md](DEPENDENCIES.md), [LICENSING.md](LICENSING.md), [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) | Dependencies and licences |
| [CHANGELOG.md](../CHANGELOG.md), [TODO.md](ROADMAP.md), [CONTRIBUTING.md](../CONTRIBUTING.md) | Project housekeeping |
