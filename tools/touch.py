#!/usr/bin/env python3
# Inject taps/swipes on an MT type-B touchscreen. Coords are in screen pixels (400x400).
import sys, struct, time, fcntl, os
DEV = "/dev/input/event1"; SCREEN = 400
TID = int(time.time() * 10) % 60000 + 1  # real touches never reuse an ID
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
BTN_TOUCH = 0x14a
ABS_MT_SLOT, ABS_MT_X, ABS_MT_Y, ABS_MT_TID, ABS_MT_PRESSURE, ABS_MT_TOUCH_MAJOR = 0x2f, 0x35, 0x36, 0x39, 0x3a, 0x30
def absinfo(fd, code):
    buf = bytearray(24)
    fcntl.ioctl(fd, 0x80184540 + code, buf)  # EVIOCGABS(code)
    return struct.unpack("6i", buf)  # value,min,max,fuzz,flat,res
fd = os.open(DEV, os.O_RDWR)
xi, yi = absinfo(fd, ABS_MT_X), absinfo(fd, ABS_MT_Y)
def scale(v, info): return int(info[1] + v * (info[2] - info[1]) / (SCREEN - 1))
def ev(t, c, v):
    s = time.time(); os.write(fd, struct.pack("llHHi", int(s), int((s % 1) * 1e6), t, c, v))
def syn(): ev(EV_SYN, 0, 0)
def down(x, y):
    ev(EV_ABS, ABS_MT_SLOT, 0); ev(EV_ABS, ABS_MT_TID, TID)
    ev(EV_ABS, ABS_MT_X, scale(x, xi)); ev(EV_ABS, ABS_MT_Y, scale(y, yi))
    ev(EV_ABS, ABS_MT_PRESSURE, 50); ev(EV_ABS, ABS_MT_TOUCH_MAJOR, 5)
    ev(EV_KEY, BTN_TOUCH, 1); syn()
def move(x, y):
    ev(EV_ABS, ABS_MT_X, scale(x, xi)); ev(EV_ABS, ABS_MT_Y, scale(y, yi)); syn()
def up():
    ev(EV_ABS, ABS_MT_TID, -1); ev(EV_KEY, BTN_TOUCH, 0); syn()
cmd = sys.argv[1]
if cmd == "info": print("x", xi, "y", yi)
elif cmd == "tap":
    x, y = float(sys.argv[2]), float(sys.argv[3]); down(x, y); time.sleep(0.08); up()
elif cmd == "swipe":
    x1, y1, x2, y2 = map(float, sys.argv[2:6]); ms = float(sys.argv[6]) if len(sys.argv) > 6 else 300
    n = 20; down(x1, y1)
    for i in range(1, n + 1):
        time.sleep(ms / 1000 / n); move(x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n)
    up()
elif cmd == "hold":
    # hold x y ms [x2 y2]: long-press, optionally slide to x2,y2 before release
    x, y, ms = float(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
    down(x, y); time.sleep(ms / 1000)
    if len(sys.argv) > 6:
        x2, y2 = float(sys.argv[5]), float(sys.argv[6])
        for i in range(1, 11):
            time.sleep(0.03); move(x + (x2 - x) * i / 10, y + (y2 - y) * i / 10)
        time.sleep(0.3)
    up()
elif cmd == "dtap":
    # dtap x y: double tap, 120 ms apart (within Qt's double-click interval)
    x, y = float(sys.argv[2]), float(sys.argv[3])
    down(x, y); time.sleep(0.05); up(); time.sleep(0.12); down(x, y); time.sleep(0.05); up()
elif cmd == "pinch":
    # pinch x y d1 d2 [ms]: two fingers around x,y, their distance going from d1 to d2 pixels
    x, y, d1, d2 = map(float, sys.argv[2:6]); ms = float(sys.argv[6]) if len(sys.argv) > 6 else 600
    def fingers(d, new=False):
        for slot, side in ((0, -0.5), (1, 0.5)):
            ev(EV_ABS, ABS_MT_SLOT, slot)
            if new:
                ev(EV_ABS, ABS_MT_TID, TID + slot); ev(EV_ABS, ABS_MT_PRESSURE, 50); ev(EV_ABS, ABS_MT_TOUCH_MAJOR, 5)
            ev(EV_ABS, ABS_MT_X, scale(x + side * d, xi)); ev(EV_ABS, ABS_MT_Y, scale(y, yi))
        if new: ev(EV_KEY, BTN_TOUCH, 1)
        syn()
    fingers(d1, True); n = 30
    for i in range(1, n + 1):
        time.sleep(ms / 1000 / n); fingers(d1 + (d2 - d1) * i / n)
    for slot in (0, 1):
        ev(EV_ABS, ABS_MT_SLOT, slot); ev(EV_ABS, ABS_MT_TID, -1)
    ev(EV_KEY, BTN_TOUCH, 0); syn(); ev(EV_ABS, ABS_MT_SLOT, 0); syn()
