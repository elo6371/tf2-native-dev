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


def write_bmp(path, width, height, rows):
    """rows: top-down list of bytearray('BGR') rows, already scaled."""
    stride = ((width * 3) + 3) & ~3
    pad = stride - width * 3
    body = bytearray()
    for row in reversed(rows):  # positive height -> bottom-up file
        body += row
        body += b"\x00" * pad
    offset = 54
    size = offset + len(body)
    header = bytearray(b"BM")
    header += struct.pack("<IHHI", size, 0, 0, offset)
    dib = struct.pack("<IiiHHIIiiII", 40, width, height, 1, 24, 0, len(body), 2835, 2835, 0, 0)
    with open(path, "wb") as handle:
        handle.write(header + dib + body)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--frame", required=True)
    ap.add_argument("--hole-mask", required=True)
    ap.add_argument("--skipped-ids", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--clear", default="14,18,22", help="true RGB clear colour")
    ap.add_argument("--no-green", action="store_true", help="do not paint skipped-brush coverage")
    ap.add_argument("--crop", help="x0,y0,x1,y1 local crop (inclusive)")
    ap.add_argument("--scale", type=int, default=1, help="nearest-neighbour zoom factor")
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
        row = (h - 1 - y) if flip else y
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
            if args.no_green:
                continue
            srgb = (skip[sbase + x * 3 + 2], skip[sbase + x * 3 + 1], skip[sbase + x * 3])
            if srgb != clear:
                frame[i] = 0
                frame[i + 1] = 200
                frame[i + 2] = 0
                green += 1
    if args.crop or args.scale > 1:
        x0, y0, x1, y1 = (0, 0, w - 1, h - 1)
        if args.crop:
            x0, y0, x1, y1 = [int(v) for v in args.crop.split(",")]
            x0, y0 = max(0, x0), max(0, y0)
            x1, y1 = min(w - 1, x1), min(h - 1, y1)
        scale = max(1, args.scale)
        rows = []
        for y in range(y0, y1 + 1):
            row = (h - 1 - y) if flip else y
            base = off + row * stride
            out = bytearray()
            for x in range(x0, x1 + 1):
                i = base + x * 3
                px = frame[i:i + 3]
                out += px * scale
            rows.extend([bytes(out)] * scale)
        write_bmp(args.out, (x1 - x0 + 1) * scale, (y1 - y0 + 1) * scale, rows)
    else:
        with open(args.out, "wb") as handle:
            handle.write(frame)
    print("OVERLAY red=%d green=%d out=%s" % (red, green, args.out))


if __name__ == "__main__":
    main()
