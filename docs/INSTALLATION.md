# Installation

## Desktop Linux

1. Install Qt 5 development packages and CMake.
2. Clone the repository.
3. Run the build instructions in BUILDING.md.

## Ubuntu Touch

This project is prepared for a Clickable packaging workflow, but a Clickable SDK is required for actual package validation. The project should be built in a dedicated target environment before release packaging.

See [UBUNTU_TOUCH.md](UBUNTU_TOUCH.md) for what the click package needs to play media on a phone (permissions, bundled yt-dlp/Deno, media-hub pitfalls), how to build and install directly on the device, and how to debug it. Verified on a Pixel 3a XL with Ubuntu Touch 24.04.
