#!/usr/bin/env python3
"""patch.py LIBRARY CONFIG OUT_FOLDER: the two files wireless needs, made from YOUR OWN unit's files.

LIBRARY  /usr/lib/libbssservice.so   (cksum 2508341686 1447656)
CONFIG   /usr/data/pss.cfg           (cksum 3333261186 35176)

Writes libbssservice.so and pss.cfg to OUT_FOLDER. Contains no Audi code and refuses any other version, because the
places are only right for firmware K0942_4. The results contain Audi's code: keep them for your own car, do not share them.
On the car they live in memory only; Audi's own files are never changed."""
import struct, sys
PHONE = bytes.fromhex("00000000decafadedecadeafdecacafe")     # CarPlay: the car calls the iPhone
CAR = bytes.fromhex("00000000decafadedecadeafdecacaff")       # CarPlay: the iPhone calls the car
ANDROID = bytes.fromhex("4de17a0052cb11e6bdf40800200c9a66")   # wireless Android Auto: the phone calls the car
OLD = bytes.fromhex("143dd5d09c4811e090579cdf03414841")
NOTHING = bytes.fromhex("0b0000e0")                           # rts; mov #0,r0
LIST = b"\x35\x22\x1c" + CAR + b"\x1c" + ANDROID              # what the car's serial service says it offers
AT = 0x80DFC                                                  # room for the longer list: the stop routine, which ends at once
CHANGES = [
    (0x11B6E0, OLD, PHONE), (0x153E8B, OLD, PHONE), (0x153EBF, OLD, CAR), (0x154AFF, OLD, PHONE),
    (0x80DF8, bytes.fromhex("862f19c7"), NOTHING),            # stop: do nothing, the MMI switches this service off at start-up
    (0x80BF0, bytes.fromhex("862f32c7"), NOTHING),            # close: the same, or a phone that calls gets no answer
    (0x80EC8, bytes.fromhex("05e0"), bytes.fromhex("00e0")),  # start, already started: that is fine
    (0x15EB64, struct.pack("<HH", 1, 0x13), struct.pack("<HH", 1, len(LIST))),
    (0xAB18, struct.pack("<II", 0xA5, 0x153EBC), struct.pack("<II", 0xA5, AT)),
]
SETTINGS = [
    (b"MonitorService.LogMode = 3", b"MonitorService.LogMode = 2"),
    (b"MonitorService.LogFileName = /hbsystem/multicore/temic/0", b"MonitorService.LogFileName = /fs/tmpfs/psslog"),
    (b"SPPCRD_TERM,A2DP_SOURCE,A2DP,AVRCP", b"SPPCRD_TERM,A2DP_SOURCE,A2DP,AVRCP,AHA"),
]
def tail(c):
    """two serial channels: Serial = /dev/spp0 (Android), CarPlay = /dev/spp1"""
    return c + b"\n" + b"".join(b"BtCtrl_SPP%d.InstName = %s\nBtCtrl_SPP%d.IfName = /dev/spp\nBtCtrl_SPP%d.IfUnit = %d\n" % (i, n, i, i, i) for i, n in enumerate((b"Serial", b"CarPlay")))

def cksum(b):
    c = 0
    n = len(b); tail = bytearray()
    while n: tail.append(n & 255); n >>= 8
    for x in b + bytes(tail):
        c ^= x << 24
        for _ in range(8): c = (c << 1 ^ 0x04C11DB7 if c & 0x80000000 else c << 1) & 0xFFFFFFFF
    return ~c & 0xFFFFFFFF
def main(library, config, out):
    b = bytearray(open(library, "rb").read()); c = open(config, "rb").read()
    if (cksum(bytes(b)), len(b)) != (2508341686, 1447656): sys.exit("this is not the library of firmware K0942_4")
    if (cksum(c), len(c)) != (3333261186, 35176): sys.exit("this is not the pss.cfg of firmware K0942_4")
    for at, old, new in CHANGES:
        if b[at:at + len(old)] != old: sys.exit("unexpected bytes at %#x" % at)
        b[at:at + len(new)] = new
    b[AT:AT + len(LIST)] = LIST
    for old, new in SETTINGS:
        if c.count(old) != 1: sys.exit("unexpected pss.cfg: " + old.decode())
        c = c.replace(old, new)
    c = tail(c)
    if (cksum(bytes(b)), cksum(c), len(c)) != (2455809370, 4061018012, 35337): sys.exit("the result is not the tested one")
    open(out + "/libbssservice.so", "wb").write(b); open(out + "/pss.cfg", "wb").write(c)
    print("libbssservice.so and pss.cfg written to", out)
if __name__ == "__main__":
    if len(sys.argv) != 4: sys.exit(__doc__)
    main(*sys.argv[1:])
