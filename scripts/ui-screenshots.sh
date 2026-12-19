#!/usr/bin/env bash
# Render FooPipe's four layouts offscreen on the PC (docs/UI_DESIGN.md).
# Usage: scripts/ui-screenshots.sh <FooPipe binary> <output dir> [view] [select]
#   view: 0 feed (default), 1 downloads, 2 subscriptions, 3 playlists,
#         4 library, 5 settings, 6 player; select=1 selects the first result.
# MONITORS=1 renders notebook, Full HD, WQHD and UHD (at 100 % and 200 %)
# instead of the phone and tablet sizes.
# Uses a throw-away HOME with the media.ccc feed (needs the internet).
set -euo pipefail
BIN="$1"; OUT="$2"; VIEW="${3:-0}"; SELECT="${4:0}"
mkdir -p "$OUT"
HOME_DIR="$(mktemp -d)"; trap 'rm -rf "$HOME_DIR"' EXIT
export HOME="$HOME_DIR" QT_QPA_PLATFORM=offscreen
DB="$HOME_DIR/.local/share/foopipe.half-refactored/foopipe.db"
FOOPIPE_SCREENSHOT="$OUT/.init.png" FOOPIPE_SCREENSHOT_DELAY=1500 "$BIN" >/dev/null 2>&1 || true
sqlite3 "$DB" "insert or replace into settings(key,value) values('activeService','mediaccc')"
if [ "${MONITORS:-0}" = 1 ]; then
    LAYOUTS="notebook:1366x768 fullhd:1920x1080 wqhd:2560x1440 uhd:3840x2160 uhd-200:1920x1080@2"
else
    LAYOUTS="phone-portrait:346x691 phone-landscape:691x346 tablet-portrait:738x1181 tablet-landscape:1181x738"
fi
for layout in $LAYOUTS; do
    name="${layout%%:*}"; size="${layout##*:}"; scale=1
    case "$size" in *@*) scale="${size##*@}"; size="${size%@*}";; esac
    QT_SCALE_FACTOR="$scale" FOOPIPE_SCREENSHOT="$OUT/$name-view$VIEW.png" FOOPIPE_WINDOW_SIZE="$size" \
        FOOPIPE_VIEW="$VIEW" FOOPIPE_SELECT_FIRST="$SELECT" "$BIN" 2>&1 | grep -E "qrc:/ui/Main.qml.*(Error|error|Unable|TypeError|ReferenceError|loop)" | grep -v "Error decoding" | sort -u | head -5 || true
    echo "$OUT/$name-view$VIEW.png"
done
rm -f "$OUT/.init.png"
