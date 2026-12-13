# Building FooPipe

## Desktop build

```bash
cmake -S . -B build
cmake --build build
./build/FooPipe
```

## Prerequisites

- CMake 3.16+
- C++17 compiler
- Qt 5.15 or newer
- Qt QML / Quick / QuickControls2 modules
- Qt Multimedia QML module (`qml-module-qtmultimedia` on Debian/Ubuntu)
- Qt SQL and Network modules
- A Qt Multimedia backend with GStreamer playback plugins for the media codecs you use

## Troubleshooting

If CMake cannot find Qt, ensure that the Qt development environment is installed and available in `PATH`.
