# Testing FooPipe on real devices, remotely over USB

FooPipe is tested on real Ubuntu Touch devices driven from the PC over `adb` –
no root needed on the device. This makes it possible to install a build, tap
through the app, take screenshots and read what the media service really
played, without touching the device.

## Reference devices

| Device | Ubuntu Touch | Android base | Screen | Helper |
|---|---|---|---|---|
| Google Pixel 3a XL (`bonito`) | 24.04-1.x | 10+ | 1080 × 2160 | `scripts/devices/phonectl.py` |
| OnePlus Nord N100 (`billie2`) | 24.04-2.x daily | 10 | 720 × 1600 | `scripts/devices/n100ctl.py` |
| Lenovo Tab M10 (`X605`) | 24.04-1.x daily | 9 | 1200 × 1920 (portrait) | `scripts/devices/tabletctl.py` |

With more than one device attached, **always address a device by serial**
(`adb -s <serial>`, or `ANDROID_SERIAL=<serial>` for scripts).

## How it works

The `phablet` user is in the group `android_input` and may write events into
`/dev/input/event*`. The helpers write touch and button events there; Lomiri
can't tell them from real ones. They run **on the device** (Python 3 is there):

```bash
adb -s <serial> push scripts/devices/phonectl.py /home/phablet/
adb -s <serial> shell 'python3 ~/phonectl.py tap 540 510'
adb -s <serial> shell 'python3 ~/phonectl.py swipe 540 1700 540 900 400'
adb -s <serial> shell 'python3 ~/phonectl.py key volup'
f=$(adb -s <serial> shell 'python3 ~/phonectl.py shot' | tr -d '\r'); sleep 1.5; adb -s <serial> pull "$f" .
```

`shot` presses Volume Up + Down; Lomiri saves the screenshot in
`~/Pictures/Screenshots`. Coordinates are screen pixels as in the screenshot.

The input devices differ per model – check with:

```bash
adb -s <serial> shell 'for d in /sys/class/input/event*; do echo "$(basename $d): $(cat $d/device/name)"; done'
```

On the N100 Volume Up and Power are on `event0`, Volume Down on `event6` – the
opposite of the Pixel; `n100ctl.py` already accounts for that.

## Install and start

```bash
ANDROID_SERIAL=<serial> bash scripts/install-on-phone.sh 0.1.31
adb -s <serial> shell 'export DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/32011/bus; gdbus call --session --dest com.lomiri.URLDispatcher --object-path /com/lomiri/URLDispatcher --method com.lomiri.URLDispatcher.DispatchURL "appid://foopipe.half-refactored/foopipe/current-user-version" ""'
```

Start the app **through Lomiri's URL dispatcher** as above. `lomiri-app-launch`
over adb starts it outside Lomiri, and it fails with "connection to Mir server
failed" – not an app bug.

Test builds of any branch: run the *Build and publish release* workflow manually
(`gh workflow run release.yml --ref <branch>`); the clicks are workflow
artifacts with version `<manifest>.<run number>`, so they install over a release.

## Checking what really played

The player picture can be a stale frame of the previous media (#41), so don't
trust screenshots alone. media-hub's log says what played:

```bash
adb -s <serial> shell 'export DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/32011/bus XDG_RUNTIME_DIR=/run/user/32011; journalctl --user --since "-2min" --no-pager | grep media-hub | grep -E "playing uri|Video dimensions|streams changed|STREAM_ERROR|stagefright"'
```

## Pitfalls

- **Never use `mirscreencast`** for screenshots: the captured app stops drawing.
- **Lomiri 24.04-2.x (N100) shows a screenshot preview at the top** that stays
  until it is tapped. A tap in the top area then opens the screenshot editor
  (and the next screenshot shows a picture in a picture). Close it with the save
  icon, or don't take a screenshot right before tapping the top bar.
- **Locked devices show as `offline`** in `adb devices`; unlock them. After a
  device reboot, `adb kill-server; adb start-server` sometimes helps.
- **Lenovo X605:** the tablet may be in landscape (1920 × 1200) or portrait; in
  landscape the touch coordinates are rotated (touch X = 1200 − y, touch Y = x).
- **media-hub hangs** (D-Bus `NoReply`, no sound, no screenshots): restart it with
  `systemctl --user kill -s KILL media-hub.service; systemctl --user restart media-hub.service`.
