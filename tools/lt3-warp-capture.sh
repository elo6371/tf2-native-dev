#!/usr/bin/env bash
# lt3-warp-capture.sh -- LT-3 (diffuse warp) A-column capture driver.
#
# WHAT THIS PROVES, AND WITH WHICH FRAME
#   R1  the pair the acceptance doc names: same tick, OFF (no --model-lightwarp)
#       vs ON (--model-lightwarp on). OFF must print "capture: model-lightwarp
#       arm=0", ON must print arm=1 with state=Parsed, and the two frames must
#       NOT be the same picture -- an arm that flips a constant and never
#       reaches the pixel is exactly the no-op this column exists to catch.
#   R2  the same pair with the two other axes held OFF: --viewmodel-phong off
#       --lighting-preset clean-matte. The warp arm must still read 1 and still
#       move pixels on its own, which is what "the axes are independent" means
#       operationally (LT-3-ACCEPTANCE.md section 0, A column, second bullet).
#   R3  R2 plus --lighting basic: now both arms are on at once and BOTH lines
#       must read 1 ("capture: model-lighting arm=1" under clean-matte + phong
#       off), so the record shows the warp arm did not have to be smuggled in
#       through the lighting arm to be visible.
#
# WHY THE FRAMES ARE COMPARED, NOT EYEBALLED
#   The first implementation put the t13 sample inside modelLightingRgb, which
#   only runs when lightingParams.x > 0.5. At the default lighting mode x is 0,
#   so ON and OFF produced byte-identical frames while every trace line said
#   arm=1. A reading is not a pixel; this script requires both.
#
# COLOUR GATE (D-42, shared with r1b-ray-parity-check.sh)
#   colors<=2 is a BLANK FRAME -> INVALID, never PASS. tools/frame-validity-gate.sh
#   owns that rule for every column; a frame that fails it cannot carry a claim.
#
# GEOMETRY
#   1280x720 is the OUTER window; the capture is the 1264x681 client area, the
#   size the pins in this repo were measured at (tools/window-pin-check.sh:8).
#
# Usage: bash tools/lt3-warp-capture.sh [tag-suffix]
# Env: LT3_TICK (default 2000), LT3_OUT (default .scratch/lt3-capture),
#      LT3_EXPECT (default 1264x681), TF2_NATIVE_WINDOW_SIZE (default 1280x720)
# Exit: 0 every reading matched and every frame pair differs; 1 a claim failed;
#       2 usage/environment (missing exe, demo, tf root).
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

EXE=native/build-nmake/tf2_demo_native.exe
TF="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
DEMO="E:/demo测试/cp_sultry_b8a/STV/f63a7a2040379d7d6a8414f76bbb81dc_matcha-20260703-1442-cp_sultry_b8a.dem"
VIEWMODEL="models/weapons/v_models/v_scattergun_scout.mdl"
TICK="${LT3_TICK:-2000}"
OUT="${LT3_OUT:-.scratch/lt3-capture}"
EXPECT="${LT3_EXPECT:-1264x681}"
SUFFIX="${1:-run}"
mkdir -p "$OUT" || exit 2

for path in "$EXE" "$DEMO" "$TF"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

. "$(dirname "$0")/../verify-iso.sh"
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-lt3warp.XXXXXX") || exit 2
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

# read_arm <tag> <line-kind>  -- arm= out of a capture: line in the stdout log.
# The capture: lines are printf'd to stdout by the renderer, not written to the
# trace file, so they are read from .log. Reading them from .trace found nothing
# and printed "none" in the first pass of this column.
read_arm() {
  grep -a "capture: $2" "$OUT/$1.log" | tail -1 | sed -n "s/.*arm=\([0-9]*\).*/\1/p"
}

# frame_pair <phase> <off-tag> <on-tag>  -- colour gate both, then require a
# real pixel difference between them.
frame_pair() {
  local phase="$1" off_tag="$2" on_tag="$3"
  for tag in "$off_tag" "$on_tag"; do
    if [ ! -s "$OUT/$tag.bmp" ]; then echo "  FAIL $phase missing $tag.bmp"; fail=1; continue; fi
    bash tools/frame-validity-gate.sh --expect "$EXPECT" --label "$phase-$tag" "$OUT/$tag.bmp" || fail=1
  done
  local delta differing
  delta=$(python tools/bmp-frame-delta.py "$OUT/$off_tag.bmp" "$OUT/$on_tag.bmp" 2>&1)
  if [ $? -ne 0 ]; then
    echo "  $delta"; echo "  FAIL $phase frames could not be compared"; fail=1; return
  fi
  differing=$(printf '%s' "$delta" | sed -n "s/^pixels=[0-9]* differing=\([0-9]*\).*/\1/p")
  echo "  $delta"
  if [ "${differing:-0}" -eq 0 ]; then
    echo "  FAIL $phase ON frame is pixel-identical to OFF -- the arm never reached the pixel"
    fail=1
  else
    echo "  ok $phase ON differs from OFF in $differing pixels"
  fi
}

echo "== lt3 warp capture suffix=$SUFFIX tick=$TICK expect=$EXPECT"

echo "-- R1 default axes: OFF vs --model-lightwarp on"
run "warp-off-$SUFFIX"
run "warp-on-$SUFFIX" --model-lightwarp on
arm_off=$(read_arm "warp-off-$SUFFIX" "model-lightwarp")
arm_on=$(read_arm "warp-on-$SUFFIX" "model-lightwarp")
echo "  $(grep -a 'capture: model-lightwarp' "$OUT/warp-off-$SUFFIX.log" | tail -1)"
echo "  $(grep -a 'capture: model-lightwarp' "$OUT/warp-on-$SUFFIX.log" | tail -1)"
[ "${arm_off:-x}" = "0" ] || { echo "  FAIL R1 OFF arm!=0 (got ${arm_off:-none})"; fail=1; }
[ "${arm_on:-x}" = "1" ] || { echo "  FAIL R1 ON arm!=1 (got ${arm_on:-none})"; fail=1; }
if grep -a "capture: model-lightwarp" "$OUT/warp-on-$SUFFIX.log" | tail -1 | grep -q "state=Parsed"; then
  echo "  ok R1 ON state=Parsed (path resolved to a real VTF)"
else
  echo "  FAIL R1 ON state is not Parsed"; fail=1
fi
frame_pair R1 "warp-off-$SUFFIX" "warp-on-$SUFFIX"

echo "-- R2 warp alone: --viewmodel-phong off --lighting-preset clean-matte, both states"
COMBO=(--viewmodel-phong off --lighting-preset clean-matte)
run "combo-off-$SUFFIX" "${COMBO[@]}"
run "combo-on-$SUFFIX" "${COMBO[@]}" --model-lightwarp on
c_off=$(read_arm "combo-off-$SUFFIX" "model-lightwarp")
c_on=$(read_arm "combo-on-$SUFFIX" "model-lightwarp")
l_on=$(read_arm "combo-on-$SUFFIX" "model-lighting")
echo "  $(grep -a 'capture: model-lightwarp' "$OUT/combo-on-$SUFFIX.log" | tail -1)"
echo "  $(grep -a 'capture: model-lighting' "$OUT/combo-on-$SUFFIX.log" | tail -1)"
[ "${c_off:-x}" = "0" ] || { echo "  FAIL R2 combo-OFF arm!=0 (got ${c_off:-none})"; fail=1; }
[ "${c_on:-x}" = "1" ] || { echo "  FAIL R2 combo-ON arm!=1 (got ${c_on:-none})"; fail=1; }
[ "${l_on:-x}" = "0" ] || { echo "  note R2 lighting arm=${l_on:-none} (no --lighting basic)"; }
frame_pair R2 "combo-off-$SUFFIX" "combo-on-$SUFFIX"

echo "-- R3 both arms at once: R2 args plus --lighting basic"
run "both-on-$SUFFIX" "${COMBO[@]}" --lighting basic --model-lightwarp on
b_warp=$(read_arm "both-on-$SUFFIX" "model-lightwarp")
b_light=$(read_arm "both-on-$SUFFIX" "model-lighting")
echo "  $(grep -a 'capture: model-lightwarp' "$OUT/both-on-$SUFFIX.log" | tail -1)"
echo "  $(grep -a 'capture: model-lighting' "$OUT/both-on-$SUFFIX.log" | tail -1)"
[ "${b_warp:-x}" = "1" ] || { echo "  FAIL R3 warp arm!=1 (got ${b_warp:-none})"; fail=1; }
[ "${b_light:-x}" = "1" ] || { echo "  FAIL R3 model-lighting arm!=1 under clean-matte + phong off (got ${b_light:-none})"; fail=1; }
if grep -a "capture: model-lightwarp" "$OUT/both-on-$SUFFIX.log" | tail -1 | grep -q "state=Parsed"; then
  echo "  ok R3 warp still Parsed with the lighting arm on"
else
  echo "  FAIL R3 warp state is not Parsed"; fail=1
fi

if [ "$fail" -eq 0 ]; then echo "LT3-WARP-CAPTURE=PASS suffix=$SUFFIX"; exit 0; fi
echo "LT3-WARP-CAPTURE=FAIL suffix=$SUFFIX"
exit 1
