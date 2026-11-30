#!/usr/bin/env python3
"""bmp-frame-delta.py OFF.bmp ON.bmp -- how many pixels two captured frames differ in.

WHY
  A capture reading is not a pixel. The LT-3 warp arm flipped every trace line to
  arm=1 while the two frames stayed byte-identical, because the LUT sample sat
  inside a branch that only runs when the lighting arm is on. The only way that
  shows up is by comparing the pixels, so every two-state column needs this
  comparison, not a grep of its own log.

WHAT IT PRINTS, NOT WHAT IT JUDGES
  pixels / differing / max_channel_delta / mean_delta_on_differing. No threshold
  lives here: the caller decides what "differs" means, and prints the numbers so
  a reader can check the decision. Exit 0 = compared, 1 = dimensions differ.

Usage: python tools/bmp-frame-delta.py OFF.bmp ON.bmp
"""
import struct
import sys


def load(path):
    d = open(path, "rb").read()
    off = struct.unpack_from("<I", d, 10)[0]
    w = struct.unpack_from("<i", d, 18)[0]
    h = struct.unpack_from("<i", d, 22)[0]
    bpp = struct.unpack_from("<H", d, 28)[0]
    return d, off, w, h, bpp


def main():
    if len(sys.argv) != 3:
        print("usage: bmp-frame-delta.py OFF.bmp ON.bmp", file=sys.stderr)
        return 2
    a = load(sys.argv[1])
    b = load(sys.argv[2])
    if a[2:5] != b[2:5]:
        print("DIM_MISMATCH a=%sx%s b=%sx%s" % (a[2], a[3], b[2], b[3]))
        return 1
    w, h, bpp = a[2], a[3], a[4]
    stride = ((w * bpp + 31) // 32) * 4
    pix = bpp // 8
    total = 0
    differing = 0
    maxd = 0
    acc = 0
    for y in range(h):
        ra = a[1] + y * stride
        rb = b[1] + y * stride
        for x in range(w):
            oa = ra + x * pix
            ob = rb + x * pix
            m = 0
            for c in range(3):
                va = a[0][oa + c]
                vb = b[0][ob + c]
                dv = va - vb if va > vb else vb - va
                if dv > m:
                    m = dv
            total += 1
            if m:
                differing += 1
                acc += m
            if m > maxd:
                maxd = m
    mean = (acc / differing) if differing else 0.0
    print("pixels=%d differing=%d max_channel_delta=%d mean_delta_on_differing=%.3f"
          % (total, differing, maxd, mean))
    return 0


if __name__ == "__main__":
    sys.exit(main())
