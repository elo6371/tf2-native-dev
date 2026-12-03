#!/usr/bin/env python3
"""world-hole-classify-join -- D-21 Step 28: join the default-off skipped-face
dump and the two id images to every `missing && !sky_mask` pixel, and emit the
four buckets with real pixel counts.

WHAT IT JOINS
  skipped-ids.bmp   a face-id frame of BspMap::skippedAuditTriangles, drawn by
                    `--world-geometry skipped --world-face-id` through the same
                    camera, projection, world box and id encoding as
                    world-ids.bmp (native_renderer_world.cpp:52-77, :30-40).
  prop-ids.bmp      a per-static-prop id frame, drawn by `--world-prop-id`
                    (debug view kWorldDebugViewPropId). The entity pass keeps
                    only EntityModelDrawInstance::mapStaticProp and writes
                    encodeEntityId(id) into the instance colour
                    (native_renderer_entity.cpp, entity_id_color.h:22-28), so a
                    prop pixel is exactly (id, 0, 0) in the shader's channel
                    order regardless of what the world pass painted.
  hole-mask.bmp     world-geometry-hole-account.py's cause map. Value 0 is
                    "unexplained missing" and 4 is "enclosed unexplained"; both
                    are exactly `missing and not sky_mask`
                    (world-geometry-hole-account.py:535-562). No per-pixel
                    coordinate list has to be added to hole-account.txt.
  hole-account.txt  the same run's report: the totals, the seam faces and the
                    measured background clear colour (`HOLE background
                    clear_colour=(R,G,B)`, world-geometry-hole-account.py:316).

THE FOUR BUCKETS (mutually exclusive, skipped first)
  skipped-brush        the skipped-ids pixel's dface_t is in the probe dump and
                       its reason is "skipped-brush"; counted per classname.
  nodraw|hint-skip     the same, reason "nodraw" or "hint-skip".
  prop_static          no skipped hit and the prop-ids pixel is (id,0,0), id>0.
  true_bsp_void        no skipped hit and no prop hit. This is a RESIDUAL and it
                       is only assigned when BOTH id images and the mask are
                       present and their sizes agree; otherwise it is
                       UNATTRIBUTED, never guessed.

ID DECODE (the file and the shader disagree about channel order)
  writeWorldFaceId writes r=id&0xFF, g=(id>>8), b=(id>>16)
  (native_renderer_world.cpp:30-40). A 24-bit BMP stores B,G,R, so the id is
  rebuilt from the third byte down: pixels[at+2] | pixels[at+1]<<8 |
  pixels[at]<<16 (the same note hole-point-verify.py:31-36 records). The
  background test uses the account's own measured clear colour, never a
  hard-coded constant.

IF AN ID IS ABSENT
  The affected bucket prints `pixels=UNATTRIBUTED reason=...`. No bucket is
  invented from a partial image. An image that exists but is malformed, or
  whose size disagrees with the mask, is an input error (exit 2), not a reading.

Usage:
  world-hole-classify-join.py --probe rows.csv --hole-account hole-account.txt
      [--hole-mask hole-mask.bmp] [--skipped-ids skipped-ids.bmp]
      [--prop-ids prop-ids.bmp] [--background R,G,B] [--out report.txt]
Exit: 0 = report produced (pixels may be UNATTRIBUTED); 2 = an input is missing
      or malformed.
"""

import argparse
import csv
import re
import struct
import sys

BUCKETS = ("skipped-brush", "nodraw|hint-skip", "prop_static", "true_bsp_void")


def is_invisible_class(name, patterns):
    """True for TF2 volumes that are never visible (trigger_*, respawn markers).

    An invisible volume cannot be the visible geometry that explains a pixel the
    world pass left empty, so its skipped faces are counted as true_bsp_void,
    never as skipped-brush (owner ruling 2026-12-01)."""
    for pattern in patterns:
        if pattern.endswith("*"):
            if name.startswith(pattern[:-1]):
                return True
        elif name == pattern:
            return True
    return False

# world-geometry-hole-account.py:535-542 expands its palette into a 24-bit BMP
# (write_bmp, :98-122), so the index is not recoverable from the file. These are
# the two (r,g,b) triples the account assigns to the `missing and not sky_mask`
# population: index 0 "unexplained missing (a hole)" and index 4 "enclosed
# unexplained (a hole, framed by geometry)". Index 3 (40,170,220) is
# missing-but-sky-backed and is deliberately NOT here.
UNEXPLAINED_COLOURS = (
    (210, 40, 40),    # index 0
    (255, 255, 255),  # index 4
)


class Frame:
    __slots__ = ("path", "width", "height", "pixels")

    def __init__(self, path, width, height, pixels):
        self.path = path
        self.width = width
        self.height = height
        self.pixels = pixels


def read_bmp(path):
    """Uncompressed 24-bit BMP, top-down bytearray in the file's B,G,R order."""
    try:
        with open(path, "rb") as handle:
            data = handle.read()
    except OSError as error:
        raise ValueError("cannot read %s: %s" % (path, error))
    if len(data) < 54 or data[0:2] != b"BM":
        raise ValueError("%s is not a BMP" % path)
    offset = struct.unpack_from("<I", data, 10)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bits = struct.unpack_from("<H", data, 28)[0]
    compression = struct.unpack_from("<I", data, 30)[0]
    if bits != 24 or compression != 0:
        raise ValueError("%s is not an uncompressed 24-bit BMP (%d bpp, compression %d)"
                         % (path, bits, compression))
    if width <= 0 or height == 0:
        raise ValueError("%s has an invalid extent %dx%d" % (path, width, height))
    flip = height > 0
    height = abs(height)
    stride = ((width * 3) + 3) & ~3
    if offset + stride * height > len(data):
        raise ValueError("%s is shorter than its declared pixel data" % path)
    out = bytearray(width * height * 3)
    for y in range(height):
        source = (height - 1 - y) if flip else y
        start = offset + source * stride
        out[y * width * 3:(y + 1) * width * 3] = data[start:start + width * 3]
    return Frame(path, width, height, out)


def parse_background(text):
    values = [int(token, 10) for token in text.split(",")]
    if len(values) != 3 or any(value < 0 or value > 255 for value in values):
        raise ValueError("background must be R,G,B with each value in 0..255")
    return tuple(values)


def parse_probe(path):
    """Rows plus a face -> (reason, classname) map, conflicts marked None."""
    rows = []
    face_info = {}
    conflicts = set()
    with open(path, newline="", encoding="utf-8") as handle:
        reader = csv.DictReader(handle)
        required = {"faceIndex", "modelIndex", "reason", "className", "surfaceFlags"}
        missing = required.difference(reader.fieldnames or [])
        if missing:
            raise SystemExit("probe dump is missing columns: %s" % ",".join(sorted(missing)))
        for row in reader:
            try:
                face = int(row["faceIndex"])
            except (TypeError, ValueError):
                continue
            info = {
                "faceIndex": face,
                "modelIndex": int(row.get("modelIndex") or 0),
                "reason": (row.get("reason") or "").strip(),
                "className": (row.get("className") or "").strip() or "(unknown)",
                "surfaceFlags": (row.get("surfaceFlags") or "").strip(),
            }
            rows.append(info)
            identity = (info["reason"], info["className"])
            prior = face_info.get(face)
            if prior is None:
                face_info[face] = identity
            elif prior != identity:
                # Two rows for one face that disagree cannot be joined without
                # guessing which one the rasterizer's triangle came from.
                conflicts.add(face)
    for face in conflicts:
        face_info[face] = None
    return rows, face_info


def parse_hole_account(path):
    """Pull totals, seam face ids and the measured clear colour."""
    totals = {}
    seam_faces = set()
    background = None
    with open(path, encoding="utf-8", errors="replace") as handle:
        for line in handle:
            match = re.search(r"\bHOLE totals\b.*\bunexplained=(\d+)", line)
            if match:
                totals["unexplained"] = int(match.group(1))
            match = re.search(r"\bHOLE background\b.*clear_colour=\((\d+),(\d+),(\d+)\)", line)
            if match:
                # world-geometry-hole-account.py prints the measured clear colour
                # in raw FILE order (B,G,R), not RGB (its mode_colour keeps the
                # BMP bytes unchanged). Reverse to true RGB so is_background's
                # pixels[at+2]=R / pixels[at]=B comparisons are correct.
                background = (int(match.group(3)), int(match.group(2)), int(match.group(1)))
            match = re.search(r"\bHOLE masks\b.*\bmissing=(\d+).*skyFaceCoverage=(\d+)", line)
            if match:
                totals["missing"] = int(match.group(1))
                totals["skyFaceCoverage"] = int(match.group(2))
            match = re.search(r"\bHOLE seamFaces count=(\d+) ids=(\S*)", line)
            if match:
                totals["seamFaces"] = int(match.group(1))
                for token in match.group(2).split(","):
                    token = token.strip()
                    if token:
                        try:
                            seam_faces.add(int(token))
                        except ValueError:
                            pass
            match = re.search(r"\bHOLE split\b.*\benclosedUnexplained=(\d+)", line)
            if match:
                totals["enclosedUnexplained"] = int(match.group(1))
    return totals, seam_faces, background


def census(rows):
    by_reason = {}
    for row in rows:
        reason = row["reason"]
        if reason == "skipped-brush":
            key = "skipped-brush"
        elif reason in ("nodraw", "hint-skip"):
            key = "nodraw|hint-skip"
        else:
            # Not one of the parser's three reasons (bsp_map.cpp:1250, :1302).
            # Do not fold it into a bucket this tool would be inventing.
            continue
        item = by_reason.setdefault(key, {"faces": set(), "triangles": 0, "classes": {}})
        item["faces"].add(row["faceIndex"])
        item["triangles"] += 1
        classes = item["classes"].setdefault(row["className"], {"faces": set(), "triangles": 0})
        classes["faces"].add(row["faceIndex"])
        classes["triangles"] += 1
    return by_reason


def decode_face_id(frame, index):
    at = index * 3
    return (frame.pixels[at + 2] | (frame.pixels[at + 1] << 8) | (frame.pixels[at] << 16))


def is_background(frame, index, background):
    at = index * 3
    return (frame.pixels[at + 2] == background[0]
            and frame.pixels[at + 1] == background[1]
            and frame.pixels[at] == background[2])


def is_prop_id(frame, index):
    # encodeEntityId writes {id/255, 0, 0, 1} in shader order; the BMP stores
    # B,G,R, so a prop pixel is file bytes (0, 0, id) with id >= 1.
    at = index * 3
    return frame.pixels[at] == 0 and frame.pixels[at + 1] == 0 and frame.pixels[at + 2] > 0


def is_unexplained(hole, index):
    """True for palette values 0 and 4 (world-geometry-hole-account.py:543-562).

    read_bmp keeps the file's B,G,R order; the palette entry is (r,g,b)."""
    at = index * 3
    return (hole.pixels[at + 2], hole.pixels[at + 1], hole.pixels[at]) in UNEXPLAINED_COLOURS


def main(argv):
    parser = argparse.ArgumentParser(
        description="Join the Step A skipped-face dump and the two id images to the hole mask.")
    parser.add_argument("--probe", required=True, help="world_hole_classify_probe --out CSV")
    parser.add_argument("--hole-account", required=True, help="world-geometry-hole-account.py output")
    parser.add_argument("--hole-mask", help="hole-mask.bmp from the same hole account run")
    parser.add_argument("--skipped-ids", help="skipped-ids.bmp (--world-geometry skipped --world-face-id)")
    parser.add_argument("--prop-ids", help="prop-ids.bmp (--world-prop-id)")
    parser.add_argument("--background", help="override the measured clear colour as R,G,B")
    parser.add_argument("--invisible-classes",
                        default="trigger_*,func_respawnroom,func_nobuild,func_nogrenades,func_regenerate",
                        help="comma list of never-visible brush classes; their skipped faces "
                             "count as true_bsp_void, not skipped-brush")
    parser.add_argument("--out", help="report path (default stdout)")
    args = parser.parse_args(argv)

    try:
        rows, face_info = parse_probe(args.probe)
    except OSError as error:
        print("JOIN status=ERROR reason=%s" % error)
        return 2
    try:
        totals, seam_faces, account_background = parse_hole_account(args.hole_account)
    except OSError as error:
        print("JOIN status=ERROR reason=%s" % error)
        return 2
    by_reason = census(rows)

    frames = {}
    try:
        if args.hole_mask:
            frames["hole-mask"] = read_bmp(args.hole_mask)
        if args.skipped_ids:
            frames["skipped-ids"] = read_bmp(args.skipped_ids)
        if args.prop_ids:
            frames["prop-ids"] = read_bmp(args.prop_ids)
    except ValueError as error:
        print("JOIN status=ERROR reason=%s" % error)
        return 2

    try:
        background = parse_background(args.background) if args.background else account_background
    except ValueError as error:
        print("JOIN status=ERROR reason=%s" % error)
        return 2

    lines = []
    unexplained_total = totals.get("unexplained")
    lines.append("JOIN unexplained=%s seamFaces=%d probeRows=%d"
                 % ("UNATTRIBUTED" if unexplained_total is None else unexplained_total,
                    len(seam_faces), len(rows)))

    # ---- pixel attribution ------------------------------------------------
    unavailable = None
    unexplained_pixels = None
    if "hole-mask" not in frames:
        unavailable = "needs-hole-mask"
    elif "skipped-ids" not in frames:
        unavailable = "needs-skipped-ids"
    elif "prop-ids" not in frames:
        unavailable = "needs-prop-ids"
    elif background is None:
        # The account prints it; without it the skipped no-hit test would need a
        # hard-coded clear colour, which this tool refuses to invent.
        unavailable = "needs-background-clear-colour"

    if unavailable is None:
        hole = frames["hole-mask"]
        skipped = frames["skipped-ids"]
        prop = frames["prop-ids"]
        size = (hole.width, hole.height)
        if (skipped.width, skipped.height) != size or (prop.width, prop.height) != size:
            print("JOIN status=ERROR reason=id images are %dx%d/%dx%d, hole mask is %dx%d"
                  % (skipped.width, skipped.height, prop.width, prop.height, size[0], size[1]))
            return 2
        # A frame of the clear colour is not evidence that no face was dropped:
        # it is also what a run that forgot collectSkippedForAudit produces. The
        # probe dump says dropped faces exist, so the two instruments contradict
        # each other and no pixel may be called true_bsp_void.
        skipped_draws = any(
            not is_background(skipped, index, background)
            for index in range(skipped.width * skipped.height))
        if rows and not skipped_draws:
            unavailable = ("skipped-ids-draws-nothing-but-probe-has-%d-rows" % len(rows))

    if unavailable is None:
        unexplained_pixels = 0
        bucket_pixels = {bucket: 0 for bucket in BUCKETS}
        class_pixels = {}
        unattributed = {}
        overlap = 0
        invisible_hits = 0
        invisible = [p.strip() for p in args.invisible_classes.split(",") if p.strip()]
        for index in range(hole.width * hole.height):
            if not is_unexplained(hole, index):
                continue
            unexplained_pixels += 1
            skip_hit = not is_background(skipped, index, background)
            prop_hit = is_prop_id(prop, index)
            if skip_hit and prop_hit:
                overlap += 1
            if skip_hit:
                face = decode_face_id(skipped, index)
                info = face_info.get(face)
                if info is None:
                    reason = ("skipped-face-%d-has-conflicting-probe-rows" % face
                              if face in face_info else "skipped-face-%d-not-in-probe-dump" % face)
                    unattributed[reason] = unattributed.get(reason, 0) + 1
                    continue
                reason_name, class_name = info
                if reason_name == "skipped-brush" and is_invisible_class(class_name, invisible):
                    # An invisible trigger/respawn volume is not visible geometry;
                    # it cannot explain a pixel the world pass left empty.
                    bucket = "true_bsp_void"
                    invisible_hits += 1
                elif reason_name == "skipped-brush":
                    bucket = "skipped-brush"
                elif reason_name in ("nodraw", "hint-skip"):
                    bucket = "nodraw|hint-skip"
                else:
                    # The parser emits only the three reasons above
                    # (bsp_map.cpp:1250, :1302). Anything else is not a bucket
                    # this tool may invent, so it is reported, not guessed.
                    reason = "skipped-face-%d-unknown-probe-reason-%s" % (face, reason_name)
                    unattributed[reason] = unattributed.get(reason, 0) + 1
                    continue
                bucket_pixels[bucket] += 1
                per_class = class_pixels.setdefault(bucket, {})
                per_class[class_name] = per_class.get(class_name, 0) + 1
            elif prop_hit:
                bucket_pixels["prop_static"] += 1
            else:
                bucket_pixels["true_bsp_void"] += 1
        if unexplained_total is not None and unexplained_total != unexplained_pixels:
            # The mask and the text are two instruments of one run. If they
            # disagree, the pixel assignment is about a different population
            # than the one being explained, so it is not published.
            print("JOIN status=ERROR reason=hole-mask unexplained=%d but account says %d"
                  % (unexplained_pixels, unexplained_total))
            return 2
        lines.append("JOIN artifacts holeMask=%s skippedIds=%s propIds=%s size=%dx%d background=(%d,%d,%d)"
                     % (hole.path, skipped.path, prop.path, hole.width, hole.height,
                        background[0], background[1], background[2]))
        lines.append("JOIN unexplainedPixels=%d invisibleVolumePixels=%d" % (unexplained_pixels, invisible_hits))
    else:
        bucket_pixels = {bucket: None for bucket in BUCKETS}
        class_pixels = {}
        unattributed = {}
        overlap = None
        lines.append("JOIN unexplainedPixels=UNATTRIBUTED reason=%s" % unavailable)
        if "hole-mask" not in frames:
            lines.append("JOIN missing=hole-mask source=world-geometry-hole-account.py writes it beside "
                         "empty-mask.bmp (world-geometry-hole-account.py:563-567)")
        if "skipped-ids" not in frames:
            lines.append("JOIN missing=skipped-ids source=needs a --world-geometry skipped "
                         "--world-face-id capture at the hole-check camera")
        if "prop-ids" not in frames:
            lines.append("JOIN missing=prop-ids source=needs a --world-prop-id capture at the same camera")
        if "hole-mask" in frames and background is None:
            lines.append("JOIN missing=background source=hole-account.txt has no measured clear colour; "
                         "pass --background R,G,B")

    # ---- the four buckets --------------------------------------------------
    lines.append("JOIN bucket=name faces triangles seamFacesMatched pixels")
    for bucket in BUCKETS:
        item = by_reason.get(bucket)
        faces = len(item["faces"]) if item else 0
        triangles = item["triangles"] if item else 0
        matched = sorted(item["faces"].intersection(seam_faces)) if item else []
        pixels = "UNATTRIBUTED" if bucket_pixels.get(bucket) is None else bucket_pixels[bucket]
        reason = ""
        if bucket == "prop_static":
            reason = " reason=" + ("prop-id pixels are not faces in the probe dump"
                                   if pixels != "UNATTRIBUTED" else unavailable or "unavailable")
        elif bucket == "true_bsp_void":
            reason = " reason=" + ("residual: unexplained minus skipped/prop hits"
                                   if pixels != "UNATTRIBUTED" else unavailable or "unavailable")
        lines.append("BUCKET name=%s faces=%d triangles=%d seamFacesMatched=%d pixels=%s%s"
                     % (bucket, faces, triangles, len(matched), pixels, reason))
        if matched:
            lines.append("BUCKET_FACES name=%s seamMatched=%s"
                         % (bucket, ",".join(str(value) for value in matched)))
    # Per-class pixel counts where a class is available. The BSP-side face rows
    # still name every dropped class even when no pixel was attributed to it.
    for bucket in ("skipped-brush", "nodraw|hint-skip"):
        item = by_reason.get(bucket)
        classes = item["classes"] if item else {}
        pixel_classes = class_pixels.get(bucket, {})
        for class_name in sorted(set(classes) | set(pixel_classes)):
            entry = classes.get(class_name, {"faces": set(), "triangles": 0})
            pixels = pixel_classes.get(class_name, 0) if bucket_pixels.get(bucket) is not None else None
            lines.append("BUCKET_CLASS name=%s className=%s faces=%d triangles=%d pixels=%s"
                         % (bucket, class_name, len(entry["faces"]), entry["triangles"],
                            "UNATTRIBUTED" if pixels is None else pixels))
    if unavailable is None:
        for reason, count in sorted(unattributed.items()):
            lines.append("JOIN unattributed pixels=%d reason=%s" % (count, reason))
        lines.append("JOIN overlap skippedAndProp=%d (skipped wins the bucket)" % overlap)
        lines.append("JOIN done=1 buckets=%d unattributed=%d"
                     % (sum(bucket_pixels.values()), sum(unattributed.values())))
    else:
        lines.append("JOIN done=0 reason=%s true_bsp_void_requires_both_id_images_and_the_mask" % unavailable)

    text = "\n".join(lines) + "\n"
    if args.out:
        with open(args.out, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(text)
        print("JOIN report=%s" % args.out)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
