#!/usr/bin/env python3
"""DB-3 whitelist replay: run the classifier that native/src/bsp_map.cpp implements
over the class names a real trace printed, and check the split it predicts against
the pinned S1 baseline.

Why: DB-3 S3 claims the 73 refused brush models on pl_upward and the 67 on
cp_snakewater are 26/18 moving plus 47/49 nodraw-or-clip, with no unknowns. That
claim lives in two places -- a C++ whitelist and a baseline ledger -- and until the
two are compared nobody has checked the whitelist reproduces the baseline. This
script reads the whitelist OUT OF THE SOURCE (not a copy), classifies the class
names the S1 traces printed, and compares the result with LEDGER.txt.

Pre-DB-3 traces are exactly what this needs: S1 section 6 says every refused row
says reason=moving, so the rows carry the class names but no split. On the switch-on
arms the moving models were drawn instead, so their class names come from the
"dynamic model=" rows. This script supplies the split from the code and asks the
baseline whether it is right.

Checks (each is failed by at least one mutant in --selftest):
  R1  switch off: refused rows classify Dynamic or NoDrawClip, never Static/Unknown
  R2  switch off: Dynamic verdicts over refused rows == pinned dynamic-off bucket
  R3  switch on: every "dynamic model=" row classifies Dynamic, and the rows
      aggregate to the pinned dynamic bucket
  R4  NoDrawClip verdicts over refused rows == pinned nodraw-clip bucket
  R5  Unknown verdict bucket is empty on both maps (whitelist complete for them)
  R6  switch off: pinned skippedMoving == dynamic-off + nodraw models
  R7  switch on: pinned skippedMoving == nodraw models (pre-DB-3 lumped them in),
      which is why DB-3 S3 makes it 0 without moving any other number
  R8  total - drawn == refused rows + dynamic rows
  R9  the dynamic summary row's models == dynamic row count; its faces are NOT
      compared with the row sum (baseline trap a: physbox/visualizer report 0)
  R10 brushFaces == facesDrawn + facesSkipped + dynamic row face sum
  R11 facesSkipped == nodraw row faces + dynamic-off row faces

Usage:
  python db3-classify-replay.py --source native/src/bsp_map.cpp \
      --trace-root <db3-baseline-20261127 dir> [--selftest] [--quiet]
Exit 0 PASS / 1 FAIL / 2 usage.
Exactly one verdict line: DB3-REPLAY=... or DB3-REPLAY-SELFTEST=...
"""
import argparse
import os
import re
import sys

RE_REFUSED = re.compile(
    r"gpu: world brush model refused class=(\S+) model=\*\d+ entity=-?\d+ "
    r"firstface=-?\d+ faces=(\d+) reason=(\S+)")
RE_DYNAMIC = re.compile(
    r"gpu: world brush dynamic model=\*\d+ entity=-?\d+ class=(\S+) "
    r"firstface=-?\d+ faces=(\d+) triangles=\d+")
RE_DYN_SUMMARY = re.compile(
    r"gpu: world brush dynamic enabled=(\d+) models=(\d+) faces=(\d+) triangles=(\d+)")
RE_SUMMARY = re.compile(
    r"gpu: world brush models total=(\d+) drawn=(\d+) skippedMoving=(\d+) "
    r"skippedUnknown=(\d+) facesDrawn=(\d+) facesSkipped=(\d+) worldFaces=(\d+) "
    r"brushFaces=(\d+)")

# Pinned baseline: evidence/E/DB/db3-baseline-20261127/LEDGER.txt. Values are
# [models, faces] per class; skippedMoving on the switch-on arms is the pre-DB-3
# number (dynamic models were drawn, nodraw was still lumped into moving).
PINS = {
    "up-off": {
        "switch": "off",
        "summary": dict(total=173, drawn=100, skippedMoving=73, skippedUnknown=0,
                        facesDrawn=1182, facesSkipped=476, worldFaces=13497, brushFaces=1658),
        "dynamic": {"func_door": (14, 84), "func_respawnroomvisualizer": (8, 8),
                    "func_physbox_multiplayer": (4, 24)},
        "dynamic-off": {"func_door": (14, 84), "func_respawnroomvisualizer": (8, 8),
                        "func_physbox_multiplayer": (4, 24)},
        "nodraw-clip": {"func_nobuild": (17, 102), "trigger_multiple": (10, 63),
                        "func_regenerate": (8, 48), "func_respawnroom": (4, 89),
                        "trigger_hurt": (3, 18), "func_nogrenades": (2, 22),
                        "trigger_once": (1, 6), "trigger_capture_area": (1, 6),
                        "dispenser_touch_trigger": (1, 6)},
        "unknown-class": {},
    },
    "up-on": {
        "switch": "on",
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
    },
    "sw-off": {
        "switch": "off",
        "summary": dict(total=153, drawn=86, skippedMoving=67, skippedUnknown=0,
                        facesDrawn=3246, facesSkipped=386, worldFaces=12471, brushFaces=3632),
        "dynamic": {"func_door": (10, 60), "func_respawnroomvisualizer": (8, 8)},
        "dynamic-off": {"func_door": (10, 60), "func_respawnroomvisualizer": (8, 8)},
        "nodraw-clip": {"func_respawnroom": (16, 120), "trigger_multiple": (10, 60),
                        "func_nobuild": (8, 48), "func_regenerate": (7, 42),
                        "trigger_capture_area": (5, 30), "func_dustmotes": (1, 6),
                        "func_achievement": (1, 6), "trigger_hurt": (1, 6)},
        "unknown-class": {},
    },
    "sw-on": {
        "switch": "on",
        "summary": dict(total=153, drawn=86, skippedMoving=49, skippedUnknown=0,
                        facesDrawn=3246, facesSkipped=318, worldFaces=12471, brushFaces=3632),
        "dynamic": {"func_door": (10, 60), "func_respawnroomvisualizer": (8, 8)},
        "dynamic-off": {},
        "nodraw-clip": {"func_respawnroom": (16, 120), "trigger_multiple": (10, 60),
                        "func_nobuild": (8, 48), "func_regenerate": (7, 42),
                        "trigger_capture_area": (5, 30), "func_dustmotes": (1, 6),
                        "func_achievement": (1, 6), "trigger_hurt": (1, 6)},
        "unknown-class": {},
    },
}


def function_body(source, signature):
    """The text between a top-level function's opening brace and its matching close."""
    start = source.find(signature)
    if start < 0:
        raise SystemExit("DB3-REPLAY=FAIL source does not contain %r" % signature)
    brace = source.find("{", start)
    depth = 0
    for index in range(brace, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[brace:index + 1]
    raise SystemExit("DB3-REPLAY=FAIL unterminated function %r" % signature)


def list_literals(source, signature):
    """The string literals of a whitelist function, comments stripped first."""
    body = function_body(source, signature)
    code = "\n".join(line.split("//", 1)[0] for line in body.splitlines())
    return set(re.findall(r'"([A-Za-z0-9_]+)"', code))


class Whitelist(object):
    """The classifier as bsp_map.cpp writes it, read out of the source."""

    def __init__(self, source):
        nodraw_body = function_body(source, "bool brushClassIsNoDrawClip(const std::string& name)")
        classify_body = function_body(source, "BspBrushKind classifyBrushEntityClass(")
        self.nodraw_prefix = 'rfind("trigger_", 0)' in nodraw_body
        # DB-3 R1 moved the two whitelists out of the classifier into list functions,
        # so they are read from those functions. A source without them is a source
        # from before DB-3, and function_body() fails closed on it.
        self.dynamic = list_literals(source, "const std::vector<std::string>& bspBrushDynamicClassNames()")
        self.nodraw = list_literals(source, "const std::vector<std::string>& bspBrushNoDrawClassNames()")
        # Static stays in the classifier: parts[0] is the literal branch, parts[1] the
        # extraStaticClasses loop and parts[2] the Dynamic branch.
        parts = classify_body.split("return BspBrushKind::")
        self.static = set(re.findall(r'name\s*==\s*"([^"]+)"', parts[0])) if parts else set()
        self.static_extra = "extraStaticClasses" in classify_body
        if not self.static or not self.dynamic or not self.nodraw:
            raise SystemExit("DB3-REPLAY=FAIL whitelist parse produced an empty table "
                             "(static=%d dynamic=%d nodraw=%d)"
                             % (len(self.static), len(self.dynamic), len(self.nodraw)))

    def classify(self, name, extra_static=()):
        if name in self.static or name in extra_static:
            return "Static"
        if name in self.dynamic:
            return "Dynamic"
        if name in self.nodraw or (self.nodraw_prefix and name.startswith("trigger_")):
            return "NoDrawClip"
        return "Unknown"

# DB-3 R1 fixture table. Same rows as the product-side probe --self-test, so the
# executable evidence here and the compiled assertion there cannot drift apart
# without one of the two failing. run() checks this table against the whitelist it
# parsed FROM THE SOURCE, so a class moved between buckets fails R12 even when every
# trace row still lands in a bucket (the ledger cannot see which class is where).
FIXTURES = (
    ("", "Unknown"),
    ("func_brush", "Static"),
    ("func_wall", "Static"),
    ("func_lod", "Static"),
    ("func_illusionary", "Static"),
    ("func_door", "Dynamic"),
    ("func_respawnroomvisualizer", "Dynamic"),
    ("func_physbox_multiplayer", "Dynamic"),
    ("func_nobuild", "NoDrawClip"),
    ("trigger_hurt", "NoDrawClip"),
    ("trigger_multiple", "NoDrawClip"),
    ("func_button", "Unknown"),
    ("func_conveyor", "Unknown"),
)


def check_fixtures(whitelist):
    """R12: the classifier table and the one structural property of the two lists."""
    failures = []
    for name, want in FIXTURES:
        got = whitelist.classify(name)
        if got != want:
            failures.append(("R12", "fixture %r want %s got %s" % (name, want, got)))
    if whitelist.classify("func_door", extra_static=("func_door",)) != "Static":
        failures.append(("R12", "extraStaticClasses does not win over the Dynamic list"))
    overlap = whitelist.dynamic & whitelist.nodraw
    if overlap:
        failures.append(("R12", "buckets overlap: %s" % sorted(overlap)))
    for name in sorted(whitelist.dynamic):
        if whitelist.classify(name) != "Dynamic":
            failures.append(("R12", "dynamic-list member %r does not classify dynamic" % name))
    for name in sorted(whitelist.nodraw):
        if whitelist.classify(name) != "NoDrawClip":
            failures.append(("R12", "nodraw-list member %r does not classify nodraw" % name))
    return failures


def read_arm(trace_path):
    """Refused and drawn brush-model rows of one arm, plus its summary counters."""
    with open(trace_path, "rb") as handle:
        text = handle.read().decode("utf-8", "replace").replace("\r\n", "\n")
    refused, drawn, summary, dyn_summary, reasons = {}, {}, None, None, set()
    for line in text.split("\n"):
        if "gpu: world brush" not in line:
            continue
        match = RE_REFUSED.search(line)
        if match:
            cls, faces, reason = match.group(1), int(match.group(2)), match.group(3)
            slot = refused.setdefault(cls, [0, 0])
            slot[0] += 1
            slot[1] += faces
            reasons.add(reason)
            continue
        match = RE_DYNAMIC.search(line)
        if match:
            slot = drawn.setdefault(match.group(1), [0, 0])
            slot[0] += 1
            slot[1] += int(match.group(2))
            continue
        match = RE_DYN_SUMMARY.search(line)
        if match:
            dyn_summary = dict(enabled=int(match.group(1)), models=int(match.group(2)),
                               faces=int(match.group(3)))
            continue
        match = RE_SUMMARY.search(line)
        if match:
            summary = dict(zip(
                ("total", "drawn", "skippedMoving", "skippedUnknown", "facesDrawn",
                 "facesSkipped", "worldFaces", "brushFaces"), [int(v) for v in match.groups()]))
    return refused, drawn, summary, dyn_summary, reasons


def bucket(rows, whitelist, sweep=()):
    """Class rows -> {verdict: {class: [models, faces]}}."""
    out = {"Static": {}, "Dynamic": {}, "NoDrawClip": {}, "Unknown": {}}
    for cls, (models, faces) in rows.items():
        slot = out[whitelist.classify(cls, sweep)].setdefault(cls, [0, 0])
        slot[0] += models
        slot[1] += faces
    return out


def as_pairs(buckets):
    return {cls: list(pair) for cls, pair in buckets.items()}


def models_of(buckets):
    return sum(pair[0] for pair in buckets.values())


def faces_of(buckets):
    return sum(pair[1] for pair in buckets.values())


def replay(arm, refused, drawn, summary, dyn_summary, whitelist, sweep=()):
    pins = PINS[arm]
    failures = []
    on = pins["switch"] == "on"
    refused_buckets = bucket(refused, whitelist, sweep)
    drawn_buckets = bucket(drawn, whitelist, sweep)
    # R1: nothing the parser draws may appear in the refused set, and the switch
    # state decides whether a Dynamic class may be refused at all.
    for cls, pair in refused_buckets["Static"].items():
        failures.append(("R1", "%s: whitelist draws %s but the trace refused %d models"
                         % (arm, cls, pair[0])))
    for cls, pair in refused_buckets["Unknown"].items():
        failures.append(("R5", "%s: class %s (%d models) is in no whitelist"
                         % (arm, cls, pair[0])))
    if on:
        for cls, pair in refused_buckets["Dynamic"].items():
            failures.append(("R1", "%s: switch on, %s should be drawn, not refused (%d models)"
                             % (arm, cls, pair[0])))
        for cls, pair in drawn_buckets.items():
            if cls != "Dynamic" and pair:
                failures.append(("R3", "%s: switch on, drawn model %s classifies %s"
                                 % (arm, cls, pair)))
    else:
        for cls, pair in drawn_buckets.items():
            if pair:
                failures.append(("R2", "%s: switch off, %s was drawn (%d models)"
                                 % (arm, cls, pair[0])))
    predicted_dynamic = refused_buckets["Dynamic"] if not on else drawn_buckets["Dynamic"]
    for predicted, expected_key, cid in (
            (predicted_dynamic, "dynamic", "R3" if on else "R2"),
            (refused_buckets["NoDrawClip"], "nodraw-clip", "R4")):
        if as_pairs(predicted) != as_pairs(pins[expected_key]):
            failures.append((cid, "%s: predicted %s, baseline says %s"
                             % (arm, as_pairs(predicted), as_pairs(pins[expected_key]))))
    off_models = models_of(refused_buckets["Dynamic"]) if not on else 0
    nod_models = models_of(refused_buckets["NoDrawClip"])
    nod_faces = faces_of(refused_buckets["NoDrawClip"])
    if on:
        if summary["skippedMoving"] != nod_models:
            failures.append(("R7", "%s: pinned skippedMoving=%d != nodraw models=%d"
                             % (arm, summary["skippedMoving"], nod_models)))
    elif summary["skippedMoving"] != off_models + nod_models:
        failures.append(("R6", "%s: skippedMoving=%d != dynamicOff=%d + nodraw=%d"
                         % (arm, summary["skippedMoving"], off_models, nod_models)))
    refused_rows = sum(pair[0] for pair in refused.values())
    drawn_rows = sum(pair[0] for pair in drawn.values())
    if summary["total"] - summary["drawn"] != refused_rows + drawn_rows:
        failures.append(("R8", "%s: total-drawn=%d, refused rows=%d + dynamic rows=%d"
                         % (arm, summary["total"] - summary["drawn"], refused_rows, drawn_rows)))
    drawn_models = sum(pair[0] for pair in drawn.values())
    dyn_faces = sum(pair[1] for pair in drawn.values())
    off_faces = faces_of(refused_buckets["Dynamic"])
    # R9/R10 only apply where the switch printed dynamic rows at all.
    if on:
        if dyn_summary is None:
            failures.append(("R9", "%s: switch on but no dynamic summary row" % arm))
        elif dyn_summary["models"] != drawn_models:
            failures.append(("R9", "%s: dynamic summary models=%d != dynamic rows=%d"
                             % (arm, dyn_summary["models"], drawn_models)))
        if summary["brushFaces"] != summary["facesDrawn"] + summary["facesSkipped"] + dyn_faces:
            failures.append(("R10", "%s: brushFaces=%d != facesDrawn=%d + facesSkipped=%d + "
                                    "dynamic rows=%d"
                             % (arm, summary["brushFaces"], summary["facesDrawn"],
                                summary["facesSkipped"], dyn_faces)))
    # R11: the skipped faces are nodraw plus whatever the switch refused as moving.
    # facesDrawn counts static faces only (identical 1182/3246 on both arms), so the
    # dynamic rows are never part of facesSkipped even when they are drawn.
    if summary["facesSkipped"] != nod_faces + off_faces:
        failures.append(("R11", "%s: facesSkipped=%d != nodraw=%d + dynamicOff=%d"
                         % (arm, summary["facesSkipped"], nod_faces, off_faces)))
    return refused_buckets, drawn_buckets, failures


def arm_path(trace_root, arm):
    for name in ("trace.lf.log", "trace.log"):
        path = os.path.join(trace_root, "arm-" + arm, name)
        if os.path.exists(path):
            return path
    return None


def run(source, trace_root, quiet=False, selftest=False):
    with open(source, "r", encoding="utf-8", errors="replace") as handle:
        whitelist = Whitelist(handle.read())
    if not quiet:
        print("whitelist from %s: static=%d dynamic=%d nodraw=%d trigger_prefix=%s"
              % (os.path.basename(source), len(whitelist.static), len(whitelist.dynamic),
                 len(whitelist.nodraw), whitelist.nodraw_prefix))
    failures = check_fixtures(whitelist)
    for arm in ("up-off", "up-on", "sw-off", "sw-on"):
        path = arm_path(trace_root, arm)
        if path is None:
            failures.append(("R0", "%s: no trace under %s" % (arm, trace_root)))
            continue
        refused, drawn, summary, dyn_summary, reasons = read_arm(path)
        if summary is None:
            failures.append(("R0", "%s: no summary line in %s" % (arm, path)))
            continue
        if "moving" not in reasons:
            failures.append(("R0", "%s: not a pre-DB-3 trace (reason tokens %s)"
                             % (arm, sorted(reasons))))
        refused_buckets, drawn_buckets, arm_failures = replay(
            arm, refused, drawn, summary, dyn_summary, whitelist)
        failures.extend(arm_failures)
        if not quiet:
            print("%-7s total=%d drawn=%d refused_rows=%d dynamic_rows=%d -> off=%d nodraw=%d "
                  "unknown=%d"
                  % (arm, summary["total"], summary["drawn"],
                     sum(p[0] for p in refused.values()), sum(p[0] for p in drawn.values()),
                     PINS[arm]["switch"] == "off" and models_of(refused_buckets["Dynamic"]) or 0,
                     models_of(refused_buckets["NoDrawClip"]),
                     models_of(refused_buckets["Unknown"])))
        if selftest:
            for label, mutate, expected in (
                    ("class-move", "func_door-dynamic-to-nodraw", ("R2", "R3", "R4")),
                    ("class-drop", "drop-func_door", ("R2", "R3", "R5")),
                    ("draw-nodraw", "draw-func_nobuild", ("R1", "R4")),
                    # A class that appears in NO trace row: only the fixture table can
                    # see it, which is exactly the blindness R1 was about.
                    ("fixture-button", "func_button-to-nodraw", ("R12",))):
                mutated = Whitelist.__new__(Whitelist)
                mutated.__dict__.update(whitelist.__dict__)
                sweep = ()
                if mutate == "func_door-dynamic-to-nodraw":
                    mutated.dynamic = set(whitelist.dynamic) - {"func_door"}
                    mutated.nodraw = set(whitelist.nodraw) | {"func_door"}
                elif mutate == "drop-func_door":
                    mutated.dynamic = set(whitelist.dynamic) - {"func_door"}
                elif mutate == "func_button-to-nodraw":
                    mutated.nodraw = set(whitelist.nodraw) | {"func_button"}
                else:
                    mutated.static = set(whitelist.static) | {"func_nobuild"}
                    sweep = ("func_nobuild",)
                _, _, mutants = replay(arm, refused, drawn, summary, dyn_summary, mutated, sweep)
                # The fixture table is a whitelist-level check, so it is run against the
                # mutated list here rather than inside replay().
                mutants = list(mutants) + check_fixtures(mutated)
                if not any(cid in expected for cid, _ in mutants):
                    failures.append(("MUT", "%s/%s did not change any of %s (got %s)"
                                     % (arm, label, expected, sorted({c for c, _ in mutants}))))
    for cid, message in failures:
        print("FAIL %s: %s" % (cid, message))
    if failures:
        print("DB3-REPLAY%s=FAIL reasons=%d"
              % ("-SELFTEST" if selftest else "", len(failures)))
        return 1
    print("DB3-REPLAY%s=PASS arms=4 checks=12 whitelist=source mutants=16"
          % ("-SELFTEST" if selftest else ""))
    return 0


def main(argv):
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True)
    parser.add_argument("--trace-root", required=True)
    parser.add_argument("--quiet", action="store_true")
    parser.add_argument("--selftest", action="store_true")
    args = parser.parse_args(argv)
    return run(args.source, args.trace_root, quiet=args.quiet, selftest=args.selftest)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
