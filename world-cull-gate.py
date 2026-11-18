#!/usr/bin/env python3
"""Four-pose gate for the world-cull work: compares two capture directories and
fails if any pose regressed.

The frames are captured by .scratch/world-cull-fourpose.sh (up0, up0-depth,
up1800, up1800-depth, pr600, pr600-depth, koth0, koth0-depth). "enclosed" is the
pixel census the task is graded on: empty pixels the outside cannot reach. A hole
is a crack the sky pass is painting over, so the gate demands:

  up1800 stays 0 (the control pose -- nothing is enclosed from behind)
  up0 does not rise  (the widest view, the one the rule was tuned on)
  pr600 falls        (the pose whose culled displacement skin this work fixes)
  koth0 falls        (the pose with the largest residual)
  holes stay 0 in every pose (a fallback to the flat quad shows up here first)

usage: world-cull-gate.py --before DIR --after DIR [--checker PATH]
"""
import argparse, importlib.util, os, sys


def load_checker(path):
    spec = importlib.util.spec_from_file_location("disp_param_checker", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--before", required=True)
    parser.add_argument("--after", required=True)
    parser.add_argument("--checker", default=os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                                          "world-disp-param-check.py"))
    args = parser.parse_args()
    checker = load_checker(args.checker)
    rows = {}
    failures = []
    print("%-8s %10s %10s %8s" % ("pose", "before", "after", "delta"))
    for pose in ("up0", "up1800", "pr600", "koth0"):
        before = checker.pose_metrics(args.before, pose)
        after = checker.pose_metrics(args.after, pose)
        if before.get("state") != "ok" or after.get("state") != "ok":
            failures.append("%s: missing frames (%s / %s)" % (pose, before.get("state"), after.get("state")))
            print("%-8s %10s %10s" % (pose, before.get("state"), after.get("state")))
            continue
        before_pixels = before["enclosed_pixels"]
        after_pixels = after["enclosed_pixels"]
        rows[pose] = (before_pixels, after_pixels)
        print("%-8s %10d %10d %+8d" % (pose, before_pixels, after_pixels, after_pixels - before_pixels))
        if after["enclosed_clear"] != 0:
            failures.append("%s: %d enclosed clear pixels (flat-quad fallback)"
                            % (pose, after["enclosed_clear"]))
    if "up1800" in rows and rows["up1800"][1] != 0:
        failures.append("up1800: must stay 0, read %d" % rows["up1800"][1])
    if "up0" in rows and rows["up0"][1] > rows["up0"][0]:
        failures.append("up0: rose from %d to %d" % rows["up0"])
    for pose in ("pr600", "koth0"):
        if pose in rows and rows[pose][1] >= rows[pose][0]:
            failures.append("%s: did not fall (%d -> %d)" % (pose, rows[pose][0], rows[pose][1]))
    if failures:
        for failure in failures:
            print("FAIL " + failure)
        print("VERDICT: FAIL")
        return 1
    print("VERDICT: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
