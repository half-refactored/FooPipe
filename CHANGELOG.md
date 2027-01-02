# Changelog

## Unreleased

- **YouTube subscriptions keep working when YouTube's feed server fails:**
  it answered a mobile network with "503 Service Unavailable" for every
  channel. FooPipe then reads the channel's video list with yt-dlp; videos
  found that way show no date on the first update, later ones count as new
  from the moment they appear.
- **Subscribe to SoundCloud and Bandcamp artists:** all five services can
  now be followed. SoundCloud uses the artist's public RSS feed, Bandcamp
  its app API (discography with release dates).
- **Bandcamp works again:** Bandcamp's web pages show scripts a bot check,
  so search returned nothing and albums didn't play. Search, playback and
  subscriptions now use Bandcamp's app API. Search also lists artists and
  labels (Play starts their newest release), with cover pictures. Albums play all their tracks in
  order ("Track 3 of 16" with « » on the player page); autoplay continues
  after the last one.
- **Subscribe from the player also for history and links:** videos started
  from the watch history or a link had no channel, so the player's
  Subscribe button stayed hidden. The channel now comes from the
  extraction (YouTube, Bandcamp).
- **Selection stays with its list:** a video selected in the feed no longer
  shows its sheet on the Subscriptions page (and the other way round), also
  after a visit to the player or Library in between.
- **YouTube starts faster:** yt-dlp keeps YouTube's preprocessed player
  between videos (a small bundled yt-dlp plugin switches on its cache;
  FooPipe keeps the two newest, about 5 MB each). Extraction on the N100
  from about 11 s to about 6.5 s; tablet, Play to picture from about 50 s to
  16 s, and at once when the video was selected a moment earlier (#24).
- Audio-only playback shows the thumbnail instead of the previous video's
  last frame (#41).
- **Faster start:** a video selected for 1.5 s already has its stream
  fetched in the background, so Play starts right away (tablet: 9 s instead
  of about 50 s) (#54).
- **Keyboard:** Space/K play and pause, ←/→ (J/L) seek 10 s, F full screen,
  Esc goes back, / or Ctrl+F searches, Ctrl+1…6 switch pages; cards react
  to the mouse pointer (#22).
- **Links from other apps:** YouTube and media.ccc.de links open in FooPipe
  and start playing (#57).
- Guides moved to `docs/`, older notes to `docs/history/` (#13).

## 0.2.2

- Without internet, the feed, the player and subscriptions say "No internet
  connection. Check Wi-Fi or mobile data…" instead of a long technical
  error from yt-dlp; other errors are shortened to one readable line.
- CI retries downloads in the click build.
- No more crash when the phone's media service (media-hub) restarts while
  FooPipe runs: the player stops using the dead session and asks to reopen
  FooPipe (#82).
- Tested on the OnePlus Nord N100 (media-hub killed during playback) and
  the Lenovo Tab M10.

## 0.2.1

- **Resume where you left off:** a half-watched video continues at its
  saved position, from the Library or the feed (#10).
- Download dialog: **Download** is only active once formats are loaded and
  a downloadable one exists; the previous video's formats are no longer
  offered (#50).
- Playlist dialog: the name field is at the top and the dialog moves up
  while typing, so the keyboard can't cover **Create**; Enter creates (#44).
- Changing the service clears the old results right away instead of
  drawing "Loading…" over them (#46).
- YouTube Music is hidden until it has a live feed (#12).
- Settings only show what works: Background playback, the download-quality
  box, *Confirm downloads on mobile data* and *Service at start* are gone
  (#8).
- CI loads the UI offscreen and fails on QML errors; actions moved off
  Node 20 (#14).
- Tested on the Lenovo Tab M10 in landscape: resume, the playlist dialog
  with the on-screen keyboard and Enter.

## 0.2.0 – new design, monitors, subscriptions

- **New design for every screen size** (docs/UI_DESIGN.md): phone upright,
  phone on its side (navigation rail, video left and controls right),
  tablet upright (card grid), tablet on its side (grid plus a panel for the
  selected video) and computer monitors (wide navigation, up to six
  columns). Calmer look: flat cards, round icon buttons, consistent
  spacing; no more cut-off buttons. Phones on their side used to get the
  tablet layout with the bottom bar off screen.
- **Mini player** above the navigation while something plays on another
  page; autoplay no longer pulls the player to the front.
- **Up next** list in the player; « / » for previous/next.
- **Subscriptions** (docs/SUBSCRIPTIONS.md): follow YouTube channels,
  PeerTube channels and media.ccc.de conferences. The Subscriptions page
  shows their latest videos with NEW badges, filters by channel, and the
  navigation shows how many are new.
- **Monitors:** FooPipe follows the system's display scaling (e.g. 200 % on
  UHD); Settings › Appearance › Interface size adds 125–200 %.
- The info line also recognises older media.ccc talks served from a mirror.
- When nothing starts although this device has played videos before, or not
  even the sound starts, FooPipe says that the sound service has
  probably stopped and that a restart helps, instead of blaming the video.
  (Seen on a Pixel 3a XL after PulseAudio crashed: media-hub kept using the
  dead instance and no app could play anything.)
- Tested on the Pixel 3a XL, OnePlus Nord N100 and Lenovo Tab M10, each in
  portrait and landscape, and in desktop previews from notebook to UHD.

## 0.1.31 – ready for the OpenStore

- The click now targets Ubuntu Touch 24.04 (`ubuntu-touch-24.04-1.x`,
  AppArmor policy 2404.1) instead of 20.04, so the OpenStore will only offer
  it to devices it runs on (#25).
- `clickable review` – the same checks the OpenStore runs – passes and now
  runs on every build (#29).
- New [PRIVACY.md](PRIVACY.md): FooPipe collects nothing, talks directly to
  the services, and keeps history, playlists and downloads on the device.
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists the bundled yt-dlp
  and Deno and everything inside them. The license and privacy notes are
  included in the click under `licenses/` (#30).
- Tested on the Pixel 3a XL (24.04-1.x stable) and OnePlus Nord N100
  (24.04-2.x daily): media.ccc in HD/SD through mirrors, YouTube, app runs
  confined under the new profile.

## 0.1.30

- **media.ccc talks start reliably again.** Their CDN sends every request
  to a random mirror, and when that mirror was down the video didn't start.
  FooPipe now checks the mirror first and asks for another one if needed
  ("Finding a working mirror…") (#58).
- The info line under the seek bar describes the stream that is actually
  playing (resolution, codecs, or "Audio only") instead of the first one in
  the list (#9).
- Phones: no more cut-off buttons. On the selection card **Play** takes the
  whole first row, Download and Playlist share the second; the "Play audio
  only" offer stacks its buttons and uses a neutral text (#45).
- New screenshots in the README and user guide.

## 0.1.29

- After an automatic retry the status line returns to "Player ready"
  instead of still saying "trying again" (#59).
- **Tablets:** tested on the Lenovo Tab M10 (TB-X605). Video works from
  Ubuntu Touch system build 708 on; older builds of that tablet can't play
  video at all (#48) – use *Audio only* there. The phone layout is used on
  tablets until the tablet layout (0.3.0).
- Tested on three devices: Pixel 3a XL, OnePlus Nord N100, Lenovo Tab M10.
- For developers: remote device testing over adb (`docs/DEVICE_TESTING.md`,
  `scripts/devices/`).

## 0.1.28

- Playlists: **Next** no longer gets stuck at 0:00. When a new stream
  doesn't start (media-hub sometimes drops it), FooPipe reloads it once
  and otherwise says so instead of looking frozen (#43, #49).
- When a video doesn't start, the player offers **Play audio only** and
  **Always audio only**. New setting: Settings › Player › *Audio only
  (no video)* – for devices that can't play video, such as the Lenovo
  Tab M10 on Ubuntu Touch 24.04 (#48).
- YouTube audio now picks the better-quality stream (bitrates with
  decimals were read as 0).

## 0.1.27

- media.ccc talks now really play as video with sound. 0.1.26 still
  played the MP3: playback goes through yt-dlp, which reports the sound
  of media.ccc's video files as unknown, and that was read as "silent".
  The video quality setting now takes effect for media.ccc too.

## 0.1.26

- media.ccc talks play as video with sound instead of only the MP3: audio
  and video files are told apart, MP4 is preferred over WebM.
- Settings → Player → Video quality: Best available, up to 1080p, 720p
  (default) or 480p, or Lowest (data saver).
- Groundwork for tablets: named size classes (compact, medium, expanded);
  the phone layout is unchanged.
- Developer tools: branch model, `scripts/setup-dev-env.sh`,
  `scripts/install-on-phone.sh`, roadmap with milestones.

## 0.1.25

- UPipe is now FooPipe: new app ID `foopipe.half-refactored`, name and
  icon. FooPipe installs as a new app next to UPipe; history, playlists and
  downloads from UPipe are not carried over.
- Based on UPipe 0.1.24 by Abraham (MIT).

## 0.1.24

- Autoplay now really starts the next item: media-hub stops the player at
  the end before reporting it, which reset the position the end check used.
- Autoplay is a switch with "Up next" in the player; player and Downloads
  rows no longer cut off their labels on phones.
- Screenshots in the README and user guide; install section pointing to
  the release.

## 0.1.23

- Autoplay works: at the end of a video the next playlist item or feed
  result plays, with "Up next" shown. Switch it in the player (↻ Autoplay)
  or in Settings; on by default.
- 42 little messages, shown at random while waiting.
- Player: title on up to two lines; Playlist, Download and Autoplay in their
  own row; controls no longer cut off on phones.
- Release clicks built by CI now bundle yt-dlp and Deno (checksum-verified).

## 0.1.22

- "More results" at the end of the feed loads the next page (all services).
- "+ Playlist" in the player.
- Tapping another playlist item no longer flips between videos:
  media-hub's false "end of media" on a source change is ignored, and the
  old video's last frame is covered by the new one's thumbnail while it
  loads.

## 0.1.6 – 0.1.21 (Ubuntu Touch)

- Playback on Ubuntu Touch through media-hub: AppArmor audio/video groups,
  bundled yt-dlp + Deno, YouTube format 18, persistent VideoOutput, screen
  scaling and Default style.
- Seeking that works with the aal plugin; Stop resets to 0:00; volume hint
  instead of a non-working slider.
- Request ids so a slow earlier load never starts the wrong video; Stop
  cancels loading.
- Downloads: ranged 10 MB chunks, redirects, states with errors, pause,
  resume, retry, cancel; HLS/DASH formats hidden; saved files can be played
  and deleted; banner and messages; mixed formats listed first.
- Fixed freezes and lost Cancel taps caused by per-read progress signals.
- Selection card showing the chosen video, its length or play time and
  download state; "now playing" markers; full-screen player.
- Playlists: add from the card, create, play all or from an item, previous/
  next, automatic next item, reorder, remove, delete.
- History: play again from the watch history, remove entries, clear watch
  or search history; history stores URL, author, thumbnail and duration.
- User guide, developer guide and Ubuntu Touch reference.

## 0.1.0

- Initial project skeleton
- CMake desktop build configuration
- Qt QML application shell
- service abstraction placeholder
- initial architecture and research documentation
- build and packaging notes for desktop and Ubuntu Touch
