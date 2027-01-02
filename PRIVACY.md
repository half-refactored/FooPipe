# Privacy

**Short version:** FooPipe collects nothing. There is no account, no
analytics, no tracking and no crash reporting. Everything you do in the app
stays on your device.

## Which servers FooPipe contacts

FooPipe talks **directly** to the service you use, with no FooPipe server in
between:

| Service | Contacted when you … |
|---|---|
| YouTube / YouTube Music (`youtube.com`, `googlevideo.com`) | search, open the feed, play or download |
| PeerTube (the instance you pick) | search or play |
| media.ccc.de (`api.media.ccc.de`, `cdn.media.ccc.de` and its mirrors) | search or play talks |
| SoundCloud (`soundcloud.com`, `feeds.soundcloud.com`) | search, play or refresh subscriptions |
| Bandcamp (`bandcamp.com` app API, `bcbits.com`) | search, play or refresh subscriptions |

Before a media.ccc.de talk plays, FooPipe asks the CDN for a mirror and checks
that the mirror answers (one tiny request, #58).

These services see your IP address and what you request, as with any app or
browser. Their own privacy policies apply. FooPipe doesn't sign in to them and
sends no account data or cookies from other apps.

**Subscriptions:** to find new videos, FooPipe asks each subscribed
channel's service directly – YouTube's public channel feed
(`youtube.com/feeds/videos.xml`), the PeerTube instance of the channel,
media.ccc.de's conference API, the SoundCloud artist's public RSS feed
(`feeds.soundcloud.com`) or Bandcamp's artist details (`bandcamp.com/api`). This happens when FooPipe starts (at most
once an hour), when you open the Subscriptions page and when you tap ↻. The
list of your subscriptions stays on the device; no account is used.

Thumbnails are loaded from the services' image servers. Downloaded files
are fetched from the same servers that would stream them.

## What stays on the device

Saved in FooPipe's own app folder
(`~/.local/share/foopipe.half-refactored/`):

- settings
- watch history (can be switched off in *Settings*)
- playlists and the library
- subscriptions and their latest videos
- downloaded files
- a cache for yt-dlp and Deno (`~/.cache/foopipe.half-refactored/`)

Nothing of this is uploaded anywhere. Uninstalling FooPipe removes it.

## Permissions (Ubuntu Touch)

FooPipe asks only for `networking`, `audio` and `video`: internet access and
playing sound and video. It has no access to your contacts, location, camera,
microphone or other apps' files.
