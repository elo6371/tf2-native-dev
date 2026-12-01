#!/usr/bin/env python3
"""world-hole-classify-overlay.py -- visual evidence for the D-21 Step A buckets.

Paints the four-bucket attribution onto the product frame at the same tick:
  * unexplained pixels (hole-mask palette index 0/4) -> red
  * pixels covered by a skipped brush (skipped-ids != clear colour) -> green
    (red wins where both, because that is the bucket the pixel was assigned to)

Standard library only (PIL is not installed). Writes a 24-bit BI_RGB BMP with
the source frame's own header/stride/row order, then bmp-to-png.py converts it.

Usage: world-hole-classify-overlay.py --frame F.bmp --hole-mask M.bmp \
         --skipped-ids S.bmp --out O.bmp [--clear R,G,B]
"""
import argparse
import struct


def read_bmp(path):
    with open(path, "rb") as handle:
        data = bytearray(handle.read())
    if len(data) < 54 or data[0:2] != b"BM":
        raise SystemExit("%s is not a BMP" % path)
    offset = struct.unpack_from("<I", data, 10)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bits = struct.unpack_from("<H", data, 28)[0]
    compression = struct.unpack_from("<I", data, 30)[0]
    if bits != 24 or compression != 0:
        raise SystemExit("%s is not uncompressed 24-bit BMP" % path)
    flip = height > 0
    height = abs(height)
    stride = ((width * 3) + 3) & ~3
    return data, offset, width, height, stride, flip


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--frame", required=True)
    ap.add_argument("--hole-mask", required=True)
    ap.add_argument("--skipped-ids", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--clear", default="14,18,22", help="true RGB clear colour")
    args = ap.parse_args()

    frame, off, w, h, stride, flip = read_bmp(args.frame)
    hole, hoff, hw, hh, hstride, hflip = read_bmp(args.hole_mask)
    skip, soff, sw, sh, sstride, sflip = read_bmp(args.skipped_ids)
    if (w, h) != (hw, hh) or (w, h) != (sw, sh):
        raise SystemExit("size mismatch: frame=%dx%d hole=%dx%d skip=%dx%d" % (w, h, hw, hh, sw, sh))
    clear = tuple(int(x) for x in args.clear.split(","))
    if len(clear) != 3:
        raise SystemExit("--clear must be R,G,B")

    red = 0
    green = 0
    unexplained_rgb = ((210, 40, 40), (255, 255, 255))  # hole-account palette 0/4
    for y in range(h):
        row = y if flip else (h - 1 - y)
        base = off + row * stride
        hbase = hoff + row * hstride
        sbase = soff + row * sstride
        for x in range(w):
            i = base + x * 3
            # hole mask is stored B,G,R in file order; palette tuples are RGB.
            hrgb = (hole[hbase + x * 3 + 2], hole[hbase + x * 3 + 1], hole[hbase + x * 3])
            if hrgb in unexplained_rgb:
                frame[i] = 0      # B
                frame[i + 1] = 0  # G
                frame[i + 2] = 255  # R
                red += 1
                continue
            srgb = (skip[sbase + x * 3 + 2], skip[sbase + x * 3 + 1], skip[sbase + x * 3])
            if srgb != clear:
                frame[i] = 0
                frame[i + 1] = 200
                frame[i + 2] = 0
                green += 1
    with open(args.out, "wb") as handle:
        handle.write(frame)
    print("OVERLAY red=%d green=%d out=%s" % (red, green, args.out))


if __name__ == "__main__":
    main()
