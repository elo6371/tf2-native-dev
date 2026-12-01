#!/usr/bin/env python3
"""world-hole-classify-join -- D-21 Step 28 Step A: join the default-off
skipped-face dump to the hole account and emit the four buckets.

INPUTS
  --probe <rows.csv>          output of `world_hole_classify_probe --out`
  --hole-account <file.txt>   output of `world-geometry-hole-account.py`
  --out <file.txt>            optional; default stdout

WHAT IT CAN JOIN TODAY
  The hole account names face ids only for the SEAM of each enclosed component
  (`HOLE seamFaces count=... ids=...`, world-geometry-hole-account.py:436-496).
  Those ids are the surfaces on the other side of a sliver, so a probe row whose
  faceIndex is in that set is a dropped face the hole account already pointed
  at. The join reports those matches per bucket. It does NOT claim a pixel: the
  hole account emits no face id for the 341 `unexplained` pixels themselves,
  because `--world-face-id` only rasterizes the faces the world pass draws, and
  a pixel the world pass never drew has no id in that frame.

THE FOUR BUCKETS
  skipped-brush        probe faces/triangles by class; seam matches if any.
  nodraw|hint-skip     probe faces/triangles; seam matches if any.
  prop_static          UNATTRIBUTED. `--world-flat` does not draw static props;
                       BspStaticProp carries modelPath/origin/leafIndices but no
                       model bounds, so this tree cannot build a screen footprint
                       from the BSP alone. Needs a prop-id raster (below).
  true_bsp_void        UNATTRIBUTED residual. It is exactly
                       unexplained_pixels - (skipped-brush + nodraw|hint-skip +
                       prop_static) and the first three terms are pixels, which
                       this join does not have. Reporting it as a face count
                       would be a category error.

WHAT IS MISSING, EXACTLY (do not invent a mapping)
  1. A face-id image for DROPPED faces at the hole-check camera. The product's
     `--world-face-id` pass encodes ids only from `BspMap::triangles`; a face
     dropped at bsp_map.cpp:1179/1220 is absent from that buffer. Minimal
     addition (F-owned, main.cpp): a diagnostic pass
     `--world-geometry skipped --world-face-id` that rasterizes
     `BspMap::skippedAuditTriangles` through the SAME camera, projection and id
     encoding as `--world-face-id`, with `collectSkippedForAudit = true` set
     only for that pass.
  2. A static-prop id image at the same view. Minimal addition: a
     `--world-prop-id` diagnostic (or a per-prop id in the existing entity
     overlay pass) so a pixel can say "prop_static N" instead of being inferred
     from a model path.
  3. The capture script must write `skipped-ids.bmp` and `prop-ids.bmp` beside
     `world-ids.bmp` at the same 1280x720 camera. The hole account then reads
     those two images at every `missing and not sky_mask` pixel and assigns:
     skipped-ids hit -> bucket by probe reason+class; prop-ids hit ->
     prop_static; neither -> true_bsp_void. No coordinate list needs to be
     added to hole-account.txt; the masks it already writes are enough.

Until those images exist, every pixel-count field below is printed as
UNATTRIBUTED and the exit code is 0 (the BSP-side reading is still valid).
"""

import argparse
import csv
import re
import sys

BUCKETS = ("skipped-brush", "nodraw|hint-skip", "prop_static", "true_bsp_void")


def parse_probe(path):
    """Return rows from the probe CSV, keyed by the columns the join needs."""
    rows = []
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
            rows.append({
                "faceIndex": face,
                "modelIndex": int(row.get("modelIndex") or 0),
                "reason": (row.get("reason") or "").strip(),
                "className": (row.get("className") or "").strip() or "(unknown)",
                "surfaceFlags": (row.get("surfaceFlags") or "").strip(),
            })
    return rows


def parse_hole_account(path):
    """Pull the totals/seam face ids the existing account already emits."""
    totals = {}
    seam_faces = set()
    with open(path, encoding="utf-8", errors="replace") as handle:
        for line in handle:
            match = re.search(r"\bHOLE totals\b.*\bunexplained=(\d+)", line)
            if match:
                totals["unexplained"] = int(match.group(1))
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
    return totals, seam_faces


def census(rows):
    by_reason = {}
    for row in rows:
        reason = row["reason"]
        if reason == "skipped-brush":
            key = "skipped-brush"
        elif reason == "hint-skip":
            key = "nodraw|hint-skip"
        else:
            key = "nodraw|hint-skip"
        item = by_reason.setdefault(key, {
            "faces": set(),
            "triangles": 0,
            "classes": {},
        })
        item["faces"].add(row["faceIndex"])
        item["triangles"] += 1
        classes = item["classes"].setdefault(row["className"], {"faces": set(), "triangles": 0})
        classes["faces"].add(row["faceIndex"])
        classes["triangles"] += 1
    return by_reason


def main(argv):
    parser = argparse.ArgumentParser(description="Join the Step A skipped-face dump with the hole account.")
    parser.add_argument("--probe", required=True, help="world_hole_classify_probe --out CSV")
    parser.add_argument("--hole-account", required=True, help="world-geometry-hole-account.py output")
    parser.add_argument("--out", help="report path (default stdout)")
    args = parser.parse_args(argv)

    rows = parse_probe(args.probe)
    totals, seam_faces = parse_hole_account(args.hole_account)
    by_reason = census(rows)

    lines = []
    unexplained = totals.get("unexplained")
    lines.append("JOIN unexplained=%s seamFaces=%d probeRows=%d"
                 % ("UNATTRIBUTED" if unexplained is None else unexplained, len(seam_faces), len(rows)))
    lines.append("JOIN bucket=name faces triangles seamFacesMatched pixels")
    for bucket in BUCKETS:
        item = by_reason.get(bucket)
        if item is None:
            # prop_static and true_bsp_void are emitted below with their own
            # reason= field; do not print them twice.
            if bucket not in ("prop_static", "true_bsp_void"):
                lines.append("BUCKET name=%s faces=0 triangles=0 seamFacesMatched=0 pixels=UNATTRIBUTED"
                             % bucket)
            continue
        matched = sorted(item["faces"].intersection(seam_faces))
        lines.append("BUCKET name=%s faces=%d triangles=%d seamFacesMatched=%d pixels=UNATTRIBUTED"
                     % (bucket, len(item["faces"]), item["triangles"], len(matched)))
        if matched:
            lines.append("BUCKET_FACES name=%s seamMatched=%s"
                         % (bucket, ",".join(str(value) for value in matched)))
        for class_name in sorted(item["classes"]):
            entry = item["classes"][class_name]
            lines.append("BUCKET_CLASS name=%s className=%s faces=%d triangles=%d"
                         % (bucket, class_name, len(entry["faces"]), entry["triangles"]))

    # prop_static and true_bsp_void have no BSP-side face counts by construction.
    if "prop_static" not in by_reason:
        lines.append("BUCKET name=prop_static faces=0 triangles=0 seamFacesMatched=0 "
                     "pixels=UNATTRIBUTED reason=needs-prop-id-raster")
    if "true_bsp_void" not in by_reason:
        lines.append("BUCKET name=true_bsp_void faces=0 triangles=0 seamFacesMatched=0 "
                     "pixels=UNATTRIBUTED reason=residual-needs-three-pixel-counts")

    lines.append("JOIN missing=unexplainedPixelFaceIds "
                 "source=no diagnostic pass rasterizes BspMap::skippedAuditTriangles, "
                 "and --world-face-id covers only drawn map.triangles")
    lines.append("JOIN propose=main.cpp --world-geometry skipped --world-face-id rasterizing "
                 "skippedAuditTriangles with the same camera/projection/id encoding; "
                 "capture writes skipped-ids.bmp beside world-ids.bmp; hole-account reads it "
                 "at every missing&&!sky_mask pixel")
    lines.append("JOIN missing=propStaticPixelIds "
                 "source=BspStaticProp has no model bounds and --world-flat draws no props")
    lines.append("JOIN propose=main.cpp --world-prop-id (or per-prop id in the entity overlay) "
                 "and prop-ids.bmp at the same view")
    lines.append("JOIN done=0 true_bsp_void_requires_skipped_and_prop_pixel_counts")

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
