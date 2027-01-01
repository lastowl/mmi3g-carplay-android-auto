#!/usr/bin/env python3
"""make-parts.py OUT: draws the source row's icon and makes the three short sounds of run mode. All our own; needs nothing but Python."""
import math, struct, sys, zlib, wave
def icon(path, n=45, s=4):
    """a phone with a play mark: white on clear, 45x45, drawn four times as large and averaged"""
    def rr(x, y, x0, y0, x1, y1, r):
        cx = min(max(x, x0 + r), x1 - r); cy = min(max(y, y0 + r), y1 - r)
        return x0 <= x <= x1 and y0 <= y <= y1 and (x - cx) ** 2 + (y - cy) ** 2 <= r * r
    def on(x, y):
        if not rr(x, y, 13, 5, 32, 40, 3.5): return 0
        if rr(x, y, 15, 9, 30, 34, .8): return 19.5 <= x <= 27 and abs(y - 21.5) <= (27 - x) * .72
        return not ((x - 22.5) ** 2 + (y - 37) ** 2 <= 1.3 ** 2)
    rows = b""
    for y in range(n):
        rows += b"\0"
        for x in range(n): rows += b"\xff\xff\xff" + bytes([round(255 * sum(on(x + (i + .5) / s, y + (j + .5) / s) for i in range(s) for j in range(s)) / s / s)])
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
def sound(path, notes, length):
    """notes: (start, hertz, seconds)"""
    rate = 44100; d = [0.0] * int(rate * length)
    for a, f, t in notes:
        for i in range(int(rate * t)):
            e = min(1, i / 300, (rate * t - i) / 2000); d[int(rate * a) + i] += .25 * e * math.sin(2 * math.pi * f * i / rate)
    with wave.open(path, "wb") as w:
        w.setparams((2, 2, rate, 0, "NONE", "")); w.writeframes(b"".join(struct.pack("<hh", *[int(32767 * v)] * 2) for v in d))
def main(o):
    icon(o + "/28981.png"); sound(o + "/tone880.wav", [(0, 880, .5)], 1); sound(o + "/plug.wav", [(0, 660, .2), (.25, 880, .3)], 1); sound(o + "/done.wav", [(0, 880, .2), (.25, 660, .3)], 1)
if __name__ == "__main__":
    if len(sys.argv) != 2: sys.exit(__doc__)
    main(sys.argv[1])
