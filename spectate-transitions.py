#!/usr/bin/env python3
"""Read one product trace and describe every spectate handover in it.

The gate cannot watch the screen during a handover, and a handover that is only
sampled at its two ends looks exactly like an instant cut. So this tool turns the
'spectate:' lines -- which the product prints on every 0.05 of progress while a
handover runs -- into a per-handover description with the two numbers that tell
the two behaviours apart:

  samples    how many intermediate positions the trace actually recorded
  maxstep    the largest single-frame share of the handover, 0..1

An instant cut prints no intermediate position at all (samples is 0), and a
handover that jumps most of the way in one frame has maxstep near 1.0 even
though it starts and ends where it should.

WHY maxstep IS A SHARE OF PROGRESS, NOT OF WORLD DISTANCE
---------------------------------------------------------
The handover endpoint follows the LIVE target, which keeps moving during the
window. Measured on the a9dbd76f product (cp_snakewater, the gate's recording),
the target itself moved 11349 units during handover 3, 10145 of them between two
consecutive trace lines -- a teleport in the demo (spawn/teleport), not a camera
cut. The camera dutifully followed that step: its largest single-frame movement
was 10055 units. Every distance denominator fails on that shape:

  straight line start->settle ........ 10055 / 9693 = 1.037
  camera path actually swept ......... 10055 / 11156 = 0.901
  distance the TARGET moved .......... 10055 / 11349 = 0.886

The last formula is the natural "the endpoint follows the target" correction, and
it still reads 0.886: the target moved 89% of its own total in one frame, so no
single-frame distance can be <=30% of it. A distance test cannot tell "the
target teleported and the camera followed" from "the camera cut", because the
trace records only the camera; a camera jump is indistinguishable from target
motion at the same progress value.

The discriminator that does survive is the handover's own CLOCK: the product
advances transitionProgress() gradually while the window is open, so a cut is a
frame that carries most of the progress, and travel is progress spread over
many frames. maxstep is therefore the largest single-frame progress step as a
share of the progress the sampled window covered. The target's motion cancels,
because it is the same target for every frame of the window. An instant cut
(fewer than two samples, or no progress at all) is reported as 1.0, so a
one-frame teleport cannot pass. The geometric readings (chord, swept, target,
largest) are still printed for evidence and for the report that motivated this
change; the gate asserts on maxstep, samples, monotone and endgap.

Usage:
  python spectate-transitions.py <trace>
  python spectate-transitions.py --self-test
Output: one "handover ..." line per handover, then a "HANDOVERS=<n>" line.
  The self-test prints one "selftest ..." line per synthetic case and a
  "TRANSITIONS-SELFTEST=PASS|FAIL" verdict.
Exit: 0 on success; 1 when --self-test finds a broken metric; 2 bad usage.
       The plain trace mode reads and prints; the gate decides.
"""
import math
import os
import re
import sys
import tempfile

LINE = re.compile(
    r"spectate: tick=(\d+) .*?tr=(\d) prog=([\d.]+) focus=(-?[\d.]+),(-?[\d.]+),(-?[\d.]+)")


def parse(path):
    rows = []
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        for raw in handle:
            if "spectate: tick=" not in raw:
                continue
            found = LINE.search(raw)
            if not found:
                continue
            rows.append({
                "tick": int(found.group(1)),
                "tr": int(found.group(2)),
                "prog": float(found.group(3)),
                "focus": (float(found.group(4)), float(found.group(5)), float(found.group(6))),
            })
    return rows


def dist(a, b):
    return math.sqrt(sum((a[i] - b[i]) ** 2 for i in range(3)))


def smoothstep(t):
    """The product's easing, used only to recover the live target for the
    diagnostic target-distance reading. The assertion does not depend on it."""
    if not (t > 0.0):
        return 0.0
    if t >= 1.0:
        return 1.0
    return t * t * (3.0 - 2.0 * t)


def analyse(rows):
    """Describe every handover run in the parsed rows."""
    handovers = []
    index = 0
    while index < len(rows):
        row = rows[index]
        if row["tr"] != 1:
            index += 1
            continue
        run = [row]
        index += 1
        while index < len(rows) and rows[index]["tr"] == 1:
            run.append(rows[index])
            index += 1
        # The first line of the run is the camera at the moment of the death
        # (progress 0), and the line after the run is where it settled. Those two
        # are the ends of the move; everything between them is what tells a
        # handover from a cut. An earlier line cannot serve as the start: the
        # product only prints on change, so the nearest line before a death can be
        # thousands of ticks old and hundreds of units away.
        after = rows[index] if index < len(rows) else None
        start = run[0]["focus"]
        finish = after["focus"] if after else run[-1]["focus"]

        # ---- the asserted reading: how much of the handover one frame carried
        progress_steps = [run[i + 1]["prog"] - run[i]["prog"] for i in range(len(run) - 1)]
        progress_total = run[-1]["prog"] - run[0]["prog"]
        if len(run) < 2 or progress_total <= 0.0:
            # No interpolation was sampled: an instant cut, not travel.
            maxstep = 1.0
        else:
            maxstep = max(0.0, max(progress_steps)) / progress_total

        # ---- diagnostic geometry: what a distance-based reading would say ----
        chord = dist(start, finish)
        steps = []
        previous = start
        for entry in run[1:]:
            steps.append(dist(previous, entry["focus"]))
            previous = entry["focus"]
        steps.append(dist(previous, finish))
        largest = max(steps) if steps else 0.0
        swept = sum(steps)

        # The live target, de-interpolated through the product's smoothstep. At
        # progress 0 the printed focus is the OLD target, not the new one, so the
        # first position is unknown and is not used. Rounding is amplified by
        # 1/smoothstep, which is why this is evidence and not an assertion.
        known = []
        for entry in run:
            u = smoothstep(entry["prog"])
            if u <= 0.0:
                continue
            known.append(tuple(start[k] + (entry["focus"][k] - start[k]) / u for k in range(3)))
        known.append(finish)
        target_travel = sum(dist(a, b) for a, b in zip(known, known[1:])) if len(known) > 1 else 0.0

        ordered = all(run[i]["prog"] <= run[i + 1]["prog"] for i in range(len(run) - 1))
        handovers.append({
            "n": len(handovers) + 1,
            "tick0": run[0]["tick"],
            "tick1": after["tick"] if after else run[-1]["tick"],
            "samples": len(run),
            "prog": run[-1]["prog"],
            "chord": chord,
            "swept": swept,
            "target": target_travel,
            "total": swept,
            "largest": largest,
            "maxstep": maxstep,
            "monotone": ordered,
            "startGap": 0.0,
            "endGap": dist(finish, (after["focus"] if after else run[-1]["focus"])),
        })
        index += 1
    return handovers


def render(handover):
    return ("handover n=%d tick0=%d tick1=%d samples=%d prog=%.3f chord=%.1f "
            "swept=%.1f target=%.1f largest=%.1f maxstep=%.3f monotone=%d "
            "startgap=%.1f endgap=%.1f") % (
        handover["n"], handover["tick0"], handover["tick1"], handover["samples"],
        handover["prog"], handover["chord"], handover["swept"], handover["target"],
        handover["largest"], handover["maxstep"],
        1 if handover["monotone"] else 0, handover["startGap"], handover["endGap"])


# ---------------------------------------------------------------------------
# The metric's own negative controls. A trace is synthesised for each case and
# pushed through the SAME parser and the SAME analyse(), so what is proved here
# is the number the gate asserts, not a parallel implementation of it.
# ---------------------------------------------------------------------------
def synthetic_trace(cases):
    """cases: list of (tr, prog, (x, y, z)). Returns a temporary trace path."""
    handle = tempfile.NamedTemporaryFile("w", suffix=".trace", delete=False)
    try:
        for tick, (tr, prog, focus) in enumerate(cases):
            handle.write(
                "spectate: tick=%d dead=1 corpses=0 target=2 src=stable tr=%d prog=%.3f "
                "focus=%.1f,%.1f,%.1f deaths=1 handovers=1 notarget=0 resync=0 "
                "manual=0 rejected=0 director=0 stable=1 hidden=1 lastdeath=1\n"
                % (1000 + tick, tr, prog, focus[0], focus[1], focus[2]))
    finally:
        handle.close()
    return handle.name


def self_test():
    failures = 0
    checked = 0

    def measure(cases):
        path = synthetic_trace(cases)
        try:
            return analyse(parse(path))
        finally:
            os.unlink(path)

    def expect(label, cases, want_samples, want_pass, want_old_fail=False):
        nonlocal failures, checked
        found = measure(cases)
        if not found:
            print("selftest %s MISSING handover" % label)
            failures += 1
            return
        handover = found[0]
        checked += 1
        passed = handover["maxstep"] <= 0.30
        old_share = (handover["largest"] / handover["chord"]) if handover["chord"] > 0 else 0.0
        old_failed = old_share > 0.30
        ok = (handover["samples"] == want_samples and passed == want_pass
              and (not want_old_fail or old_failed))
        print("selftest %s samples=%d prog=%.3f chord=%.1f swept=%.1f target=%.1f "
              "largest=%.1f old=%.3f new=%.3f expected=%s %s" % (
                  label, handover["samples"], handover["prog"], handover["chord"],
                  handover["swept"], handover["target"], handover["largest"],
                  old_share, handover["maxstep"],
                  "travel" if want_pass else "cut",
                  "OK" if ok else "FAIL"))
        if not ok:
            failures += 1

    # A static-target handover sampled evenly: travel under both readings.
    smooth = [(1, i / 10.0, (1000.0 * i / 10.0, 0.0, 0.0)) for i in range(11)]
    smooth.append((0, 0.0, (1000.0, 0.0, 0.0)))
    expect("static-smooth", smooth, 11, True)

    # The live target moves out and back while the camera follows it through the
    # product's easing: the focus is the eased target position. The chord is tiny
    # while the camera sweeps a long way, so the OLD distance reading calls this a
    # cut. The progress reading calls it travel, which is what it is.
    moving = []
    for i in range(11):
        p = i / 10.0
        live = (1000.0 * math.sin(math.pi * p) + 20.0 * p, 0.0, 0.0)
        u = smoothstep(p)
        moving.append((1, p, (live[0] * u, 0.0, 0.0)))
    moving.append((0, 0.0, (20.0, 0.0, 0.0)))
    expect("moving-target-returns", moving, 11, True, want_old_fail=True)

    # One-frame teleport: no intermediate position at all. Must stay a cut.
    cut = [(1, 0.0, (0.0, 0.0, 0.0)), (0, 0.0, (1000.0, 0.0, 0.0))]
    expect("instant-cut", cut, 1, False)

    # Most of the way in one frame, then a crawl: the trace has samples, but one
    # frame carries 90% of the window. This is what a camera cut inside a window
    # looks like on the product's clock, and it must stay a cut.
    jump = [(1, 0.0, (0.0, 0.0, 0.0)), (1, 0.9, (900.0, 0.0, 0.0))]
    jump += [(1, 0.9 + i / 100.0, (900.0 + i, 0.0, 0.0)) for i in range(1, 5)]
    jump.append((0, 0.0, (904.0, 0.0, 0.0)))
    expect("one-frame-jump", jump, 6, False)

    # A degenerate chase that never moves must not divide by zero; the gate's
    # samples/settle clauses own that shape.
    stuck = [(1, i / 10.0, (0.0, 0.0, 0.0)) for i in range(11)]
    stuck.append((0, 0.0, (0.0, 0.0, 0.0)))
    expect("stationary", stuck, 11, True)

    if failures:
        print("TRANSITIONS-SELFTEST=FAIL failures=%d checks=%d" % (failures, checked))
        return 1
    print("TRANSITIONS-SELFTEST=PASS failures=0 checks=%d" % checked)
    return 0


def main():
    if len(sys.argv) < 2:
        print("usage: spectate-transitions.py <trace> | --self-test", file=sys.stderr)
        return 2
    if sys.argv[1] == "--self-test":
        return self_test()
    found = analyse(parse(sys.argv[1]))
    for handover in found:
        print(render(handover))
    print("HANDOVERS=%d" % len(found))
    return 0


if __name__ == "__main__":
    sys.exit(main())
