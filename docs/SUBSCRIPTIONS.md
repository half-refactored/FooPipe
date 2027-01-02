# Subscriptions: logic and UI

Status: implemented in 0.2.0. Today FooPipe has a `subscriptions` table and an
empty "Subscriptions" page, but no way to subscribe and nothing that loads
new videos.

## 1. What a subscription is

| Service | You subscribe to | ID stored | New videos come from |
|---|---|---|---|
| YouTube | a channel | `UC…` channel ID | `https://www.youtube.com/feeds/videos.xml?channel_id=…` (public Atom feed, latest 15 videos, no yt-dlp, a few KB) |
| PeerTube | a video channel | `name@host` | `https://<host>/api/v1/video-channels/<name>/videos?sort=-publishedAt&count=15` |
| media.ccc.de | a conference (e.g. NooK 2026, 39C3) | conference slug | `https://api.media.ccc.de/public/conferences/<slug>` (its talks) |
| SoundCloud | an artist (user) | numeric user ID (yt-dlp's `uploader_id`) | `https://feeds.soundcloud.com/users/soundcloud:users:<id>/sounds.rss` (public RSS, newest tracks) |
| Bandcamp | an artist or label | numeric band ID | `https://bandcamp.com/api/mobile/24/band_details?band_id=<id>` (app API, discography with release dates; newest 15) |

YouTube's RSS server sometimes answers a whole network with 503 (seen on
2027-01-02 on a mobile connection: every channel, while youtube.com itself
worked). Then FooPipe reads the channel's videos tab with yt-dlp
(`--flat-playlist`, newest 15). That list has no dates: on a channel's
first fetch the videos get none (they keep the channel's order); later, a
video not seen before counts as published at the time it was found.

Bandcamp's web pages show scripts a bot check ("Client Challenge"), so
FooPipe uses Bandcamp's app API for search (`fuzzysearch/2/app_autocomplete`),
the discography and playback (`mobile/24/tralbum_details`, whose tracks have
`streaming_url`). A Bandcamp release's media ID is
`bandcamp:<a|t>:<band_id>:<item_id>`; it carries everything playback needs.

Everything is fetched **directly** from the service, like the feed today;
no account, nothing leaves the device except these requests (PRIVACY.md).

## 2. Logic

### Where the channel comes from

Search results get three new fields: `channelId`, `channelName`,
`channelUrl`.

- YouTube: yt-dlp's search entries carry `channel_id`, `channel`,
  `channel_url`.
- PeerTube: `channel.name` + `channel.host`, `channel.displayName`.
- media.ccc.de: the event's `conference_url` → slug; name = conference title.

### Storage (SQLite, migrated in place)

- `subscriptions`: existing columns plus `channel_url`, `thumbnail_url`,
  `added_at`, `last_checked_at`, `last_error`.
- New `subscription_items`: `service_id, channel_id, media_id, title,
  author, url, thumbnail_url, duration_seconds, published_at`, unique per
  `(service_id, media_id)`. Keeps the last 30 items per channel, so the
  page shows something offline and instantly.
- Setting `subscriptionsSeenAt`: what counts as **new**.

### Refresh

- `refreshSubscriptions()` runs in a worker thread, one request per channel
  (max. 4 at a time, 10 s timeout each), parses, upserts the items, trims to
  30 per channel, records `last_checked_at` / `last_error`.
- Runs automatically when the app starts and the last refresh is older than
  an hour, and when the Subscriptions page opens and it is older than
  15 minutes; plus a Refresh button. No background service (Ubuntu Touch
  apps stop when closed).
- One failing channel doesn't stop the others; its chip shows a warning.

### App API (QML)

| Name | What it does |
|---|---|
| `subscriptions` | channels: id, service, name, thumbnail, unread count, last error |
| `subscriptionFeed` | latest items of all channels, newest first (max. 200), each with `isNew` |
| `newSubscriptionCount` | number of new items (badge) |
| `subscribe(serviceId, channelId, name, url, thumbnail)` / `unsubscribe(...)` / `isSubscribed(...)` | |
| `refreshSubscriptions(force)` | see above; `subscriptionsRefreshing` while it runs |
| `markSubscriptionsSeen()` | moves `subscriptionsSeenAt` to now |

### Parsers (unit-tested with fixtures)

`core/subscriptions/SubscriptionFeeds.{h,cpp}`: `feedUrl(service, channelId)`,
`parseYouTubeAtom(xml)`, `parsePeerTubeChannelVideos(json)`,
`parseMediaCccConference(json)` → list of items with `publishedAt`.

## 3. UI

### Subscribing

- **Selection sheet / side panel:** a row under the title
  `♥ Subscribe to <channel>`; when subscribed `✓ Subscribed` (tap again →
  unsubscribe, with a toast offering Undo).
- **Player panel:** the same chip next to the channel name.
- Hidden for services without subscriptions and for local files.

### Subscriptions page

Same four layouts as the feed (list rows on phones, cards on tablets,
side panel in tablet landscape):

1. Header: "Subscriptions", last update ("updated 5 min ago"), Refresh.
2. **Channel strip:** horizontally scrolling chips – `All`, then each
   channel with its initial/picture, name and the number of new videos.
   Tapping a chip filters the list to that channel; the selected channel
   shows `Unsubscribe` and a hint if its last refresh failed.
3. **Videos:** newest first, a `NEW` badge on unseen ones, published date
   ("2 days ago"). Tapping selects, like in the feed (Play, Download,
   Playlist, Subscribe).
4. Leaving the page marks everything as seen.

Empty state: "Subscribe to a channel: select a video and tap ♥ Subscribe."

### Navigation badge

The Subscriptions entry in the bottom bar / rail shows the number of new
videos (hidden at 0, "99+" above 99).

## 4. Order of work

1. Search results carry channel fields (YouTube, PeerTube, media.ccc) + tests.
2. Parsers + fixtures + tests.
3. Database migration, items table + tests.
4. App API, refresh worker.
5. UI: subscribe chip, Subscriptions page, badge.
6. Device test (Pixel, tablet), docs (USER_GUIDE, PRIVACY, CHANGELOG).
