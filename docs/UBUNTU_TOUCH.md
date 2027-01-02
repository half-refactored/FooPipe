# FooPipe on Ubuntu Touch — build, install and troubleshooting

This guide covers what it takes to make FooPipe actually play media on an
Ubuntu Touch phone. Everything here was worked out and verified on a real
device:

| | |
|---|---|
| Device | Google **Pixel 3a XL** (`bonito`), arm64 |
| OS | Ubuntu Touch 24.04 (Lomiri, Qt 5.15, media-hub) |
| Screen | 1080 × 2160, `GRID_UNIT_PX=25` (scale factor 3.125) |
| Result | YouTube search, thumbnails, 360p video playback with sound, seeking and downloads working in FooPipe 0.1.24 |

Other devices should behave the same way, except for the grid unit (screen
scale) and the speed numbers below.

---

## 1. Why the plain build does not work on a phone

A click app runs confined by AppArmor. Several things that work on desktop
Linux fail silently on the phone:

| Symptom | Cause | Fix in FooPipe |
|---|---|---|
| No sound or video at all; log says *"Video playback will not function"* | `foopipe.apparmor` only requested `networking`, so media-hub refused the app | Add the `audio` and `video` policy groups |
| YouTube / SoundCloud search fails: *"Could not start yt-dlp"* | `yt-dlp` is not on the phone, and a confined app may only execute files inside its own click package | Bundle yt-dlp (and Deno) in the package, see §3 |
| Settings, history and subscriptions are never saved | Organization name `abraham-ny` made Qt write to `~/.local/share/abraham-ny/…`; only folders named after the click package are writable | Application name `foopipe.half-refactored`, no organization (`app/main.cpp`) |
| Downloads fail | `~/Downloads` is not writable from the sandbox | Confined builds save to `~/.local/share/foopipe.half-refactored/Downloads` |
| UI is tiny, buttons have no labels, cards overlap | Lomiri forces the **Suru** Quick Controls style and does not set a Qt scale factor; the QML uses plain pixel sizes | Set `QT_SCALE_FACTOR = GRID_UNIT_PX / 8` and use the `Default` style (`app/main.cpp`) |
| Search results show letters instead of thumbnails | `yt-dlp --flat-playlist` returns a `thumbnails` list, not `thumbnail` | `foopipe::parse::ytDlpThumbnail()` |

## 2. Video playback pitfalls (media-hub)

Qt Multimedia on Ubuntu Touch goes through the `aal` plugin to the
**media-hub** service. It behaves differently from desktop GStreamer:

1. **`MediaPlayer.hasVideo` never becomes true.** The aal plugin never emits
   `videoAvailableChanged`. Do not hide the `VideoOutput` based on `hasVideo`;
   otherwise you hear sound and see only the thumbnail.
2. **The `VideoOutput` must exist and stay visible.** media-hub only really
   starts playing after a visible `VideoOutput` hands it a GL consumer
   (`Setting GLConsumer instance` → `Actually calling m_hubPlayerSession->play()`
   in the log). Re-creating the `VideoOutput` for every video (e.g. with a
   `Loader`) leaves the player waiting on a black screen.
3. **Only progressive streams play.** media-hub cannot merge separate audio
   and video streams. For YouTube that means format **18** (360p MP4 with
   audio). Higher qualities are DASH-only.
4. **The stream URL must accept a plain whole-file request.** GStreamer's
   `souphttpsrc` requests the whole file (open-ended range). URLs from
   yt-dlp's fast `android_vr` client only answer bounded ranges and return
   **HTTP 403** in media-hub, so FooPipe uses yt-dlp's default clients.

5. **`MediaPlayer.seekable` stays false.** The plugin can always seek but
   never emits `seekableChanged`, so anything bound to `seekable` keeps its
   initial `false`. FooPipe enables seeking once `duration > 0`.
6. **Seek requests less than 250 ms apart are dropped**, and while a seek runs
   `position` briefly reads garbage (e.g. `-140462611`). Seek relative to the
   last plausible position, and seek once when the slider is released, not
   on every move. A seek to exactly `duration` is treated as end of media.
7. **Per-player volume does nothing.** The plugin's `setVolume` discards the
   value and its `volume` reports 1.0 as `1` (shown as 1 %). Use the phone's
   volume keys.
8. **Setting a new source reports "end of media" for the old one.** The
   plugin calls `stop()` and `playbackComplete()` inside `setMedia()`. Only
   accept `EndOfMedia` near the duration and not right after a source
   change, otherwise playlists skip ahead. The `VideoOutput` also keeps the
   old last frame until the new stream renders; cover it while loading.

## 3. Bundled extractor (yt-dlp + Deno)

Without a JavaScript runtime, yt-dlp only gets audio-only YouTube streams.
With [Deno](https://deno.com) it also gets format 18.

Put the official builds into `bundle/` (gitignored) before building:

```bash
mkdir -p bundle && cd bundle
B=https://github.com/yt-dlp/yt-dlp/releases/latest/download
curl -LO $B/yt-dlp_linux_aarch64.zip -LO $B/SHA2-256SUMS
grep ' yt-dlp_linux_aarch64.zip$' SHA2-256SUMS | sha256sum -c -
unzip -q yt-dlp_linux_aarch64.zip -d yt-dlp && mv yt-dlp/yt-dlp_linux_aarch64 yt-dlp/yt-dlp

D=https://github.com/denoland/deno/releases/latest/download
curl -LO $D/deno-aarch64-unknown-linux-gnu.zip -LO $D/deno-aarch64-unknown-linux-gnu.zip.sha256sum
sha256sum -c deno-aarch64-unknown-linux-gnu.zip.sha256sum
unzip -q deno-aarch64-unknown-linux-gnu.zip && chmod +x deno
rm -f *.zip *.sha256sum SHA2-256SUMS
```

CMake installs `bundle/yt-dlp/` and `bundle/deno` into the click when they
exist. `core/extraction/YtDlpRunner` prefers the bundled copies and keeps the
yt-dlp and Deno caches in `~/.cache/foopipe.half-refactored`. The click grows to about
80 MB compressed (about 180 MB installed).

**Speed:** FooPipe's bundled yt-dlp plugin (`yt-dlp-plugins/`) keeps YouTube's
preprocessed player between videos, so Deno needs about 2.5 s instead of
about 7 s; a YouTube extraction takes about 6.5 s on the OnePlus Nord N100.
A video selected for 1.5 s is fetched in the background, so Play often
starts at once. The faster `android_vr` client now needs a PO token and
is not an option.

## 4. Building on the phone itself

If no Clickable / Docker setup is available, the phone can build natively in
a Libertine container (Ubuntu 24.04 arm64):

```bash
# on the phone (adb shell), once:
export XDG_RUNTIME_DIR=/run/user/32011
libertine-container-manager create -i noble -t chroot   # if it does not exist yet
for p in build-essential cmake qtbase5-dev qtdeclarative5-dev \
         qtquickcontrols2-5-dev libqt5sql5-sqlite; do
  libertine-container-manager install-package -i noble -p $p   # one package per call
done
```

The container's home is
`~/.local/share/libertine-container/user-data/noble`. Copy the source there,
then:

```bash
libertine-launch -i noble /bin/bash -c '
  cd ~/foopipe-src &&
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/ &&
  nice -n 19 cmake --build build --parallel 2 &&
  QT_QPA_PLATFORM=offscreen ctest --test-dir build &&
  DESTDIR=/tmp/foopipe-stage cmake --install build'
sed -i 's/@CLICK_ARCH@/arm64/' /tmp/foopipe-stage/manifest.json
nice -n 19 click build --no-validate /tmp/foopipe-stage
```

**Use `nice -n 19` and at most 2 parallel jobs.** A full-core build makes the
Pixel 3a XL's UI freeze while it runs.

## 5. Installing without root

Ubuntu Touch 24.04 has no `pkcon`. Install through the click service:

```bash
busctl --system call com.lomiri.click /com/lomiri/click \
  com.lomiri.click Install s /home/phablet/foopipe.half-refactored_0.2.2_arm64.click
```

- **Bump the version for every install** (`manifest.json`, `foopipe.desktop`
  `Name=`, `CMakeLists.txt`, `app/main.cpp`, `app/Application.cpp`). The
  AppArmor profile is only regenerated for a new version, and the launcher
  name shows which build is installed.
- Close the running app first. An app killed from outside Lomiri can leave a
  stale card in the app switcher; start it again from the launcher.

## 6. Debugging on the device

Enable **Settings → About → Developer Mode** (needs a passcode). USB
tethering alone gives no shell access.

```bash
# app output (confined apps log through aa-exec)
adb shell journalctl --user -f SYSLOG_IDENTIFIER=aa-exec
# media-hub (stream errors such as HTTP 403 show up here)
adb shell journalctl -f SYSLOG_IDENTIFIER=media-hub-server
# sandbox denials
adb shell dmesg | grep 'DENIED.*foopipe'
# screenshot (raw 1080x2160 RGBA on the Pixel 3a XL) -- see the warning below
adb shell mirscreencast -m /run/user/32011/mir_socket_trusted -n 1 -f /tmp/shot.rgba
```

> **`mirscreencast` freezes the app you capture.** When the capture
> ends, Mir tells the app its window is hidden, and Qt stops drawing it
> (`qt.scenegraph.renderloop: - not exposed, abort`). Sound, controls and
> the video position carry on, but the picture stays still until the app is
> shown again. Prefer the phone's own screenshot (Volume Up + Volume Down);
> it does not affect the app. Seen on the Pixel 3a XL with Ubuntu Touch 24.04.

A healthy playback looks like this in the app log:

```
setMedia() media: QUrl("https://…googlevideo.com/videoplayback?…itag=18…")
** Setting GLConsumer instance: …HybrisVideoSink
Actually calling m_hubPlayerSession->play()
AalVideoRendererControl::onVideoDimensionChanged QSize(640, 368)
PlaybackStatus changed to: "playing"
```

## 7. Known limitations

- YouTube video is limited to 360p (format 18); see §2.3.
- Opening a video takes about 18 s on a Pixel 3a XL; see §3.
- The player's stream info line describes the first listed video stream
  (e.g. 256x144), not the progressive stream actually playing (640x360).
- YouTube Music has no live feed yet.
- Downloads stay inside the app's folder; exporting them through Content Hub
  is not implemented.
- Formats only offered as HLS/DASH playlists (often all SoundCloud formats)
  cannot be downloaded; the dialog says so. Single-file formats are fetched
  in 10 MB ranges, because YouTube cuts off one long request.
- No volume slider on Ubuntu Touch (see §2.7).
- No playback speed control: media-hub reports `MinimumRate` and
  `MaximumRate` of 1.0 on its player sessions, so only normal speed is
  possible. Faster/slower playback would need a different player backend
  (for example a bundled mpv, as GasTube does).
- Report download progress at most a few times a second. One update per
  network read made the GUI thread rebuild the download list hundreds of
  times a second; the app froze during downloads and taps on Cancel were
  lost.
