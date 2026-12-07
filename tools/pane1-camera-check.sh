#!/usr/bin/env bash
# §17.4 gate: the pane-routed workspace free camera.
#
# What it pins:
#   1. the step arithmetic moved out of native/src/main.cpp into
#      include/free_camera_step.h keeps the product's numbers: the 320/1050 speed
#      pair, the 0.70710678 diagonal factor, the cos/sin pitch/yaw direction, the
#      +-89 degree pitch clamp and the 360 degree yaw wrap;
#   2. the helper reproduces the pre-move inline expression component for
#      component, so the single-pane path that now calls it is behaviourally
#      unchanged;
#   3. pane 0 and pane 1 keep independent accumulators, which is what lets
#      native/src/main.cpp route WASD to the pane the mouse selected. That
#      product change is delivered as
#      docs/proposals/pane1-camera-main-cpp.patch, because main.cpp is
#      single-writer and this branch may not edit it.
#
# The probe half is the free-camera section native/tools/camera_probe.cpp grew
# for this task. Every assertion prints a "PASS <name>" line; the names below
# are matched whole-line, so an assertion that stops running reds the gate even
# if the probe still exits 0.
#
# RUN UNDER THE HOST LOCK:
#   bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh w6-pane1 \
#     -- bash /d/TF2_Native_Worktrees/t123-pane1/tools/pane1-camera-check.sh
# Use absolute paths: lockrun.sh cds to the delivery tree before running the
# command, so a relative tools/... path would not resolve to this worktree.
# This script does not acquire the lock itself; a gate that did would deadlock
# inside a locked run.
set -uo pipefail

cd "$(dirname "$0")/.." || exit 1
export LC_ALL=C

TAG=pane1-camera-check
BUILD_LOG=native/build-nmake/${TAG}-build.log
PROBE_OUT=native/build-nmake/${TAG}-probe.log
mkdir -p native/build-nmake

fail() {
  echo "PANE1-CAMERA=FAIL $*"
  exit 1
}

echo "PANE1-CAMERA=build target=camera_probe"
if ! bash build-target.sh camera_probe >"$BUILD_LOG" 2>&1; then
  echo "--- build tail ---"
  tail -60 "$BUILD_LOG"
  fail "build camera_probe"
fi

PROBE=native/build-nmake/camera_probe.exe
[ -x "$PROBE" ] || fail "missing $PROBE"

"$PROBE" >"$PROBE_OUT" 2>&1
probe_rc=$?
# The probe writes through the Windows CRT in text mode, so the redirected log
# carries CRLF. Normalise it once: the whole-line matchers below use -x, and a
# trailing \r counts as part of the line, which silently misses every assertion.
tr -d '\r' <"$PROBE_OUT" >"$PROBE_OUT.unix" && mv "$PROBE_OUT.unix" "$PROBE_OUT"
if [ "$probe_rc" -ne 0 ]; then
  grep -E '^(FAIL|PASS camera_probe)' "$PROBE_OUT" | head -40
  fail "probe exit=$probe_rc"
fi
grep -qE '^PASS camera_probe pause=freeze-tick' "$PROBE_OUT" \
  || { grep -E '^FAIL' "$PROBE_OUT" | head -20; fail "camera_probe verdict line missing"; }

# The assertions this gate exists for. Names are matched whole-line: a renamed
# or deleted assertion is a red gate, not a quiet skip.
required=(
  "free-camera walk step is the 320 unit base"
  "free-camera shift step is the 1050 unit run"
  "free-camera diagonal step is 0.70710678 of the axial step"
  "free-camera W at yaw 0 moves +X by the walk step"
  "free-camera W at yaw 90 moves +Y by the walk step"
  "free-camera W at pitch 30 lowers eye z by distance sin pitch"
  "free-camera D at yaw 0 moves -Y by the walk step"
  "free-camera step matches the pre-move expression component for component"
  "free-camera drag wraps yaw with remainder at 360 degrees"
  "free-camera drag clamps pitch to the +-89 degree limit"
  "free-camera pane 1 eye is independent of the pane 0 eye"
)
missing=0
for name in "${required[@]}"; do
  if ! grep -Fqx "PASS $name" "$PROBE_OUT"; then
    echo "MISSING PASS: $name"
    missing=$((missing + 1))
  fi
done
[ "$missing" -eq 0 ] || fail "assertions missing=$missing"

checks=$(grep -c '^PASS ' "$PROBE_OUT")
echo "PANE1-CAMERA=PASS checks=${checks:-?} log=$PROBE_OUT"
exit 0
