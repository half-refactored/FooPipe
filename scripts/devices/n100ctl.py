#!/usr/bin/env python3
"""Remote control for an Ubuntu Touch phone (OnePlus Nord N100, billie2), run ON the phone.

Writes input events straight into the touchscreen and button devices
(the phablet user is in the android_input group). Coordinates are screen
pixels, 720 x 1600, the same as in Lomiri's screenshots.

  phonectl.py tap X Y
  phonectl.py longpress X Y [ms]
  phonectl.py swipe X1 Y1 X2 Y2 [ms]
  phonectl.py key volup|voldown|power
  phonectl.py shot            # Volume Up + Down: Lomiri screenshot, prints its file
"""
import os, struct, sys, time, glob

TOUCH = "/dev/input/event1"   # touchpanel (OnePlus Nord N100)
PON = "/dev/input/event0"     # qpnp_pon: VOLUMEUP, POWER (N100)
GPIO = "/dev/input/event6"    # gpio-keys: VOLUMEDOWN (N100)
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
BTN_TOUCH = 0x14a
ABS_MT_SLOT, ABS_MT_TOUCH_MAJOR, ABS_MT_X, ABS_MT_Y, ABS_MT_TRACKING_ID = 0x2f, 0x30, 0x35, 0x36, 0x39
KEYS = {"voldown": (GPIO, 114), "power": (PON, 116), "volup": (PON, 115)}


def ev(fd, t, c, v):
    os.write(fd, struct.pack("qqHHi", 0, 0, t, c, v))


def syn(fd):
    ev(fd, EV_SYN, 0, 0)


def touch_down(fd, x, y, tid):
    ev(fd, EV_ABS, ABS_MT_SLOT, 0)
    ev(fd, EV_ABS, ABS_MT_TRACKING_ID, tid)
    ev(fd, EV_ABS, ABS_MT_X, x)
    ev(fd, EV_ABS, ABS_MT_Y, y)
    ev(fd, EV_ABS, ABS_MT_TOUCH_MAJOR, 8)
    ev(fd, EV_KEY, BTN_TOUCH, 1)
    syn(fd)


def touch_move(fd, x, y):
    ev(fd, EV_ABS, ABS_MT_X, x)
    ev(fd, EV_ABS, ABS_MT_Y, y)
    syn(fd)


def touch_up(fd):
    ev(fd, EV_ABS, ABS_MT_TRACKING_ID, -1)
    ev(fd, EV_KEY, BTN_TOUCH, 0)
    syn(fd)


def swipe(x1, y1, x2, y2, ms):
    fd = os.open(TOUCH, os.O_WRONLY)
    steps = max(2, ms // 16)
    touch_down(fd, x1, y1, int(time.time()) & 0xFFFF)
    for i in range(1, steps + 1):
        time.sleep(ms / 1000 / steps)
        touch_move(fd, x1 + (x2 - x1) * i // steps, y1 + (y2 - y1) * i // steps)
    touch_up(fd)
    os.close(fd)


def press(name, ms=100):
    dev, code = KEYS[name]
    fd = os.open(dev, os.O_WRONLY)
    ev(fd, EV_KEY, code, 1); syn(fd)
    time.sleep(ms / 1000)
    ev(fd, EV_KEY, code, 0); syn(fd)
    os.close(fd)


def shot():
    folder = os.path.expanduser("~/Pictures/Screenshots")
    before = set(glob.glob(folder + "/*.png"))
    up, dn = os.open(PON, os.O_WRONLY), os.open(GPIO, os.O_WRONLY)
    ev(up, EV_KEY, 115, 1); syn(up); ev(dn, EV_KEY, 114, 1); syn(dn)
    time.sleep(0.6)
    ev(up, EV_KEY, 115, 0); syn(up); ev(dn, EV_KEY, 114, 0); syn(dn)
    os.close(up); os.close(dn)
    for _ in range(50):
        new = set(glob.glob(folder + "/*.png")) - before
        if new:
            time.sleep(0.5)  # let Lomiri finish writing
            return sorted(new)[-1]
        time.sleep(0.1)
    raise SystemExit("no screenshot appeared (screen off or locked?)")


if __name__ == "__main__":
    cmd, args = sys.argv[1], [int(a) if a.lstrip("-").isdigit() else a for a in sys.argv[2:]]
    if cmd == "tap":
        swipe(args[0], args[1], args[0], args[1], 60)
    elif cmd == "longpress":
        swipe(args[0], args[1], args[0], args[1], args[2] if len(args) > 2 else 800)
    elif cmd == "swipe":
        swipe(*args[:4], args[4] if len(args) > 4 else 300)
    elif cmd == "key":
        press(args[0])
    elif cmd == "shot":
        print(shot())
    else:
        raise SystemExit(__doc__)
