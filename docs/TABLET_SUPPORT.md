# Tablet support

Goal: FooPipe uses the space of a tablet (and of a desktop monitor in
convergence mode) instead of showing a stretched phone layout. The phone
layout stays the base (**mobile first**); wider windows add to it.

Status: **in preparation** on `feature/tablet-support`.

## Size classes

Defined once on the window in `ui/Main.qml` (see
`refactoring/responsive-breakpoints`). Widths are logical pixels, so they
already account for Ubuntu Touch's scaling.

| Class | Width | Typical device | Property |
|---|---|---|---|
| compact | < 520 | Phones in portrait and landscape | `root.isCompact` |
| medium | 520 – 839 | Tablets in portrait, small desktop windows | neither |
| expanded | ≥ 840 | Tablets in landscape, desktop monitors (20–24″) | `root.isExpanded` |

`root.layoutClass` gives the same as text (`"compact"`, `"medium"`, `"expanded"`).
Layouts react to these properties, never to device names, so rotating the
tablet or resizing a desktop window switches layouts live.

## Plan per screen

| View (`activeView`) | compact (today) | medium | expanded |
|---|---|---|---|
| Navigation | Bottom bar with 5 entries | Bottom bar | **Navigation rail** on the left (icons + labels), bottom bar hidden |
| 0 Feed | One column of rows | **Grid, 2 columns** of cards | **Grid, 3–4 columns** |
| 1 Downloads | List | List, wider rows | List next to a details/progress pane |
| 2 Subscriptions | List | Grid, 2 columns | Channel list left, channel's videos right |
| 3 Playlists | List, opens a playlist page | List | **Two panes**: playlists left, items right |
| 4 Library | List | List | Two panes: history left, search history right |
| 5 Settings | One column | Centred column, max 720 px (already) | Same |
| 6 Player | Video on top, controls and "Up next" below | Same, larger video | **Side by side**: video and controls left (~65 %), Up next / playlist right |
| Dialogs, toasts | Full width minus margins | Max 520–620 px (already) | Same |

## Steps

Each step is its own small pull request into `dev`, branched from
`feature/tablet-support` or `dev`:

- [x] Named breakpoints instead of hard-coded `520` (refactoring PR)
- [ ] Navigation rail for expanded, bottom bar for compact/medium
- [ ] Feed as a responsive grid (`GridView`, columns from the width)
- [ ] Player side by side in expanded
- [ ] Playlists two-pane layout
- [ ] Subscriptions and Library in expanded
- [ ] Keyboard and mouse: Space play/pause, ←/→ seek, Esc closes the player,
      hover states, scroll wheel (tablets with keyboard covers, desktop)
- [ ] Rotation: keep playback and scroll position when the class changes
- [ ] Screenshots for tablet and desktop in the README and user guide
- [ ] OpenStore listing: mention tablet and convergence support

## Testing

1. **Desktop window** (fastest): `scripts/setup-dev-env.sh`, build, run
   `./build/FooPipe` and resize the window across 520 and 840 px.
2. **Clickable**: `clickable desktop` runs it in the Ubuntu Touch SDK
   environment (`scripts/setup-dev-env.sh --clickable`).
3. **Lomiri on a PC or VM** for convergence: Debian 13 + `apt install lomiri`,
   or the QEMU guide at https://wiki.debian.org/Lomiri/QEMUVM.
4. **Real devices**: the tablet (portrait and landscape) and the Pixel 3a XL
   (must look unchanged), installed with `scripts/install-on-phone.sh`.

Every step must leave the compact (phone) layout unchanged.

## Open questions

- Which tablet model and Ubuntu Touch version is the reference device?
  (Resolution and scaling decide where portrait lands: medium or expanded.)
- Should the player go full screen automatically in landscape on tablets?
- Video quality default on tablets: keep "Up to 720p" or offer 1080p when
  on Wi-Fi?
