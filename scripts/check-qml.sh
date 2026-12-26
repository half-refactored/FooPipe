#!/usr/bin/env bash
# Load the UI offscreen and fail on QML errors (#14), so a typo in Main.qml
# shows up in CI instead of on the phone.
# Usage: scripts/check-qml.sh <FooPipe binary>
set -uo pipefail
BIN="$1"
HOME_DIR="$(mktemp -d)"; trap 'rm -rf "$HOME_DIR"' EXIT
LOG="$HOME_DIR/qml.log"
# Software renderer: CI runners have no OpenGL. FOOPIPE_SCREENSHOT only makes
# the app quit after the delay; the picture itself isn't needed.
HOME="$HOME_DIR" QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
    FOOPIPE_SCREENSHOT="$HOME_DIR/check.png" FOOPIPE_SCREENSHOT_DELAY=4000 \
    timeout 60 "$BIN" >"$LOG" 2>&1
status=$?
# Errors in our QML (not network or image-decoding noise).
errors="$(grep -E 'qrc:/ui/.*(Error|is not a type|is not defined|Cannot assign|Cannot read|Unable to|Invalid)' "$LOG" \
    | grep -v 'Error decoding' || true)"
if [ "$status" -ne 0 ] || [ -n "$errors" ]; then
    echo "QML check failed (exit $status)"
    cat "$LOG"
    exit 1
fi
echo "QML loads without errors"
