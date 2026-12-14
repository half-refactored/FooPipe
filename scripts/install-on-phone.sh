#!/usr/bin/env bash
# Install a FooPipe release click on an Ubuntu Touch phone over USB (adb).
# Usage: bash scripts/install-on-phone.sh [version]   e.g. 0.1.28 (default)
set -euo pipefail

VERSION="${1:-0.1.28}"
ARCH="${ARCH:-arm64}"
FILE="FooPipe-${ARCH}.click"
URL="https://github.com/half-refactored/FooPipe/releases/download/v${VERSION}/${FILE}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

if ! command -v adb >/dev/null; then
    echo "adb is missing, installing it (needs your password)..."
    sudo apt install -y adb
fi

echo "Waiting for the phone (developer mode on, USB connected, approve the prompt on the phone)..."
adb wait-for-device

echo "Downloading FooPipe ${VERSION} (${ARCH})..."
curl -fL --progress-bar -o "$WORK/$FILE" "$URL"

echo "Copying to the phone..."
adb push "$WORK/$FILE" "/home/phablet/$FILE"

echo "Installing..."
adb shell busctl --system call com.lomiri.click /com/lomiri/click \
    com.lomiri.click Install s "/home/phablet/$FILE"

adb shell rm -f "/home/phablet/$FILE"
echo "Done: FooPipe ${VERSION} should now be in the app drawer."
