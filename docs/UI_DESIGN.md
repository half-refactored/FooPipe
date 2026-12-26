# FooPipe UI design: phones and tablets, portrait and landscape

Status: implemented in 0.2.0. Replaces the "phone layout everywhere" of 0.1.x.

## 1. Measured screens (logical px)

Ubuntu Touch scales by `GRID_UNIT_PX / 8`.

| Device | Scale | Portrait | Landscape |
|---|---|---|---|
| Pixel 3a XL | 3.125 | 346 × 691 | 691 × 346 |
| OnePlus Nord N100 | ≈2.25 | ≈320 × 711 | ≈711 × 320 |
| Lenovo Tab M10 (X605) | 1.625 | 738 × 1181 | 1181 × 738 |

The old classes used only the width, so a phone in landscape (691 px wide)
got the tablet layout with a 72 px app bar and a bottom bar on 346 px of
height – most of the screen was chrome.

## 2. Layouts

Decided from width **and** height:

| Layout | Rule | Devices |
|---|---|---|
| **Phone portrait** | width < 520 | phones upright |
| **Phone landscape** | height < 480 and width ≥ 520 | phones on their side |
| **Tablet portrait** | width 520–1023, height ≥ 480 | tablets upright, small windows |
| **Tablet landscape** | width 1024–1439, height ≥ 480 | tablets on their side, notebooks |
| **Desktop** | width ≥ 1440, height ≥ 480 | monitors: Full HD, WQHD, UHD |

Two building blocks follow from this:

- **Navigation:** bottom bar in both portrait layouts; a **navigation rail**
  on the left in both landscape layouts (saves the scarce height).
- **Content width:** lists and settings never grow wider than 960 px; on
  big screens they are centred.

## 3. Design language

- **Tokens** instead of scattered numbers: spacing 4 / 8 / 12 / 16 / 24,
  radius 8 (small) / 12 (cards) / 20 (sheets) / full (pills), type
  12 / 14 / 16 / 20 / 24, touch targets ≥ 44 px.
- **Calm surfaces:** flat cards with a 1 px outline, the service colour only
  for the active state and the main action. The app bar loses its big
  gradient (a thin accent line remains, so the service is still visible).
- **Icon buttons** with a fixed size for row actions (play, delete, move),
  so nothing is cut off at any width.
- **One list row component** for downloads, playlists, history: thumbnail or
  symbol, two lines of text, trailing icon buttons.
- **Mini player:** while something plays and the player is not shown, a bar
  above the navigation shows thumbnail, title and play/pause; tap opens the
  player. Replaces the "Player ›" hint on the selection card.

## 4. Screens per layout

### Feed

| | Phone portrait | Phone landscape | Tablet portrait | Tablet landscape |
|---|---|---|---|---|
| Top bar | service chip, search pill, settings | same, 52 px high | same | same, inside the content column |
| Results | list rows (thumbnail 16:9 left) | 2-column grid of rows | 2-column card grid (thumbnail on top) | 3-column card grid |
| Selection | bottom sheet: thumbnail, title, Play full width, Download + Playlist | sheet on the right half | bottom sheet, three buttons in a row | **side panel** on the right (340 px): big thumbnail, title, author, state, actions |

### Player

| | Phone portrait | Phone landscape | Tablet portrait | Tablet landscape |
|---|---|---|---|---|
| Video | full width, 16:9 | left half, full height | full width, 16:9 | left (≈ 65 %, 70 % on monitors) |
| Title, seek bar, controls, up next | below the video, scrollable | right half, scrollable | below the video, scrollable | right column, scrollable |

Controls: one row of round icon buttons `⏮  −10  ▶/❚❚  +10  ⏭  ■`
(prev/next only in a playlist), then a row of chips: `+ Playlist`,
`↓ Download`, `Autoplay`. The technical info line stays, smaller.

The `VideoOutput` must exist and stay visible for the whole session
(media-hub needs its GL consumer), so the layouts are built with one
`GridLayout` whose column count changes – the video item is never
re-parented.

### Downloads, playlists, library, settings

- Shared list row; trailing buttons are icon buttons (fixes the cut-off
  "▶…" / "D…" on the tablet).
- Tablet landscape: library shows watch history and search history side by
  side; settings show their groups in two columns.
- Everything centred with a maximum width of 960 px.

## 5. Order of work

1. Layout classes, tokens, icon button, list row (no visible change yet).
2. Navigation: rail in landscape, bottom bar in portrait, slimmer app bar.
3. Feed: grid, side panel (tablet landscape), refined selection sheet.
4. Player: grid layout per orientation, icon controls, up-next list.
5. Mini player.
6. Downloads, playlists, library, settings with the shared row.
7. Test on Pixel and tablet in both orientations; new screenshots.

## 6. Monitors

| Monitor | Logical size | Layout |
|---|---|---|
| Notebook 1366 × 768 / 1280 × 800 | as is | tablet landscape |
| Full HD 1920 × 1080 | as is | desktop |
| WQHD 2560 × 1440 | as is | desktop, 5–6 columns |
| UHD 3840 × 2160 at 200 % | 1920 × 1080 | desktop (= Full HD, sharper) |
| UHD at 100 % | 3840 × 2160 | desktop, 6 columns, small text → Settings › Interface size |

On desktops Qt follows the system's scaling (`AA_EnableHighDpiScaling`);
the "Interface size" setting is written to
`~/.config/foopipe.half-refactored/ui-scale` and applied as
`QT_SCALE_FACTOR` at the next start. Ubuntu Touch keeps its own scaling
(`GRID_UNIT_PX`).

Desktop previews: `scripts/ui-screenshots.sh <binary> <dir> [view] [select]`
renders the phone and tablet sizes offscreen; with `MONITORS=1` notebook,
Full HD, WQHD and UHD.
