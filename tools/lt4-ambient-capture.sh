#!/usr/bin/env bash
# lt4-ambient-capture.sh -- LT-4 (ambient cube smoothing + dark lift) A-column
# capture driver.
#
# WHAT THIS PROVES, AND WITH WHICH FRAME PAIRS
#   R1  the pair the acceptance doc names: same tick, leaf ambient lit, OFF (no
#       --ambient-*) vs ON (--ambient-smooth on --ambient-boost on). OFF must
#       print "capture: ambient-cube smooth=0 boost=0 samples=0 darkened=0
#       arm=0" and "capture: leaf-ambient arm=1" (the ambient cube axis this
#       column sits on); ON must print smooth=1 boost=1 arm=1 with samples>0 and
#       the two frames must NOT be the same picture. The LT-3 column shipped a
#       branch that flipped a constant and never reached the pixel, so a line
#       that says arm=1 is not evidence on its own.
#   R2  the conjunction: one switch is not enough. --ambient-smooth on alone
#       must read smooth=1 boost=0 arm=0 AND be pixel-identical to OFF, and
#       --ambient-boost on alone must read smooth=0 boost=1 arm=0 and also be
#       identical. This is what separates "w is a conjunction" from "w = or".
#   R3  default axes (no --lighting): both switches on, but no leaf ambient arm,
#       so w must stay 0 and the frame must equal the default OFF frame. A
#       switch must not grow a path of its own. (Before the axis term was added
#       to ambientCubeArmEffective this run read arm=1 over an identical frame --
#       the measured evidence for that term.)
#   R4  an illegal value is refused with exit 13, not read as off.
#
# COLOUR GATE (D-42, shared with every column)
#   colors<=2 is a BLANK FRAME -> INVALID, never PASS. tools/frame-validity-gate.sh
#   owns that rule; a frame that fails it cannot carry a claim.
#
# GEOMETRY
#   1280x720 is the OUTER window; the capture is the 1264x681 client area.
#
# Usage: bash tools/lt4-ambient-capture.sh [tag-suffix]
# Env: LT4_TICK (default 2000), LT4_OUT (default .scratch/lt4-capture),
#      LT4_EXPECT (default 1264x681), TF2_NATIVE_WINDOW_SIZE (default 1280x720)
# Exit: 0 every reading matched and every frame pair is as claimed; 1 a claim
#       failed; 2 usage/environment.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

EXE=native/build-nmake/tf2_demo_native.exe
TF="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
DEMO="E:/demo测试/cp_sultry_b8a/STV/f63a7a2040379d7d6a8414f76bbb81dc_matcha-20260703-1442-cp_sultry_b8a.dem"
VIEWMODEL="models/weapons/v_models/v_scattergun_scout.mdl"
TICK="${LT4_TICK:-2000}"
OUT="${LT4_OUT:-.scratch/lt4-capture}"
EXPECT="${LT4_EXPECT:-1264x681}"
SUFFIX="${1:-run}"
mkdir -p "$OUT" || exit 2

for path in "$EXE" "$DEMO" "$TF"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

. "$(dirname "$0")/../verify-iso.sh"
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-lt4amb.XXXXXX") || exit 2
ISO_SETTINGS="$ISO_DIR/settings.ini"
ISO_UI="$ISO_DIR/ui.ini"
iso_seed_gate_settings "$ISO_DIR" || { echo "FATAL: iso seed failed" >&2; exit 2; }
iso_chain_exit "$ISO_DIR"

abs_win_path() {
  case "$1" in
    /*|[A-Za-z]:*) cygpath -m "$1" ;;
    *)            cygpath -m "$PWD/$1" ;;
  esac
}

fail=0

run() { # run <tag> [extra args...]
  local tag="$1"; shift
  rm -f "$OUT/$tag.bmp" "$OUT/$tag.trace" "$OUT/$tag.log"
  TF2_NATIVE_TRACE="$(abs_win_path "$OUT/$tag.trace")" \
  timeout 420 "$EXE" \
    --tf-root "$TF" --demo "$DEMO" --audio-disabled --hidden-window \
    --window-size 1280x720 \
    --settings-file "$(abs_win_path "$ISO_SETTINGS")" \
    --ui-settings-file "$(abs_win_path "$ISO_UI")" \
    --capture-tick "$TICK" \
    --capture-frame "$(abs_win_path "$OUT/$tag.bmp")" \
    --viewmodel "$VIEWMODEL" --viewmodel-render companion \
    "$@" > "$OUT/$tag.log" 2>&1
  local rc=$?
  echo "  run $tag rc=$rc"
  [ "$rc" -eq 0 ] || fail=1
}

# field <tag> <line-kind> <name>  -- the value of name= on the last capture: line
# of that kind. The capture: lines are printf'd to stdout by the renderer, not
# written to the trace file, so they are read from .log (LT-3 lost a pass to
# reading them from .trace and getting "none").
field() {
  grep -a "capture: $2" "$OUT/$1.log" | tail -1 | sed -n "s/.*$3=\([0-9]*\).*/\1/p"
}

# frame_pair <phase> <left-tag> <right-tag> <want-same|want-differ>
frame_pair() {
  local phase="$1" a="$2" b="$3" want="$4"
  for tag in "$a" "$b"; do
    if [ ! -s "$OUT/$tag.bmp" ]; then echo "  FAIL $phase missing $tag.bmp"; fail=1; continue; fi
    bash tools/frame-validity-gate.sh --expect "$EXPECT" --label "$phase-$tag" "$OUT/$tag.bmp" || fail=1
  done
  local delta differing
  delta=$(python tools/bmp-frame-delta.py "$OUT/$a.bmp" "$OUT/$b.bmp" 2>&1)
  if [ $? -ne 0 ]; then
    echo "  $delta"; echo "  FAIL $phase frames could not be compared"; fail=1; return
  fi
  differing=$(printf '%s' "$delta" | sed -n "s/^pixels=[0-9]* differing=\([0-9]*\).*/\1/p")
  echo "  $delta"
  if [ "$want" = "want-differ" ]; then
    if [ "${differing:-0}" -eq 0 ]; then
      echo "  FAIL $phase frame is pixel-identical although the arm claims to be on"
      fail=1
    else
      echo "  ok $phase differs in $differing pixels"
    fi
  else
    if [ "${differing:-1}" -eq 0 ]; then
      echo "  ok $phase pixel-identical, which is what arm=0 promises"
    else
      echo "  FAIL $phase frame changed ($differing pixels) although arm=0"
      fail=1
    fi
  fi
}

# same_field <phase> <tag> <kind> <name> <want>
same_field() {
  local phase="$1" tag="$2" kind="$3" name="$4" want="$5" got
  got=$(field "$tag" "$kind" "$name")
  if [ "${got:-x}" = "$want" ]; then
    echo "  ok $phase $kind $name=$got"
  else
    echo "  FAIL $phase $kind $name=${got:-none} want $want"; fail=1
  fi
}

echo "== lt4 ambient capture suffix=$SUFFIX tick=$TICK expect=$EXPECT"

echo "-- R1 leaf ambient, OFF vs both switches on"
run "amb-off-$SUFFIX" --lighting leaf
run "amb-on-$SUFFIX" --lighting leaf --ambient-smooth on --ambient-boost on
for tag in "amb-off-$SUFFIX" "amb-on-$SUFFIX"; do
  echo "  $(grep -a 'capture: ambient-cube' "$OUT/$tag.log" | tail -1)"
  echo "  $(grep -a 'capture: leaf-ambient' "$OUT/$tag.log" | tail -1)"
done
same_field R1 "amb-off-$SUFFIX" "ambient-cube" "smooth" 0
same_field R1 "amb-off-$SUFFIX" "ambient-cube" "boost" 0
same_field R1 "amb-off-$SUFFIX" "ambient-cube" "arm" 0
same_field R1 "amb-on-$SUFFIX" "ambient-cube" "smooth" 1
same_field R1 "amb-on-$SUFFIX" "ambient-cube" "boost" 1
same_field R1 "amb-on-$SUFFIX" "ambient-cube" "arm" 1
# the axis this column sits on must be armed in BOTH frames, otherwise R1 is
# comparing two frames that both have no leaf cubes and samples=0 means nothing
same_field R1 "amb-off-$SUFFIX" "leaf-ambient" "arm" 1
same_field R1 "amb-on-$SUFFIX" "leaf-ambient" "arm" 1
samples_on=$(field "amb-on-$SUFFIX" "ambient-cube" "samples")
dark_on=$(field "amb-on-$SUFFIX" "ambient-cube" "darkened")
echo "  ON samples=${samples_on:-none} darkened=${dark_on:-none}"
if [ "${samples_on:-0}" -gt 0 ]; then
  echo "  ok R1 ON measured $samples_on leaf cubes"
else
  echo "  FAIL R1 ON samples=0 -- nothing was smoothed, the reading is vacuous"; fail=1
fi
frame_pair R1 "amb-off-$SUFFIX" "amb-on-$SUFFIX" want-differ

echo "-- R2 the conjunction: one switch at a time is inert"
run "amb-smooth-$SUFFIX" --lighting leaf --ambient-smooth on
run "amb-boost-$SUFFIX" --lighting leaf --ambient-boost on
for tag in "amb-smooth-$SUFFIX" "amb-boost-$SUFFIX"; do
  echo "  $(grep -a 'capture: ambient-cube' "$OUT/$tag.log" | tail -1)"
done
same_field R2 "amb-smooth-$SUFFIX" "ambient-cube" "smooth" 1
same_field R2 "amb-smooth-$SUFFIX" "ambient-cube" "boost" 0
same_field R2 "amb-smooth-$SUFFIX" "ambient-cube" "arm" 0
same_field R2 "amb-boost-$SUFFIX" "ambient-cube" "smooth" 0
same_field R2 "amb-boost-$SUFFIX" "ambient-cube" "boost" 1
same_field R2 "amb-boost-$SUFFIX" "ambient-cube" "arm" 0
frame_pair R2 "amb-off-$SUFFIX" "amb-smooth-$SUFFIX" want-same
frame_pair R2 "amb-off-$SUFFIX" "amb-boost-$SUFFIX" want-same

echo "-- R3 default axes: both switches on, no leaf ambient axis"
run "amb-def-off-$SUFFIX"
run "amb-def-on-$SUFFIX" --ambient-smooth on --ambient-boost on
for tag in "amb-def-off-$SUFFIX" "amb-def-on-$SUFFIX"; do
  echo "  $(grep -a 'capture: ambient-cube' "$OUT/$tag.log" | tail -1)"
done
same_field R3 "amb-def-off-$SUFFIX" "ambient-cube" "arm" 0
same_field R3 "amb-def-on-$SUFFIX" "ambient-cube" "arm" 0
same_field R3 "amb-def-off-$SUFFIX" "ambient-cube" "smooth" 0
same_field R3 "amb-def-on-$SUFFIX" "ambient-cube" "smooth" 1
frame_pair R3 "amb-def-off-$SUFFIX" "amb-def-on-$SUFFIX" want-same

echo "-- R4 illegal value is refused, not read as off"
probe() { # probe <flag> <value> <want-rc> <label>
  local flag="$1" value="$2" want="$3" label="$4" rc
  rm -f "$OUT/reject-$label.bmp" "$OUT/reject-$label.log"
  timeout 300 "$EXE" --tf-root "$TF" --demo "$DEMO" --audio-disabled --hidden-window \
    --settings-file "$(abs_win_path "$ISO_SETTINGS")" \
    --ui-settings-file "$(abs_win_path "$ISO_UI")" \
    --capture-tick "$TICK" --capture-frame "$(abs_win_path "$OUT/reject-$label.bmp")" \
    "$flag" "$value" > "$OUT/reject-$label.log" 2>&1
  rc=$?
  echo "  $flag $value -> rc=$rc (want $want)"
  [ "$rc" -eq "$want" ] && echo "  ok R4 $label" || { echo "  FAIL R4 $label rc=$rc want $want"; fail=1; }
}
probe --ambient-smooth maybe 13 smooth-illegal
probe --ambient-boost maybe 13 boost-illegal
probe --ambient-smooth OFF 13 smooth-uppercase

if [ "$fail" -eq 0 ]; then echo "LT4-AMBIENT-CAPTURE=PASS suffix=$SUFFIX"; exit 0; fi
echo "LT4-AMBIENT-CAPTURE=FAIL suffix=$SUFFIX"
exit 1
