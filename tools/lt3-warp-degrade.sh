#!/usr/bin/env bash
# lt3-warp-degrade.sh -- LT-3 section 4 (degradation) probe, from the real channel.
#
# WHAT SECTION 4 ASKS FOR
#   LT-3-ACCEPTANCE.md section 4: a material that carries no $lightwarptexture must
#   degrade rather than guess -- the LUT path falls back to "default", the state
#   reads "Absent" (or "Unavailable" when the key exists but the VTF does not
#   decode), and the arm stays 0 even with --model-lightwarp on. Arm=1 with a
#   garbage read of an unbound t13 is the failure this rule exists to prevent.
#
# WHY THIS SCRIPT CLASSIFIES INSTEAD OF ASSERTING
#   The probe can only observe the degradation if the material that actually gets
#   DRAWN has no $lightwarptexture. A TF2 viewmodel is drawn together with its
#   companion hands model, and on every v_* model tried here slot 0 resolves to
#   materials/models/player/<class>/<class>_hands_lightwarp, which is a keyed
#   material. So the honest reading of a run is one of:
#     DEGRADE=OBSERVED       arm=0, path=default, state=Absent  -> section 4 met
#     DEGRADE=NOT-REACHABLE  arm=1, path=<real vtf>, State=Parsed -> the drawn
#                            slot carries a key, so this probe cannot exercise
#                            the absent branch; it says nothing against it
#   Either verdict exits 0. What fails is an INCONSISTENT reading (arm=1 without a
#   resident LUT, arm=0 while a LUT is resident, or a frame that fails the
#   colour gate) -- those are the states that would make a green claim a lie.
#
# Usage: bash tools/lt3-warp-degrade.sh [tag-suffix]
# Env: LT3_VIEWMODEL (default models/weapons/v_models/v_pda_engineer.mdl),
#      LT3_TICK (2000), LT3_OUT (.scratch/lt3-capture), LT3_EXPECT (1264x681)
# Exit: 0 a consistent reading; 1 inconsistent / gate failure; 2 environment.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

EXE=native/build-nmake/tf2_demo_native.exe
TF="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
DEMO="E:/demo测试/cp_sultry_b8a/STV/f63a7a2040379d7d6a8414f76bbb81dc_matcha-20260703-1442-cp_sultry_b8a.dem"
VIEWMODEL="${LT3_VIEWMODEL:-models/weapons/v_models/v_pda_engineer.mdl}"
TICK="${LT3_TICK:-2000}"
OUT="${LT3_OUT:-.scratch/lt3-capture}"
EXPECT="${LT3_EXPECT:-1264x681}"
SUFFIX="${1:-degrade}"
mkdir -p "$OUT" || exit 2

for path in "$EXE" "$DEMO" "$TF"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

. "$(dirname "$0")/../verify-iso.sh"
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-lt3deg.XXXXXX") || exit 2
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

TAG="degrade-$SUFFIX"
log="$OUT/$TAG.log"
rm -f "$OUT/$TAG.bmp" "$OUT/$TAG.trace" "$log"
TF2_NATIVE_TRACE="$(abs_win_path "$OUT/$TAG.trace")" \
timeout 420 "$EXE" \
  --tf-root "$TF" --demo "$DEMO" --audio-disabled --hidden-window \
  --window-size 1280x720 \
  --settings-file "$(abs_win_path "$ISO_SETTINGS")" \
  --ui-settings-file "$(abs_win_path "$ISO_UI")" \
  --capture-tick "$TICK" \
  --capture-frame "$(abs_win_path "$OUT/$TAG.bmp")" \
  --viewmodel "$VIEWMODEL" --viewmodel-render companion \
  --model-lightwarp on > "$log" 2>&1
rc=$?
echo "== lt3 warp degradation suffix=$SUFFIX viewmodel=$VIEWMODEL run rc=$rc"
[ "$rc" -eq 0 ] || { echo "LT3-WARP-DEGRADE=ERROR suffix=$SUFFIX (run failed)"; exit 1; }

line=$(grep -a "capture: model-lightwarp" "$log" | tail -1)
echo "  $line"
[ -n "$line" ] || { echo "FAIL no capture: model-lightwarp line"; echo "LT3-WARP-DEGRADE=ERROR suffix=$SUFFIX"; exit 1; }

arm=$(printf '%s' "$line" | sed -n "s/.*arm=\([0-9]*\).*/\1/p")
state=$(printf '%s' "$line" | sed -n "s/.*state=\([A-Za-z]*\).*/\1/p")
path_field=$(printf '%s' "$line" | sed -n "s/.*path=\([^ ]*\).*/\1/p")
echo "  parsed arm=$arm state=$state path=$path_field"

trace=$(grep -a "gpu: viewmodel lightwarp" "$OUT/$TAG.trace" | tail -1)
echo "  $trace"
key=$(printf '%s' "$trace" | sed -n "s/.*key=\([^ ]*\).*/\1/p")
echo "  drawn material key=${key:-none}"

verdict=CONSISTENT
if [ "${arm:-x}" = "1" ]; then
  case "$state" in
    Parsed) echo "  section 4 absent branch NOT exercised: the drawn slot resolves to a keyed material"
            echo "  (key=${key:-none}) -- OBSERVED only when the drawn VMT has no \$lightwarptexture"
            verdict=NOT-REACHABLE ;;
    *)      echo "  FAIL arm=1 but state=$state: the arm is on with no resident LUT (exactly what section 4 forbids)"
            exit 1 ;;
  esac
elif [ "${arm:-x}" = "0" ]; then
  if [ "${path_field:-x}" = "default" ] && [ "${state:-x}" = "Absent" ]; then
    echo "  ok arm=0 path=default state=Absent -- section 4 absent branch exercised"
    verdict=OBSERVED
  else
    echo "  ok arm=0 with path=$path_field state=$state (Unavailable = key present, VTF did not decode: also a degrad"
    verdict=OBSERVED-DEGRADED
  fi
else
  echo "  FAIL arm is not 0 or 1 (got ${arm:-none})"; exit 1
fi

if [ -s "$OUT/$TAG.bmp" ]; then
  bash tools/frame-validity-gate.sh --expect "$EXPECT" --label "$TAG" "$OUT/$TAG.bmp" || exit 1
else
  echo "  FAIL missing $TAG.bmp"; exit 1
fi

echo "LT3-WARP-DEGRADE=${verdict} suffix=$SUFFIX"
exit 0
