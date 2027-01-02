# FooPipe user guide

FooPipe lets you search, watch, download and collect videos and music from
YouTube, SoundCloud, PeerTube, Bandcamp and media.ccc.de on your Ubuntu
Touch phone. It needs no Google account, shows no ads and keeps everything
it remembers (history, playlists, downloads) on your phone.

This guide was written for FooPipe 0.2.2 on a Pixel 3a XL with Ubuntu Touch
24.04. FooPipe adapts to the screen:

- **Phone upright:** list of results, navigation at the bottom.
- **Phone on its side:** two columns, navigation on the left, the player
  with the video on the left and the controls on the right.
- **Tablet:** a grid of large pictures; on its side the selected video
  opens in a panel on the right.
- **Computer monitor:** a wider navigation with labels and up to six
  columns. FooPipe follows the system's display scaling.

<p align="center">
  <img src="screenshots/feed.png" width="200" alt="Feed">
  <img src="screenshots/player.png" width="200" alt="Player">
  <img src="screenshots/playlist.png" width="200" alt="Playlist">
</p>

**Quick start**

1. Open **FooPipe** from the app drawer. The feed shows what's trending.
2. Tap a video. A card at the bottom shows its title and length.
3. Tap **▶ Play**. The stream takes about 15–20 seconds to start.

---

## Contents

1. [Finding something to watch](#1-finding-something-to-watch)
2. [Watching](#2-watching)
3. [Downloading](#3-downloading)
4. [Playlists](#4-playlists)
5. [Subscriptions](#5-subscriptions)
6. [History](#6-history)
7. [Settings](#7-settings)
8. [Good to know](#8-good-to-know)
9. [When something goes wrong](#9-when-something-goes-wrong)

---

## 1. Finding something to watch

### The feed

FooPipe opens on the **Feed** page. At the top you choose the **service**
(YouTube, SoundCloud, PeerTube, Bandcamp, media.ccc.de). The colour of the
app follows the service: red for YouTube, orange for SoundCloud, and so on.

Type in the search field and tap **Go**. Without a search, the feed shows
what's trending or new on that service. Earlier searches are offered as
suggestions while you type.

Each result shows its thumbnail, its title (up to two lines), the channel or
artist, and its length on the thumbnail.

At the end of the list, tap **More results** to load the next page. The new
results are added below the ones you already have. When the service has
nothing more, the button says **No more results**.

### Links from other apps

Tap a YouTube or media.ccc.de link in another app (browser, messenger,
notes) and Ubuntu Touch offers to open it in FooPipe; the video starts
right away. This works when FooPipe isn't running yet; if it is, close it
first.

### Choosing a video

<img src="screenshots/selected.png" width="200" align="right" alt="Selected talk with its card: Play, Download, Playlist">

Tap a result to select it. The selected result gets a thick coloured border,
and a **card** appears at the bottom of the screen with:

- the thumbnail, title and channel,
- its length, or, if it's the one playing, the current time
  (for example *▶ Playing 1:23 / 12:09*),
- whether it has been downloaded or is downloading,
- the buttons **▶ Play**, **↓ Download** and **+ Playlist**.

On phones **▶ Play** takes the whole first row and the other two share the
second; on tablets and wide windows all three sit in one row.

So you always see which video a button acts on.

If something else is already playing, the card says so in a
*Now playing: …* line, and its Play button reads **Play this instead**. Tap
**Player ›** in that line to go back to what's playing. The video in the
player is also marked **▶ NOW PLAYING** (or **❚❚ PAUSED**) in the list.

---

## 2. Watching

Tap **▶ Play** on the card. The player opens and shows *Fetching the
stream…* with the new video's title and thumbnail over the video area, so
the previous video is out of sight until the new one starts. That usually
takes **15–20 seconds** on a Pixel 3a XL, because the phone has to work out
the real video address first. If you choose another video while one is loading, FooPipe forgets the
first one and plays the one you chose last.

### Player controls

| Control | What it does |
|---|---|
| **▶ Play / ❚❚ Pause** | Starts or pauses playback. |
| **−10s / +10s** | Jumps 10 seconds back or forward. |
| **■ Stop** | Stops playback and goes back to 0:00. Also cancels a video that is still loading. |
| Slider | Drag and let go to jump to that point. |
| **« / »** | Previous item (in a playlist) / next item: the next playlist item or feed result. |
| **⛶ Full screen** (top right of the video) | Hides everything except the video, including the phone's status bar. |
| **‹** (top left of the video) | Back to the feed. Playback continues; the **mini player** above the navigation shows what plays, with a pause button. Tap it to return. |
| **♥ Subscribe** | Follows the channel (see [Subscriptions](#5-subscriptions)). |
| **+ Playlist** | Adds what's playing to a playlist (see [Playlists](#4-playlists)). |
| **↓ Download** | Downloads what's playing (see [Downloading](#3-downloading)). |
| **Autoplay** switch | Whether the next video starts by itself when one ends (see below). |

**Volume:** use the phone's volume buttons. Ubuntu Touch doesn't let apps
set their own volume, so FooPipe has no volume slider.

While you wait, FooPipe shows a little joke every few seconds. There are 42
of them, in random order.

### Autoplay

With **Autoplay on**, when a video ends FooPipe plays the next one by itself:

- in a playlist, the next item;
- otherwise, the next result in the feed list.

The **Up next** list below the player shows what will play; tap an entry
to play it right away. When autoplay starts the next video while you are on
another page, you stay there – the mini player shows the new video. Tap the switch (or its text) to turn autoplay off; playback then
stops at the end of each video. The same switch is in Settings as **Autoplay next item**. Autoplay is
on until you turn it off.

### Full screen

Tap **Full screen** in the corner of the video. To control playback, tap the
video: the time, **−10s**, **Play/Pause** and **+10s** appear at the bottom
for four seconds. Tap **✕ Exit full screen** in the corner to leave.
Whether the picture turns sideways depends on your phone's rotation lock.

---

## 3. Downloading

1. Select a video and tap **↓ Download** (on the card or in the player).
2. Pick a **format**. They're listed in this order:
   - **Mixed video + audio**: a normal video file. This is what you want
     most of the time.
   - **Audio only**: just the sound, smaller. Good for music.
   - **Video only (no audio)**: a picture without sound.
3. Change the file name if you like, and tap **Download**.

A message confirms the start, and a bar above the bottom buttons shows the
progress. Tap that bar to open the **Downloads** page. When the download is
done you see **✓ Saved**; if it fails you see **⚠ Download failed** with the
reason. The video's card then shows **✓ Downloaded** and its button changes
to **✓ Saved**.

### The Downloads page

<img src="screenshots/downloads.png" width="200" align="right" alt="Downloads page">

- **Running downloads** show their progress with **Pause**, **Resume**,
  **Retry** (after a failure) and **Cancel**. Cancel removes the half-done
  file and confirms with *✕ Download cancelled*.
- **Saved files** lists everything you've downloaded, newest first. Tap
  **▶ Play** to watch a file without internet, or **Delete** to remove it
  (FooPipe asks first).

Downloads are stored in FooPipe's own folder on the phone
(`~/.local/share/foopipe.half-refactored/Downloads`). Other apps can't see them yet.

Some formats can't be downloaded as one file. This affects many SoundCloud
tracks. The download dialog tells you when that's the case.

---

## 4. Playlists

### Adding a video

Select a video and tap **+ Playlist** on its card, or tap **+ Playlist** at
the top of the player while it plays. A list of your playlists opens:

- tap a playlist to add the video to it, or
- type a name at the bottom and tap **+ Create** to make a new playlist with
  the video in it.

If the video is already in that playlist, FooPipe tells you and doesn't add
it twice. Downloaded files can't be added to playlists.

### Managing a playlist

Open the **Playlists** page from the bottom bar. You can also create an
empty playlist here. Tap a playlist to open it:

| Button | What it does |
|---|---|
| **▶ Play all** | Plays the playlist from the start. |
| Tap an item | Plays the playlist from that item on. |
| **▲ / ▼** | Moves the item up or down. |
| **✕** | Removes the item from the playlist. |
| **Delete** | Deletes the whole playlist (FooPipe asks first). Downloaded files are kept. |
| **‹ Playlists** | Back to the list of playlists. |

### Playing a playlist

When a video ends, the next one starts by itself (unless you switched
[autoplay](#autoplay) off). The player shows
*Playlist: name · 2 / 5* with **⏮ Prev** and **Next ⏭**. The item that's
playing is highlighted in the playlist, and the playlist is marked
*▶ playing* on the Playlists page. You can reorder or remove items while
the playlist plays. Playing a single video from the feed ends playlist
playback.

---

## 5. Subscriptions

Follow a channel and see its new videos in one place – without an account.

| Service | You follow |
|---|---|
| YouTube | the channel |
| PeerTube | the video channel |
| media.ccc.de | the conference (e.g. NooK 2026, 39C3) |
| SoundCloud | the artist (their new tracks*) |
| Bandcamp | the artist or label (their new albums and tracks) |

\* Only tracks in the artist's public SoundCloud feed. Tracks that
SoundCloud protects with DRM (many label releases) can't be played by
FooPipe and don't appear.

Bandcamp search also lists artists and labels: their card offers
**♥ Subscribe**, and **Play** starts their newest release.

**Subscribe:** select a video or track and tap **♥ Subscribe to …** on its
card, or on the player page while it plays. Tap **✓ Subscribed: …** again to unsubscribe.

**The Subscriptions page** shows the latest videos of all channels, newest
first. Videos you haven't seen yet have a **NEW** badge, and the number of
new videos appears on **♥ Subscriptions** in the navigation. The row of
chips at the top filters by channel; a chosen channel shows **Unsubscribe**
and a ⚠ if it couldn't be updated last time.

FooPipe checks for new videos when it starts (if the last check is more
than an hour old), when you open the page (after 15 minutes) and when you
tap **↻**. It asks each service directly; see [PRIVACY.md](../PRIVACY.md).
When you leave the page, everything shown counts as seen.

---

## 6. History

<img src="screenshots/library.png" width="200" align="right" alt="Library page">

The **Library** page in the bottom bar shows what you've watched and
searched.

**Watch history** lists every video you've played, newest first, with the
channel, how far you got (for example *3:12 of 10:04*) and when you watched
it.

- Tap an entry, or its **▶**, to play it again.
- Tap **✕** to remove one entry.
- Tap **Clear all** to remove the whole watch history (FooPipe asks first).
  Playlists and downloads are not affected.

**Search history** lists your earlier searches.

- Tap one to search for it again.
- **✕** removes one, **Clear all** removes them all.

You can stop FooPipe from keeping either history in [Settings](#7-settings).

---

## 7. Settings

Open the settings with the **⚙** button at the top right (in landscape:
**Settings** in the navigation on the left).

| Setting | What it does |
|---|---|
| **Appearance** | Light, Dark or True Black (saves battery on OLED screens such as the Pixel 3a XL's). On a computer also **Interface size** (125–200 %), applied after a restart. |
| **Autoplay next item** | Same as the **Autoplay** switch in the player. |
| **Video quality** | Best available, up to 1080p/720p/480p, or lowest (data saver), for videos offered in several sizes such as media.ccc talks. YouTube offers phones one mixed stream (360p). |
| **Audio only (no video)** | Plays only the sound – saves data, and helps on devices that can't play video. |
| **Save watch history** | Turn off to stop recording what you watch. |
| **Save search history** | Turn off to stop recording what you search. |

FooPipe starts with the service you used last. The format of a download is
chosen in the download dialog.

### Keyboard

With a keyboard (convergence, a tablet with a keyboard, the desktop):

| Key | Action |
|---|---|
| **Space** or **K** | Play / pause |
| **←** / **→** (or **J** / **L**) | 10 seconds back / forward |
| **F** | Full screen on / off (in the player) |
| **Esc** | Leave full screen, then leave the player, then clear the selection |
| **/** or **Ctrl+F** | Jump to the search field |
| **Ctrl+1** … **Ctrl+6** | Feed, Downloads, Subscriptions, Playlists, Library, Settings |

In the search field the keys type as usual.

---

## 8. Good to know

- **YouTube plays at 360p.** Ubuntu Touch's video player can only play
  videos that have sound and picture in one stream, and YouTube only offers
  that at 360p. media.ccc.de and PeerTube play in HD (see *Video quality*).
- **Starting a video takes 15–20 seconds** on a Pixel 3a XL. Seeking and
  pausing are instant once it plays.
- **No speed control.** Ubuntu Touch's player only plays at normal speed.
- **No volume slider.** Use the volume buttons.
- **YouTube changes often.** If videos stop playing for everyone, FooPipe
  needs a newer built-in copy of yt-dlp, the tool that finds the video
  addresses. That comes with an app update.
- **Bandcamp albums** play all tracks in order; « and » on the player page
  skip between them. Downloads save one track (choose it in the dialog).
- **Privacy:** FooPipe talks directly to the services. History, playlists and
  downloads stay on the phone and are removed when you uninstall FooPipe.
  Details: [PRIVACY.md](../PRIVACY.md).

---

## 9. When something goes wrong

| Problem | What to try |
|---|---|
| A video loads forever | Wait 20 seconds. Then tap **■ Stop** and **▶ Play** again. Check that you're online. |
| *No playable stream found* | Some videos (age-restricted, live streams, members-only) can't be played. Try another video. |
| Nothing plays any more, not even audio only, and other apps are silent too | The phone's sound service has stopped. FooPipe then says *Restart the device*. Restart the phone or tablet and try again. |
| Sound but a black picture | Leave the player page and come back, or tap Stop and Play. |
| The picture stands still but the time keeps running | The app was hidden while playing. Switch to another app and back. |
| The app doesn't react | Close it in the app switcher (swipe the card up) and start it again from the app drawer. |
| A download fails | Tap **Retry** on the Downloads page. If it keeps failing, the format may not be downloadable; try another. |
| SoundCloud download not possible | Many SoundCloud tracks are only offered as streaming playlists, which can't be saved as a file. |

To find out which version you have, look at the name in the app drawer
(for example *FooPipe 0.2.2*) or open Settings.

To report a problem, open an issue on the project's GitHub page. Say which
phone and FooPipe version you use and what you tapped before it went wrong.
