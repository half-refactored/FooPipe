#!/usr/bin/env bash
# Install everything needed to build and test FooPipe on an Ubuntu/Debian PC:
# CMake, a C++ compiler and the Qt 5 development packages (the same set CI uses).
#
# Usage:  bash scripts/setup-dev-env.sh            # build tools only
#         bash scripts/setup-dev-env.sh --clickable  # also Clickable (needs Podman)
#
# Run it in a normal terminal, not through Claude Code: it needs sudo.
set -euo pipefail

PACKAGES=(
    cmake
    g++
    make
    qtbase5-dev
    qtdeclarative5-dev
    qtquickcontrols2-5-dev
    qtmultimedia5-dev
    libqt5sql5-sqlite
    qml-module-qtmultimedia
    qml-module-qtquick-controls2
    qml-module-qtquick-layouts
    yt-dlp
)

echo "Installing build tools and Qt 5 (needs your password)..."
sudo apt-get update
sudo apt-get install -y "${PACKAGES[@]}"

if [[ "${1:-}" == "--clickable" ]]; then
    echo "Installing Clickable (Ubuntu Touch SDK in a container)..."
    sudo apt-get install -y podman pipx
    pipx ensurepath
    pipx install clickable-ut || pipx upgrade clickable-ut
    echo "Open a new terminal so ~/.local/bin is on PATH, then run: clickable desktop"
fi

echo
cmake --version | head -1
echo "Done. Build and test FooPipe with:"
echo "  cd ~/projects/foopipe"
echo "  cmake -S . -B build && cmake --build build --parallel 2 && ctest --test-dir build --output-on-failure"
echo "  ./build/FooPipe      # run it; resize the window to try phone, tablet and desktop widths"
