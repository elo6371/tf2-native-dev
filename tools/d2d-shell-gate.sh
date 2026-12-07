#!/usr/bin/env bash
# Task A/B gate (2026-12-07): the D2D shell's player-column splitter and the
# launcher's match-stats button.
#
# What it pins:
#   1. the layout contract: the player column defaults to kWorkspacePlayerPanelWidth
#      at every DPI, viewport + panel cover the client, a requested width is
#      honoured, and both the panel floor (200 DIP) and the viewport floor
#      (320 DIP) clamp it;
#   2. the runtime state machine: pressing, dragging and releasing the splitter is
#      consumed by the shell, the width follows the cursor in DIPs, and the live
#      width reaches the laid-out frame (read back through
#      D2dShellRuntime::workspacePlayerPanelWidth());
#   3. (task B) the launcher's "data / F8" button: geometry, click and F8 toggle
#      matchStatsOpen() while the stage stays Startup.
#
# Every assertion prints a "PASS <name>" line. This gate greps for the names the
# task asked for, so an assertion that silently stops running reds the gate even
# when the probe still exits 0.
#
# RUN UNDER THE HOST LOCK:
#   bash /d/TF2_Native_Delivery/proven/tools/hostlock.sh run t118-ui-shell \
#     bash tools/d2d-shell-gate.sh
# This script does not acquire the lock itself; a gate that did would deadlock
# inside a locked run.
set -uo pipefail

cd "$(dirname "$0")/.." || exit 1
export LC_ALL=C

TAG=d2d-shell-gate
BUILD_LOG=native/build-nmake/${TAG}-build.log
PROBE_OUT=native/build-nmake/${TAG}-probe.log
mkdir -p native/build-nmake

fail() {
  echo "D2D-SHELL-GATE=FAIL $*"
  exit 1
}

echo "D2D-SHELL-GATE build=d2d_shell_probe"
if ! bash build-target.sh d2d_shell_probe >"$BUILD_LOG" 2>&1; then
  echo "--- build tail ---"
  tail -60 "$BUILD_LOG"
  fail "build d2d_shell_probe"
fi

PROBE=native/build-nmake/d2d_shell_probe.exe
[ -x "$PROBE" ] || fail "missing $PROBE"

"$PROBE" --self-test >"$PROBE_OUT" 2>&1
probe_rc=$?
# The probe writes through the Windows CRT in text mode, so the redirected log
# carries CRLF. Normalise it once here: the whole-line matchers below use -x, and
# a trailing \r counts as part of the line, which silently misses every assertion.
tr -d '\r' <"$PROBE_OUT" >"$PROBE_OUT.unix" && mv "$PROBE_OUT.unix" "$PROBE_OUT"
if [ "$probe_rc" -ne 0 ]; then
  grep -E '^(FAIL|D2D-SHELL=FAIL)' "$PROBE_OUT" | head -40
  fail "probe --self-test exit=$probe_rc"
fi
grep -qE '^SELFTEST=PASS checks=[0-9]+' "$PROBE_OUT" \
  || { grep -E '^FAIL' "$PROBE_OUT" | head -20; fail "SELFTEST=PASS line missing"; }

# The assertions this gate exists for. Names are matched whole-line: a renamed
# or deleted assertion is a red gate, not a quiet skip.
required=(
  "player column defaults to the historical width at every DPI"
  "viewport plus player column cover the client width"
  "player column starts at the viewport's right edge"
  "a requested 400 DIP player width is honoured and keeps the viewport adjacent"
  "player width clamps up to the panel floor"
  "player width clamps down to the viewport floor"
  "pressing the splitter is consumed"
  "dragging the splitter is consumed"
  "releasing the splitter is consumed"
  "dragging left grows the player column"
  "the splitter tracks the cursor in DIPs"
  "the runtime width reaches the laid-out frame"
  # Task B: the launcher's "data / F8" control and its overlay.
  "launcher match-stats button has a rectangle"
  "match-stats button sits inside the status card"
  "match-stats button keeps its DIP geometry"
  "match-stats overlay stays inside the launcher"
  "pressing the match-stats button is consumed"
  "releasing the match-stats button is consumed"
  "the match-stats button opens the table"
  "F8 closes the match table"
  "F8 reopens the match table"
  "Escape dismisses the match table"
  "the open match table is modal on the launcher"
  "the match table stays closed without stats"
  # Task 7: the playback-speed row in the player column.
  "the workspace model carries the playback speed"
  "the speed row is placed inside the player column"
  "the speed readout sits between the slower and faster buttons"
  "each playback-speed button has its own hit target"
  "the playback-speed readout is text, not a control"
  "the player list starts below the speed row"
  "speed button runtime enables"
  "speed button arm lays out the launcher"
  "speed button arm reaches the workspace"
  "one second at the default speed advances one tick rate"
  "the workspace lays out the speed row for the runtime"
  "pressing the faster speed button is consumed"
  "releasing the faster speed button is consumed"
  "the faster speed button fires the speed callback once"
  "the faster speed button doubles the transport speed"
  "the workspace readout carries the speed the callback requested"
  "the faster button changes the playback clock, not just a field"
  "pressing the slower speed button is consumed"
  "releasing the slower speed button is consumed"
  "the slower speed button fires the speed callback once"
  "the slower speed button halves the transport speed back to 1x"
  "the slower button returns the playback clock to its baseline"
  "a click on the speed readout leaves the transport alone"
)
missing=0
for name in "${required[@]}"; do
  if ! grep -Fqx "PASS $name" "$PROBE_OUT"; then
    echo "MISSING PASS: $name"
    missing=$((missing + 1))
  fi
done
[ "$missing" -eq 0 ] || fail "assertions missing=$missing"

checks=$(sed -n 's/^SELFTEST=PASS checks=\([0-9]\+\).*/\1/p' "$PROBE_OUT" | tail -1)
echo "D2D-SHELL-GATE=PASS checks=${checks:-?} log=$PROBE_OUT"
exit 0
