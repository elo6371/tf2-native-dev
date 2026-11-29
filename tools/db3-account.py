#!/usr/bin/env python3
"""DB-3 brush accountancy: read one native trace and prove the brush accounts balance.

Why this exists: before DB-3 a trace said "refused: 73" and nothing said what those
73 models were. With DB-3 every brush model and every brush face lands in exactly
one bucket, and this script recomputes each bucket from the trace's own rows and
compares it with the counters the product printed. A mismatch is a FAIL, never a
tolerance: the whole point of the task is that the numbers add up exactly.

Checks (each has an id so a mutation can name what it broke):
  A1  the summary line appears exactly once and parses
  A2  the four ledger lines (models, refused, faces, legacy) appear exactly once each
  A3  every ledger line the product printed says balance=pass
  A4  refused rows: total models = dynamic rows + dynamic-off rows + nodraw rows + unknown rows
  A5  ledger models line agrees with the rows (and with A4)
  A6  ledger refused line agrees with the rows
  A7  ledger faces line agrees with the rows
  A8  faces: brushFaces = facesDrawn + facesSkipped + sum(dynamic row faces)
  A9  facesSkipped = nodraw row faces + dynamic-off row faces
  A10 ledger faces nodraw = nodraw row faces
  A11 census rows: sum(models) and sum(faces) per reason equal the row totals
  A12 a class appears in at most one reason bucket
  A13 legacy reading, on BOTH arms: skippedMoving = dynamic-off + nodraw + unknownNamed and
      skippedUnknown = unknown - unknownNamed, where unknownNamed is derived from the rows
      (a refusal whose class is unrecognised but whose entity HAD a name). Before DB-3 the
      two legacy buckets were decided by name presence, and DB-3 R2(a) keeps that rule, so
      this is the identity that explains the pre-DB-3 number (73/67 off, 47/49 on) instead
      of moving it. unknownNamed is 0 on both pinned maps.
  A14 no refused row still says reason=moving (pre-DB-3 token)
  A15 the dynamic header face total is NOT compared with the dynamic row face sum: the
      header counts faces that reached the triangle buffer and the row says what the
      model owns (S1 baseline section 5, trap a). Recorded, never asserted equal.
  A16 with --arms: every pinned number and every per-class model/face pair matches exactly
  A17 the legacy ledger line agrees with the rows: nodrawScopeFiltered = nodraw = nodraw rows,
      dynamicOff = dynamic-off rows, unknown = unknown rows, unknownNamed = named unknown rows,
      skippedMoving = the summary's, skippedUnknown = unknown - unknownNamed; and the line's own
      numbers balance, so a fabricated skip is caught by recomputation, not by trusting it

Usage:
  python db3-account.py --trace <trace, LF or CRLF> [--switch on|off] [--arm up-off]
                        [--arms db3-arms-20261127.json] [--quiet]
  python db3-account.py --selftest
Exit: 0 PASS, 1 FAIL, 2 usage / unreadable input.
Exactly one verdict line is printed: DB3-ACCOUNT=... or DB3-ACCOUNT-SELFTEST=...
"""
import argparse
import json
import os
import re
import sys

REASONS = ("dynamic-off", "nodraw-clip", "unknown-class")

RE_SUMMARY = re.compile(
    r"gpu: world brush models total=(\d+) drawn=(\d+) skippedMoving=(\d+) "
    r"skippedUnknown=(\d+) facesDrawn=(\d+) facesSkipped=(\d+) worldFaces=(\d+) "
    r"brushFaces=(\d+)")
RE_LEDGER_MODELS = re.compile(
    r"gpu: world brush ledger models total=(\d+) drawn=(\d+) dynamic=(\d+) "
    r"dynamicOff=(\d+) nodraw=(\d+) unknown=(\d+) balance=(pass|FAIL)")
RE_LEDGER_REFUSED = re.compile(
    r"gpu: world brush ledger refused rows=(\d+) dynamicOff=(\d+) nodraw=(\d+) "
    r"unknown=(\d+) balance=(pass|FAIL)")
RE_LEDGER_FACES = re.compile(
    r"gpu: world brush ledger faces brush=(\d+) drawn=(\d+) skipped=(\d+) "
    r"dynamicRows=(\d+) nodraw=(\d+) balance=(pass|FAIL)")
RE_LEDGER_LEGACY = re.compile(
    r"gpu: world brush ledger legacy skippedMoving=(\d+) skippedUnknown=(\d+) "
    r"dynamicOff=(\d+) nodrawScopeFiltered=(\d+) nodraw=(\d+) unknown=(\d+) "
    r"unknownNamed=(\d+) balance=(pass|FAIL)")
RE_REFUSED_ROW = re.compile(
    r"gpu: world brush model refused class=(\S+) model=\*\d+ entity=-?\d+ "
    r"firstface=-?\d+ faces=(\d+) reason=(\S+)")
RE_DYNAMIC_ROW = re.compile(
    r"gpu: world brush dynamic model=\*\d+ entity=-?\d+ class=(\S+) "
    r"firstface=-?\d+ faces=(\d+) triangles=(\d+)")
RE_CENSUS_ROW = re.compile(
    r"gpu: world brush refused class=(\S+) models=(\d+) faces=(\d+) reason=(\S+)")

# --- DB-3 S1 pins (2026-11-27). Source: evidence/E/DB/db3-baseline-20261127/LEDGER.txt
# and each arm's meta.txt frame sha. These are the numbers DB-3 must still print;
# the off arms keep the pre-DB-3 skippedMoving reading on purpose (A13).
PINS = {
    "up-off": {
        "map": "pl_upward_f12", "tick": 1200, "switch": "off",
        "summary": dict(total=173, drawn=100, skippedMoving=73, skippedUnknown=0,
                        facesDrawn=1182, facesSkipped=476, worldFaces=13497, brushFaces=1658),
        "dynamic": {},
        "dynamic-off": {"func_door": (14, 84), "func_respawnroomvisualizer": (8, 8),
                        "func_physbox_multiplayer": (4, 24)},
        "nodraw-clip": {"func_nobuild": (17, 102), "trigger_multiple": (10, 63),
                        "func_regenerate": (8, 48), "func_respawnroom": (4, 89),
                        "trigger_hurt": (3, 18), "func_nogrenades": (2, 22),
                        "trigger_once": (1, 6), "trigger_capture_area": (1, 6),
                        "dispenser_touch_trigger": (1, 6)},
        "unknown-class": {},
        "frame_sha256": "87eed5d14489add4557d3f124086a7d02ddc914e8c067e8c4fc95a8f67d707e7",
    },
    "up-on": {
        "map": "pl_upward_f12", "tick": 1200, "switch": "on",
        "summary": dict(total=173, drawn=100, skippedMoving=47, skippedUnknown=0,
                        facesDrawn=1182, facesSkipped=360, worldFaces=13497, brushFaces=1658),
        "dynamic": {"func_door": (14, 84), "func_respawnroomvisualizer": (8, 8),
                    "func_physbox_multiplayer": (4, 24)},
        "dynamic-off": {},
        "nodraw-clip": {"func_nobuild": (17, 102), "trigger_multiple": (10, 63),
                        "func_regenerate": (8, 48), "func_respawnroom": (4, 89),
                        "trigger_hurt": (3, 18), "func_nogrenades": (2, 22),
                        "trigger_once": (1, 6), "trigger_capture_area": (1, 6),
                        "dispenser_touch_trigger": (1, 6)},
        "unknown-class": {},
        "frame_sha256": "87eed5d14489add4557d3f124086a7d02ddc914e8c067e8c4fc95a8f67d707e7",
    },
    "sw-off": {
        "map": "cp_snakewater_final1", "tick": 63000, "switch": "off",
        "summary": dict(total=153, drawn=86, skippedMoving=67, skippedUnknown=0,
                        facesDrawn=3246, facesSkipped=386, worldFaces=12471, brushFaces=3632),
        "dynamic": {},
        "dynamic-off": {"func_door": (10, 60), "func_respawnroomvisualizer": (8, 8)},
        "nodraw-clip": {"func_respawnroom": (16, 120), "trigger_multiple": (10, 60),
                        "func_nobuild": (8, 48), "func_regenerate": (7, 42),
                        "trigger_capture_area": (5, 30), "func_dustmotes": (1, 6),
                        "func_achievement": (1, 6), "trigger_hurt": (1, 6)},
        "unknown-class": {},
        "frame_sha256": "6a74e44df380316aed77b93860e69907a452948fd66416d020224b032eb8b370",
    },
    "sw-on": {
        "map": "cp_snakewater_final1", "tick": 63000, "switch": "on",
        "summary": dict(total=153, drawn=86, skippedMoving=49, skippedUnknown=0,
                        facesDrawn=3246, facesSkipped=318, worldFaces=12471, brushFaces=3632),
        "dynamic": {"func_door": (10, 60), "func_respawnroomvisualizer": (8, 8)},
        "dynamic-off": {},
        "nodraw-clip": {"func_respawnroom": (16, 120), "trigger_multiple": (10, 60),
                        "func_nobuild": (8, 48), "func_regenerate": (7, 42),
                        "trigger_capture_area": (5, 30), "func_dustmotes": (1, 6),
                        "func_achievement": (1, 6), "trigger_hurt": (1, 6)},
        "unknown-class": {},
        "frame_sha256": "6a74e44df380316aed77b93860e69907a452948fd66416d020224b032eb8b370",
    },
}


class Ledger(object):
    """Parsed trace facts: counters, per-class row maps, structural defects."""

    def __init__(self, text, switch=None):
        self.switch = switch
        self.summary = None
        self.summary_lines = 0
        self.ledger_models = None
        self.ledger_models_lines = 0
        self.ledger_refused = None
        self.ledger_refused_lines = 0
        self.ledger_faces = None
        self.ledger_faces_lines = 0
        self.ledger_legacy = None
        self.ledger_legacy_lines = 0
        self.dynamic = {}
        self.refused = {}          # reason -> {class: [models, faces]}
        self.census = {}           # reason -> {class: [models, faces]}
        self.moving_rows = 0
        for lane in REASONS:
            self.refused[lane] = {}
            self.census[lane] = {}
        for raw in text.split("\n"):
            if "gpu: world brush" not in raw:
                continue
            m = RE_SUMMARY.search(raw)
            if m:
                self.summary_lines += 1
                self.summary = dict(zip(
                    ("total", "drawn", "skippedMoving", "skippedUnknown",
                     "facesDrawn", "facesSkipped", "worldFaces", "brushFaces"),
                    [int(v) for v in m.groups()]))
                continue
            m = RE_LEDGER_MODELS.search(raw)
            if m:
                self.ledger_models_lines += 1
                g = m.groups()
                self.ledger_models = dict(zip(
                    ("total", "drawn", "dynamic", "dynamicOff", "nodraw", "unknown"),
                    [int(v) for v in g[:6]]))
                self.ledger_models["balance"] = g[6]
                continue
            m = RE_LEDGER_REFUSED.search(raw)
            if m:
                self.ledger_refused_lines += 1
                g = m.groups()
                self.ledger_refused = dict(zip(
                    ("rows", "dynamicOff", "nodraw", "unknown"), [int(v) for v in g[:4]]))
                self.ledger_refused["balance"] = g[4]
                continue
            m = RE_LEDGER_FACES.search(raw)
            if m:
                self.ledger_faces_lines += 1
                g = m.groups()
                self.ledger_faces = dict(zip(
                    ("brush", "drawn", "skipped", "dynamicRows", "nodraw"),
                    [int(v) for v in g[:5]]))
                self.ledger_faces["balance"] = g[5]
                continue
            m = RE_LEDGER_LEGACY.search(raw)
            if m:
                self.ledger_legacy_lines += 1
                g = m.groups()
                self.ledger_legacy = dict(zip(
                    ("skippedMoving", "skippedUnknown", "dynamicOff", "nodrawScopeFiltered",
                     "nodraw", "unknown", "unknownNamed"), [int(v) for v in g[:7]]))
                self.ledger_legacy["balance"] = g[7]
                continue
            m = RE_REFUSED_ROW.search(raw)
            if m:
                cls, faces, reason = m.group(1), int(m.group(2)), m.group(3)
                if reason == "moving":
                    self.moving_rows += 1
                    continue
                if reason not in self.refused:
                    self.moving_rows += 1     # unknown token: counted as a defect
                    continue
                slot = self.refused[reason].setdefault(cls, [0, 0])
                slot[0] += 1
                slot[1] += faces
                continue
            m = RE_DYNAMIC_ROW.search(raw)
            if m:
                cls, faces = m.group(1), int(m.group(2))
                slot = self.dynamic.setdefault(cls, [0, 0])
                slot[0] += 1
                slot[1] += faces
                continue
            m = RE_CENSUS_ROW.search(raw)
            if m:
                cls, models, faces, reason = m.group(1), int(m.group(2)), int(m.group(3)), m.group(4)
                if reason not in self.census:
                    self.moving_rows += 1
                    continue
                slot = self.census[reason].setdefault(cls, [0, 0])
                slot[0] += models
                slot[1] += faces

    # ---- row-derived totals
    def bucket(self, lane):
        return sum(v[0] for v in self.refused[lane].values())

    def bucket_faces(self, lane):
        return sum(v[1] for v in self.refused[lane].values())

    def census_total(self, lane):
        return sum(v[0] for v in self.census[lane].values())

    def census_faces(self, lane):
        return sum(v[1] for v in self.census[lane].values())

    def dynamic_models(self):
        return sum(v[0] for v in self.dynamic.values())

    def dynamic_faces(self):
        return sum(v[1] for v in self.dynamic.values())

    def refused_rows(self):
        return sum(self.bucket(lane) for lane in REASONS)


def check(led, pins=None, switch=None):
    """Return a list of (check_id, message) failures. Empty list = balanced."""
    f = []

    def fail(cid, msg):
        f.append((cid, msg))

    if led.summary_lines != 1:
        fail("A1", "expected exactly 1 'gpu: world brush models total=' line, saw %d"
             % led.summary_lines)
        return f, None
    s = led.summary
    for cid, lines, got in (("A2", led.ledger_models_lines, "ledger models"),
                            ("A2", led.ledger_refused_lines, "ledger refused"),
                            ("A2", led.ledger_faces_lines, "ledger faces"),
                            ("A2", led.ledger_legacy_lines, "ledger legacy")):
        if lines != 1:
            fail(cid, "expected exactly 1 '%s' line, saw %d" % (got, lines))
    if f:
        return f, None
    for cid, block in (("A3", led.ledger_models), ("A3", led.ledger_refused),
                       ("A3", led.ledger_faces), ("A3", led.ledger_legacy)):
        if block["balance"] != "pass":
            fail(cid, "the product printed a ledger line with balance=%s" % block["balance"])

    dyn = led.dynamic_models()
    off = led.bucket("dynamic-off")
    nod = led.bucket("nodraw-clip")
    unk = led.bucket("unknown-class")

    if s["total"] != s["drawn"] + dyn + off + nod + unk:
        fail("A4", "total=%d != drawn=%d + dynamic=%d + dynamicOff=%d + nodraw=%d + unknown=%d = %d"
             % (s["total"], s["drawn"], dyn, off, nod, unk,
                s["drawn"] + dyn + off + nod + unk))
    if s["total"] != s["drawn"] + off + nod + unk and dyn == 0:
        pass   # covered by A4

    lm = led.ledger_models
    want_models = dict(total=s["total"], drawn=s["drawn"], dynamic=dyn,
                       dynamicOff=off, nodraw=nod, unknown=unk)
    for key, value in want_models.items():
        if lm[key] != value:
            fail("A5", "ledger models %s=%d, rows say %d" % (key, lm[key], value))

    lr = led.ledger_refused
    want_refused = dict(rows=led.refused_rows(), dynamicOff=off, nodraw=nod, unknown=unk)
    for key, value in want_refused.items():
        if lr[key] != value:
            fail("A6", "ledger refused %s=%d, rows say %d" % (key, lr[key], value))

    lf = led.ledger_faces
    if lf["brush"] != s["brushFaces"]:
        fail("A7", "ledger faces brush=%d, summary brushFaces=%d" % (lf["brush"], s["brushFaces"]))
    if lf["drawn"] != s["facesDrawn"]:
        fail("A7", "ledger faces drawn=%d, summary facesDrawn=%d" % (lf["drawn"], s["facesDrawn"]))
    if lf["skipped"] != s["facesSkipped"]:
        fail("A7", "ledger faces skipped=%d, summary facesSkipped=%d"
             % (lf["skipped"], s["facesSkipped"]))
    if lf["dynamicRows"] != led.dynamic_faces():
        fail("A7", "ledger faces dynamicRows=%d, dynamic rows sum to %d"
             % (lf["dynamicRows"], led.dynamic_faces()))

    if s["brushFaces"] != s["facesDrawn"] + s["facesSkipped"] + led.dynamic_faces():
        fail("A8", "brushFaces=%d != facesDrawn=%d + facesSkipped=%d + dynamic row faces=%d"
             % (s["brushFaces"], s["facesDrawn"], s["facesSkipped"], led.dynamic_faces()))

    nod_f = led.bucket_faces("nodraw-clip")
    off_f = led.bucket_faces("dynamic-off")
    if s["facesSkipped"] != nod_f + off_f:
        fail("A9", "facesSkipped=%d != nodraw row faces=%d + dynamic-off row faces=%d"
             % (s["facesSkipped"], nod_f, off_f))

    if lf["nodraw"] != nod_f:
        fail("A10", "ledger faces nodraw=%d, nodraw rows sum to %d" % (lf["nodraw"], nod_f))

    for lane in REASONS:
        row_models, row_faces = led.bucket(lane), led.bucket_faces(lane)
        cen_models, cen_faces = led.census_total(lane), led.census_faces(lane)
        if (row_models, row_faces) != (cen_models, cen_faces):
            fail("A11", "reason=%s rows say %d models/%d faces, census says %d/%d"
                 % (lane, row_models, row_faces, cen_models, cen_faces))
        if set(led.refused[lane]) != set(led.census[lane]):
            fail("A11", "reason=%s rows and census name different classes: rows=%s census=%s"
                 % (lane, sorted(led.refused[lane]), sorted(led.census[lane])))

    seen = {}
    for lane in REASONS:
        for cls in led.refused[lane]:
            if cls in seen:
                fail("A12", "class %s is in reason=%s and reason=%s" % (cls, seen[cls], lane))
            seen[cls] = lane

    sw = switch if switch is not None else led.switch
    # A13: the legacy field keeps its pre-DB-3 reading on both arms. Before DB-3 the
    # two buckets were decided by NAME PRESENCE: a refusal whose entity carried a
    # class name counted in skippedMoving even if no whitelist knew the class, and a
    # nameless refusal counted in skippedUnknown. That is why the identity carries a
    # third term, and why the checker derives it from the rows instead of trusting a
    # number the product printed:
    #   skippedMoving  = dynamicOff + nodraw + unknownNamed
    #   skippedUnknown = unknown - unknownNamed
    # On the two pinned maps unknownNamed is 0, so the pinned numbers are unchanged.
    named_unknown = sum(v[0] for cls, v in led.refused["unknown-class"].items()
                        if cls != "(none)")
    if s["skippedMoving"] != off + nod + named_unknown:
        fail("A13", "switch %s: skippedMoving=%d != dynamicOff=%d + nodraw=%d + unknownNamed=%d"
             % (sw, s["skippedMoving"], off, nod, named_unknown))
    if s["skippedUnknown"] != unk - named_unknown:
        fail("A13", "skippedUnknown=%d != unknown rows=%d - unknownNamed=%d"
             % (s["skippedUnknown"], unk, named_unknown))

    ll = led.ledger_legacy
    if ll["skippedMoving"] != s["skippedMoving"]:
        fail("A17", "ledger legacy skippedMoving=%d, summary says %d"
             % (ll["skippedMoving"], s["skippedMoving"]))
    if ll["skippedUnknown"] != unk - named_unknown:
        fail("A17", "ledger legacy skippedUnknown=%d, unknown rows say %d - unknownNamed=%d"
             % (ll["skippedUnknown"], unk, named_unknown))
    if ll["dynamicOff"] != off:
        fail("A17", "ledger legacy dynamicOff=%d, dynamic-off rows say %d"
             % (ll["dynamicOff"], off))
    if ll["nodrawScopeFiltered"] != nod:
        fail("A17", "ledger legacy nodrawScopeFiltered=%d, nodraw rows say %d"
             % (ll["nodrawScopeFiltered"], nod))
    if ll["nodraw"] != nod:
        fail("A17", "ledger legacy nodraw=%d, nodraw rows say %d" % (ll["nodraw"], nod))
    if ll["unknown"] != unk:
        fail("A17", "ledger legacy unknown=%d, unknown rows say %d" % (ll["unknown"], unk))
    if ll["unknownNamed"] != named_unknown:
        fail("A17", "ledger legacy unknownNamed=%d, named unknown rows say %d"
             % (ll["unknownNamed"], named_unknown))
    # The printed balance is checked rather than trusted: the same identity, computed
    # from the numbers on the line itself, must hold.
    if ll["skippedMoving"] != ll["dynamicOff"] + ll["nodrawScopeFiltered"] + ll["unknownNamed"]:
        fail("A17", "ledger legacy line does not balance: skippedMoving=%d != %d+%d+%d"
             % (ll["skippedMoving"], ll["dynamicOff"], ll["nodrawScopeFiltered"],
                ll["unknownNamed"]))

    if led.moving_rows:
        fail("A14", "%d refused row(s) still carry reason=moving or an unknown reason token; "
                    "a pre-DB-3 trace cannot name its refusals" % led.moving_rows)

    if pins is not None:
        for key, value in pins["summary"].items():
            if s[key] != value:
                fail("A16", "summary %s=%d, pin says %d" % (key, s[key], value))
        for lane in ("dynamic", "dynamic-off", "nodraw-clip", "unknown-class"):
            rows = led.dynamic if lane == "dynamic" else led.refused[lane]
            expect = {k: list(v) for k, v in pins[lane].items()}
            got = {k: list(v) for k, v in rows.items()}
            if got != expect:
                missing = {k: v for k, v in expect.items() if got.get(k) != v}
                extra = {k: v for k, v in got.items() if k not in expect}
                fail("A16", "%s census differs from pin: wrong/missing=%s unexpected=%s"
                     % (lane, missing, extra))
        if pins.get("switch") not in (None, sw):
            fail("A16", "arm is pinned for switch=%s, this trace was read as switch=%s"
                 % (pins["switch"], sw))

    header_vs_rows = (s["skippedMoving"], led.dynamic_faces())   # A15: recorded, never asserted
    return f, header_vs_rows


def run(trace_path, arm=None, switch=None, quiet=False):
    with open(trace_path, "rb") as handle:
        text = handle.read().decode("utf-8", "replace").replace("\r\n", "\n")
    pins = PINS.get(arm) if arm else None
    if arm and pins is None:
        print("DB3-ACCOUNT=FAIL arm=%s unknown arm name (known: %s)"
              % (arm, ", ".join(sorted(PINS))))
        return 1
    if switch is None and pins is not None:
        switch = pins["switch"]
    led = Ledger(text, switch=switch)
    failures, _ = check(led, pins=pins, switch=switch)
    label = arm or os.path.basename(trace_path)
    if not quiet:
        s = led.summary or {}
        print("trace=%s arm=%s switch=%s" % (trace_path, label, switch))
        if led.summary:
            print("summary total=%d drawn=%d skippedMoving=%d skippedUnknown=%d "
                  "facesDrawn=%d facesSkipped=%d brushFaces=%d"
                  % (s["total"], s["drawn"], s["skippedMoving"], s["skippedUnknown"],
                     s["facesDrawn"], s["facesSkipped"], s["brushFaces"]))
        print("rows refused=%d dynamic=%d buckets dynamicOff=%d nodraw=%d unknown=%d"
              % (led.refused_rows(), led.dynamic_models(), led.bucket("dynamic-off"),
                 led.bucket("nodraw-clip"), led.bucket("unknown-class")))
        print("faces refused=%d dynamic=%d dynamicOff=%d nodraw=%d"
              % (0, led.dynamic_faces(), led.bucket_faces("dynamic-off"),
                 led.bucket_faces("nodraw-clip")))
        for lane in REASONS:
            for cls in sorted(led.refused[lane]):
                print("  %-16s %-28s models=%d faces=%d"
                      % (lane, cls, led.refused[lane][cls][0], led.refused[lane][cls][1]))
    for cid, msg in failures:
        print("FAIL %s: %s" % (cid, msg))
    if failures:
        print("DB3-ACCOUNT=FAIL arm=%s reasons=%d" % (label, len(failures)))
        return 1
    print("DB3-ACCOUNT=PASS arm=%s checks=16" % label)
    return 0


# ---------------------------------------------------------------- self test
def synth(arm):
    """A trace shaped exactly as DB-3 S3 prints one, from the pinned arm's own rows."""
    pins = PINS[arm]
    s = pins["summary"]
    lines = []

    def split_rows(models, faces):
        """Spread a class's faces over its rows without losing a remainder."""
        if models <= 0:
            return []
        base, extra = divmod(faces, models)
        return [base + (1 if index < extra else 0) for index in range(models)]

    for lane in REASONS:
        for cls, (models, faces) in pins[lane].items():
            for row_faces in split_rows(models, faces):
                lines.append("1.0 gpu: world brush model refused class=%s model=*%d entity=%d "
                             "firstface=0 faces=%d reason=%s"
                             % (cls, 1, 1, row_faces, lane))
    for cls, (models, faces) in pins["dynamic"].items():
        for row_faces in split_rows(models, faces):
            lines.append("1.0 gpu: world brush dynamic model=*%d entity=%d class=%s firstface=0 "
                         "faces=%d triangles=0 firsttriangle=0 bounds=(0,0,0)..(0,0,0)"
                         % (1, 1, cls, row_faces))
    lines.append("1.0 gpu: world brush models total=%d drawn=%d skippedMoving=%d skippedUnknown=%d "
                 "facesDrawn=%d facesSkipped=%d worldFaces=%d brushFaces=%d"
                 % (s["total"], s["drawn"], s["skippedMoving"], s["skippedUnknown"],
                    s["facesDrawn"], s["facesSkipped"], s["worldFaces"], s["brushFaces"]))
    dyn_models = sum(v[0] for v in pins["dynamic"].values())
    dyn_faces = sum(v[1] for v in pins["dynamic"].values())
    off = sum(v[0] for v in pins["dynamic-off"].values())
    nod = sum(v[0] for v in pins["nodraw-clip"].values())
    unk = sum(v[0] for v in pins["unknown-class"].values())
    for lane in REASONS:
        for cls, (models, faces) in pins[lane].items():
            lines.append("1.0 gpu: world brush refused class=%s models=%d faces=%d reason=%s"
                         % (cls, models, faces, lane))
    lines.append("1.0 gpu: world brush ledger models total=%d drawn=%d dynamic=%d dynamicOff=%d "
                 "nodraw=%d unknown=%d balance=pass"
                 % (s["total"], s["drawn"], dyn_models, off, nod, unk))
    lines.append("1.0 gpu: world brush ledger refused rows=%d dynamicOff=%d nodraw=%d unknown=%d "
                 "balance=pass" % (off + nod + unk, off, nod, unk))
    lines.append("1.0 gpu: world brush ledger faces brush=%d drawn=%d skipped=%d dynamicRows=%d "
                 "nodraw=%d balance=pass"
                 % (s["brushFaces"], s["facesDrawn"], s["facesSkipped"], dyn_faces,
                    sum(v[1] for v in pins["nodraw-clip"].values())))
    lines.append("1.0 gpu: world brush ledger legacy skippedMoving=%d skippedUnknown=%d "
                 "dynamicOff=%d nodrawScopeFiltered=%d nodraw=%d unknown=%d "
                 "unknownNamed=0 balance=pass"
                 % (s["skippedMoving"], s["skippedUnknown"], off, nod, nod, unk))
    return "\n".join(lines) + "\n"


def selftest():
    mutants = []

    def mutate(name, arm, cid, fn):
        mutants.append((name, arm, cid, fn))

    def sub(old, new):
        def apply(text):
            assert old in text, old
            return text.replace(old, new, 1)
        return apply

    mutate("ledger-total-off-by-one", "up-off", "A5",
           sub("ledger models total=173", "ledger models total=174"))
    mutate("ledger-balance-flag-flipped", "up-off", "A3",
           sub("nodraw=47 unknown=0 balance=pass", "nodraw=47 unknown=0 balance=FAIL"))
    mutate("refused-row-dropped", "up-on", "A4",
           sub("gpu: world brush model refused class=func_nobuild model=*1 entity=1 "
               "firstface=0 faces=6 reason=nodraw-clip\n", ""))
    # Flipped on both sides deliberately, so the row and its census line still agree
    # and the intent is not self-evident: 73 refused models still add up (A13 is
    # blind to a swap between the two buckets), but the ledger line printed
    # dynamicOff=26 while the rows now say 25, which is A5.
    def flip_door_row_and_census(text):
        flipped = text.replace(
            "class=func_door model=*1 entity=1 firstface=0 faces=6 reason=dynamic-off",
            "class=func_door model=*1 entity=1 firstface=0 faces=6 reason=nodraw-clip", 1)
        return flipped.replace(
            "class=func_door models=14 faces=84 reason=dynamic-off",
            "class=func_door models=14 faces=84 reason=nodraw-clip", 1)

    mutate("reason-bucket-flipped", "up-off", "A5", flip_door_row_and_census)
    mutate("census-line-dropped", "up-off", "A11",
           sub("gpu: world brush refused class=func_door models=14 faces=84 reason=dynamic-off\n", ""))
    mutate("skippedMoving-moved-to-zero-on-off-arm", "up-off", "A13",
           sub("skippedMoving=73", "skippedMoving=0"))
    mutate("legacy-skippedMoving-moved-to-zero-on-arm", "up-on", "A13",
           sub("gpu: world brush models total=173 drawn=100 skippedMoving=47",
               "gpu: world brush models total=173 drawn=100 skippedMoving=0"))
    # A named refusal the product forgot to count: the line claims two, the rows hold
    # none, so the checker -- not the product -- has to catch it.
    mutate("legacy-unknownNamed-invented", "up-off", "A17",
           sub("nodraw=47 unknown=0 unknownNamed=0",
               "nodraw=47 unknown=0 unknownNamed=2"))
    mutate("scope-counter-underreports", "up-on", "A17",
           sub("nodrawScopeFiltered=47", "nodrawScopeFiltered=40"))
    mutate("legacy-ledger-line-dropped", "up-off", "A2",
           sub("gpu: world brush ledger legacy skippedMoving=73",
               "gpu: world brush skipped legacy skippedMoving=73"))
    mutate("legacy-balance-flag-flipped", "sw-off", "A3",
           sub("nodrawScopeFiltered=49 nodraw=49 unknown=0 unknownNamed=0 balance=pass",
               "nodrawScopeFiltered=49 nodraw=49 unknown=0 unknownNamed=0 balance=FAIL"))
    mutate("legacy-reason-token", "up-off", "A14",
           sub("class=func_door model=*1 entity=1 firstface=0 faces=6 reason=dynamic-off",
               "class=func_door model=*1 entity=1 firstface=0 faces=6 reason=moving"))
    mutate("faces-skipped-inflated", "sw-on", "A9",
           sub("skippedMoving=49 skippedUnknown=0 facesDrawn=3246 facesSkipped=318",
               "skippedMoving=49 skippedUnknown=0 facesDrawn=3246 facesSkipped=320"))
    mutate("dynamic-row-duplicated", "sw-on", "A7",
           sub("gpu: world brush ledger faces brush=3632 drawn=3246 skipped=318 dynamicRows=68",
               "gpu: world brush ledger faces brush=3632 drawn=3246 skipped=318 dynamicRows=130"))

    bad = 0
    for arm in sorted(PINS):
        text = synth(arm)
        led = Ledger(text, switch=PINS[arm]["switch"])
        failures, _ = check(led, pins=PINS[arm], switch=PINS[arm]["switch"])
        if failures:
            bad += 1
            print("SELFTEST clean arm=%s unexpectedly failed: %s" % (arm, failures[:3]))
        else:
            print("selftest clean arm=%s ok" % arm)
    for name, arm, cid, fn in mutants:
        text = fn(synth(arm))
        led = Ledger(text, switch=PINS[arm]["switch"])
        failures, _ = check(led, pins=PINS[arm], switch=PINS[arm]["switch"])
        ids = sorted({c for c, _ in failures})
        if not failures:
            bad += 1
            print("SELFTEST mutant %s: DID NOT GO RED (expected %s)" % (name, cid))
        elif cid not in ids:
            bad += 1
            print("SELFTEST mutant %s: red but on %s, expected %s (%s)"
                  % (name, ids, cid, [m for c, m in failures][0]))
        else:
            print("selftest mutant %-38s red on %-4s ok" % (name, cid))
    blank = Ledger("\n", switch="on")
    failures, _ = check(blank, pins=None, switch="on")
    if not failures or failures[0][0] != "A1":
        bad += 1
        print("SELFTEST blank trace: expected A1, got %s" % failures[:2])
    else:
        print("selftest blank trace red on A1 ok")
    if bad:
        print("DB3-ACCOUNT-SELFTEST=FAIL failures=%d" % bad)
        return 1
    print("DB3-ACCOUNT-SELFTEST=PASS arms=%d mutants=%d blank=1"
          % (len(PINS), len(mutants)))
    return 0


def main(argv):
    parser = argparse.ArgumentParser(add_help=True)
    parser.add_argument("--trace")
    parser.add_argument("--arm", choices=sorted(PINS))
    parser.add_argument("--switch", choices=["on", "off"])
    parser.add_argument("--arms", help="optional JSON file of pins (replaces the built-ins)")
    parser.add_argument("--quiet", action="store_true")
    parser.add_argument("--selftest", action="store_true")
    args = parser.parse_args(argv)
    if args.selftest:
        return selftest()
    if not args.trace:
        print("DB3-ACCOUNT=FAIL no --trace and no --selftest")
        return 2
    if args.arms:
        with open(args.arms, "r", encoding="utf-8") as handle:
            data = json.load(handle)
        PINS.clear()
        for name, arm in data["arms"].items():
            converted = dict(arm)
            converted["summary"] = {k: int(v) for k, v in arm["summary"].items()}
            for lane in ("dynamic", "dynamic-off", "nodraw-clip", "unknown-class"):
                converted[lane] = {cls: tuple(pair) for cls, pair in arm.get(lane, {}).items()}
            PINS[name] = converted
    return run(args.trace, arm=args.arm, switch=args.switch, quiet=args.quiet)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
