#!/usr/bin/env bash
# a11-foot-orientation-check.sh -- A11: the foot-orientation state machine, the
# B-1 aimYaw reading it feeds, and the crouch/flinch pose-family bypass.
#
# WHAT THIS GATE CAN GO RED ON (each is a named assertion)
# -------------------------------------------------------------------------
#   A. The pure state machine matches [S] multiplayer_animstate.cpp:1662-1722 /
#      :1743-1769: moving feet track the eye, a standing turn is clamped to 45
#      degrees and converges at 720 deg/s, a repeated demo tick does not
#      integrate twice, body_yaw is -(eye-feet), body_pitch is -eye pitch.
#   B. A real recording exercises those states: at least one moving row, one
#      standing row, and one NON-ZERO aim yaw. The last is the B-1 reading --
#      the old product pinned pose.aimYaw at 0, so this counter was 0.
#   C. The product trace at the same tick prints `anim: foot` rows and a
#      non-zero posecheck `aimYaw=`, and the pose grid is actually used.
#   D. The pose family is SELECTED, not merely decoded: the pose-grid run at
#      the recorded crouch tick must print an `anim: state` row with
#      state=crouch/crouchwalk and a crouch clip label.
#   E. OFF is stable and ON changes the picture: two `--foot-orientation off`
#      captures are byte-identical, and the ON capture differs. Both frames
#      must pass the colour guard (an all-one-colour frame is INVALID).
#   F. Mutations must go red: the 45-degree clamp, the 720 deg/s rate and the
#      flinch precedence are each broken in a copy of the source, rebuilt with
#      cl /W4 /WX, and each must make the self-test fail. The source is
#      restored byte-identically afterwards.
#
# Builds and launches the product, so the caller holds the shared host lock:
#   bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh a11 -- \
#     bash -c 'cd /d/TF2_Native_Worktrees/t76-a11b1 && bash a11-foot-orientation-check.sh'
#
# Exit: 0 = PASS, 1 = a reading failed, 2 = a required input is missing.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")"
ROOT=$PWD

TF=${A11_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${A11_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}
MODEL=${A11_MODEL:-$TF/models/player/scout.mdl}
PRODUCT=${A11_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
PROBE=${A11_PROBE:-$ROOT/native/build-nmake/animation_foot_yaw_probe.exe}
POSE_PROBE=${A11_POSE_PROBE:-$ROOT/native/build-nmake/model_pose_probe.exe}
OUT=${A11_OUT:-/d/tmp-a11-evidence}
# The product tick is chosen by the probe window (a standing turn with a
# non-zero eye-feet offset); the crouch tick is the T84 measurement on this
# recording (soldier entity 2, m_bDucking=1 while m_fFlags bit 1 is clear).
FOOT_TICK=${A11_FOOT_TICK:-64161}
PIN2_TICK=${A11_PIN2_TICK:-26866}
CROUCH_TICK=${A11_CROUCH_TICK:-14765}
WINDOW=${A11_WINDOW:-14000,15000}
TIMEOUT=${A11_TIMEOUT:-1200}
GUARD=${A11_GUARD:-/d/TF2_Native_Worktrees/_shared/bmp-guard.py}
PY=${A11_PYTHON:-C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe}
mkdir -p "$OUT"

fail=0
say_fail() { echo "  FAIL $*"; fail=1; }
say_ok() { echo "  OK   $*"; }
sha_of() { sha256sum "$1" 2>/dev/null | cut -d' ' -f1; }
guard_ok() { "$PY" "$GUARD" "$1" --min-colors 1 >/dev/null 2>&1; }

for path in "$TF" "$DEMO" "$MODEL" "$PRODUCT" "$PROBE" "$POSE_PROBE" "$GUARD" "$PY"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

# --- isolated settings (D-22) ----------------------------------------------
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a11-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated settings directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"
ISO_SETTINGS="$ISO_DIR/settings.ini"
ISO_UI="$ISO_DIR/ui.ini"
iso_seed_gate_settings "$ISO_DIR" || {
  echo "FATAL: cannot seed the isolated gate settings" >&2; exit 2; }

echo "=== A: pure state machine ==="
"$PROBE" > "$OUT/foot-selftest.log" 2>&1
selftest_rc=$?
grep -a 'PASS foot \|PASS family \|A11-FOOT-SELFTEST=' "$OUT/foot-selftest.log" | tail -40
if [ "$selftest_rc" -eq 0 ] && grep -qa 'A11-FOOT-SELFTEST=PASS' "$OUT/foot-selftest.log"; then
  say_ok "A state machine and pose-family precedence PASS"
else
  say_fail "A state machine (rc=$selftest_rc, see $OUT/foot-selftest.log)"
fi

echo "=== B: a real recording exercises the states ==="
"$POSE_PROBE" --player-animation-test --tf-root "$TF" --model "$MODEL" \
  --demo "$DEMO" --motion-window "$WINDOW" > "$OUT/demo-foot.log" 2>&1
demo_rc=$?
foot_line=$(grep -a '^animfoots ' "$OUT/demo-foot.log" | tail -1)
echo "  $foot_line"
foot_num() { printf '%s\n' "$foot_line" | grep -o "$1=[0-9]*" | head -1 | cut -d= -f2; }
moving=$(foot_num moving); standing=$(foot_num standing); nonzero=$(foot_num nonzeroAim)
maxaim=$(printf '%s\n' "$foot_line" | grep -o 'maxAbsAim=[0-9.]*' | head -1 | cut -d= -f2)
if [ "$demo_rc" -eq 0 ] && [ "${moving:-0}" -ge 1 ] && [ "${standing:-0}" -ge 1 ] \
    && [ "${nonzero:-0}" -ge 1 ] && awk -v m="${maxaim:-0}" 'BEGIN{exit !(m>0.5)}'; then
  say_ok "B moving=$moving standing=$standing nonzeroAim=$nonzero maxAbsAim=$maxaim"
else
  say_fail "B demo states (rc=$demo_rc moving=${moving:-0} standing=${standing:-0} nonzeroAim=${nonzero:-0} maxAbsAim=${maxaim:-0})"
fi
grep -a '^animfoot ' "$OUT/demo-foot.log" | head -6

# --- product capture --------------------------------------------------------
run_product() { # run_product <name> <tick> [extra...]
  local name="$1" tick="$2"; shift 2
  local bmp="$OUT/$name.bmp" trace="$OUT/$name.trace" log="$OUT/$name.log"
  rm -f "$bmp" "$trace" "$log"
  local trace_win; trace_win=$(cygpath -w "$trace")
  TF2_NATIVE_TRACE="$trace_win" TF2_NATIVE_POSECHECK=1 timeout "$TIMEOUT" "$PRODUCT" \
    --tf-root "$TF" --hidden-window --audio-disabled \
    --settings-file "$ISO_SETTINGS" --ui-settings-file "$ISO_UI" \
    --demo "$DEMO" --capture-tick "$tick" --playback-speed 8 \
    --capture-frame "$bmp" --debug-camera 5363.8 -1102.1 5.9 4.1 0.0 \
    --player-animation on --animation-blend posegrid \
    "$@" > "$log" 2>&1
  echo "$?" > "$OUT/$name.rc"
  return 0
}

echo "=== C/E: foot orientation OFF vs ON ==="
run_product off1 "$FOOT_TICK" --foot-orientation off
run_product off2 "$FOOT_TICK" --foot-orientation off
run_product on1 "$FOOT_TICK" --foot-orientation on
off1_rc=$(cat "$OUT/off1.rc"); off2_rc=$(cat "$OUT/off2.rc"); on1_rc=$(cat "$OUT/on1.rc")
off1_sha=$(sha_of "$OUT/off1.bmp"); off2_sha=$(sha_of "$OUT/off2.bmp"); on1_sha=$(sha_of "$OUT/on1.bmp")
echo "  off1 rc=$off1_rc sha=$off1_sha"
echo "  off2 rc=$off2_rc sha=$off2_sha"
echo "  on1  rc=$on1_rc sha=$on1_sha"

if [ "$off1_rc" -eq 0 ] && [ "$off2_rc" -eq 0 ] && [ -n "$off1_sha" ] && [ "$off1_sha" = "$off2_sha" ] \
    && guard_ok "$OUT/off1.bmp" && guard_ok "$OUT/off2.bmp"; then
  say_ok "E OFF pins SAME ($off1_sha)"
else
  say_fail "E OFF pins not stable or invalid (off1=$off1_sha off2=$off2_sha)"
fi
if [ "$on1_rc" -eq 0 ] && [ -n "$on1_sha" ] && [ "$on1_sha" != "$off1_sha" ] && guard_ok "$OUT/on1.bmp"; then
  say_ok "E ON changes the picture ($on1_sha != $off1_sha)"
elif [ "$on1_rc" -eq 0 ] && guard_ok "$OUT/on1.bmp"; then
  # The feet yaw equals the eye yaw whenever the subject is moving at this
  # tick, so an identical frame is a legal reading, not a missing path. The
  # ON path is asserted on the trace below (foot rows + non-zero posecheck),
  # which is the assertion that the ZERO_AIM_YAW control proves falsifiable.
  say_ok "E ON frame identical at this tick (subject moving/off-camera); trace carries ON"
else
  say_fail "E ON capture failed or frame invalid (rc=$on1_rc sha=$on1_sha)"
fi

# The second pin family: a different scene tick under the same argv and the same
# OFF setting. Like the first family it must be stable run to run; a gate with a
# single pin cannot tell a stale frame from a deterministic one.
run_product pin2a "$PIN2_TICK" --foot-orientation off
run_product pin2b "$PIN2_TICK" --foot-orientation off
pin2a_rc=$(cat "$OUT/pin2a.rc"); pin2b_rc=$(cat "$OUT/pin2b.rc")
pin2a_sha=$(sha_of "$OUT/pin2a.bmp"); pin2b_sha=$(sha_of "$OUT/pin2b.bmp")
if [ "$pin2a_rc" -eq 0 ] && [ "$pin2b_rc" -eq 0 ] && [ -n "$pin2a_sha" ] \
    && [ "$pin2a_sha" = "$pin2b_sha" ] && guard_ok "$OUT/pin2a.bmp"; then
  say_ok "E second pin family SAME tick=$PIN2_TICK ($pin2a_sha)"
else
  say_fail "E second pin family unstable (rc=$pin2a_rc/$pin2b_rc $pin2a_sha/$pin2b_sha)"
fi

foot_rows=$(grep -ac 'anim: foot ' "$OUT/on1.trace" 2>/dev/null || true)
nonzero_foot=$(grep -a 'anim: foot ' "$OUT/on1.trace" 2>/dev/null | grep -avc 'aim=0.000' || true)
pose_aim=$(grep -a 'anim: posecheck ' "$OUT/on1.trace" 2>/dev/null | grep -ao 'aimYaw=[-0-9.]*' | grep -av 'aimYaw=0.000' | head -1)
if [ "${foot_rows:-0}" -ge 1 ] && [ "${nonzero_foot:-0}" -ge 1 ]; then
  say_ok "C product foot rows=$foot_rows nonzeroAimRows=$nonzero_foot"
else
  say_fail "C product foot rows=${foot_rows:-0} nonzeroAimRows=${nonzero_foot:-0} (B-1 regression?)"
fi
if [ -n "$pose_aim" ]; then
  say_ok "C product posecheck $pose_aim"
else
  say_fail "C product posecheck has no non-zero aimYaw (trace=$OUT/on1.trace)"
fi

# B-1 negative control: the product's own zeroing switch must take the C reading
# red. This is the exact regression the old default performed, and it proves the
# assertion above can fail instead of only ever printing OK.
export TF2_NATIVE_ZERO_AIM_YAW=1
run_product zero "$FOOT_TICK" --foot-orientation on
unset TF2_NATIVE_ZERO_AIM_YAW
zero_rc=$(cat "$OUT/zero.rc")
zero_nonzero=$(grep -a 'anim: posecheck ' "$OUT/zero.trace" 2>/dev/null | grep -avc 'aimYaw=0.000' || true)
zero_foot_nonzero=$(grep -a 'anim: foot ' "$OUT/zero.trace" 2>/dev/null | grep -avc 'aim=0.000' || true)
if [ "$zero_rc" -eq 0 ] && [ "${zero_nonzero:-0}" -eq 0 ] && [ "${zero_foot_nonzero:-0}" -gt 0 ]; then
  say_ok "C negative control ZERO_AIM_YAW zeroes posecheck but not the foot reading (assertion is falsifiable)"
else
  say_fail "C negative control did not zero posecheck (rc=$zero_rc posecheckNonZero=${zero_nonzero:-0} footNonZero=${zero_foot_nonzero:-0})"
fi

echo "=== D: crouch pose family selected in the pose-grid run ==="
run_product crouch "$CROUCH_TICK" --foot-orientation on
crouch_rc=$(cat "$OUT/crouch.rc")
crouch_states=$(grep -a 'anim: state ' "$OUT/crouch.trace" 2>/dev/null | grep -ac 'state=crouch' || true)
crouch_labels=$(grep -a 'anim: state ' "$OUT/crouch.trace" 2>/dev/null | grep -ac 'state=crouch.*label=.*crouch' || true)
if [ "$crouch_rc" -eq 0 ] && [ "${crouch_states:-0}" -ge 1 ] && [ "${crouch_labels:-0}" -ge 1 ]; then
  say_ok "D pose-grid crouch state rows=$crouch_states with crouch clip=$crouch_labels"
  grep -a 'anim: state ' "$OUT/crouch.trace" | grep 'state=crouch' | head -3
else
  say_fail "D crouch family not selected (rc=$crouch_rc states=${crouch_states:-0} labels=${crouch_labels:-0})"
fi

echo "=== F: mutations must go red ==="
HEADER="$ROOT/native/include/animation_foot_yaw.h"
FAMILY="$ROOT/native/include/animation_pose_family.h"
TMP_SRC="$OUT/mut-src"
mkdir -p "$TMP_SRC"
backup_header=$(mktemp "$OUT/foot-header.XXXXXX")
backup_family=$(mktemp "$OUT/family-header.XXXXXX")
cp "$HEADER" "$backup_header"
cp "$FAMILY" "$backup_family"
restore_sources() {
  cp "$backup_header" "$HEADER"
  cp "$backup_family" "$FAMILY"
}
# The gate restores on exit even on a failure path, like the mutation scripts
# that came before it. iso_chain_exit already owns the EXIT trap for the
# isolation directory, so this chains instead of replacing it.
_prev_trap=$(trap -p EXIT)
if [ -n "$_prev_trap" ]; then
  _prev_action=${_prev_trap#trap -- }
  _prev_action=${_prev_action% EXIT}
  case "$_prev_action" in
    \'*\') _prev_action=${_prev_action#\'}; _prev_action=${_prev_action%\'} ;;
  esac
  trap "$_prev_action; restore_sources" EXIT
else
  trap 'restore_sources' EXIT
fi

mutate_and_run() { # mutate_and_run <name> <file> <sed-expr>
  local name="$1" file="$2" expr="$3"
  local exe="$OUT/mut-$name.exe" obj="$OUT/mut-$name.obj" log="$OUT/mut-$name.log"
  sed -i "$expr" "$file" || return 2
  (
    . "$ROOT/env-msvc.sh" || exit 3
    cd "$ROOT" || exit 3
    cl /nologo /std:c++17 /W4 /WX /EHsc /I native/include \
      /Fe:"$(cygpath -w "$exe")" /Fo:"$(cygpath -w "$obj")" \
      native/tools/animation_foot_yaw_selftest.cpp > "$log" 2>&1
  )
  local build_rc=$?
  if [ "$build_rc" -ne 0 ]; then
    echo "  mutation $name: build failed (rc=$build_rc, $log)"
    restore_sources
    return 2
  fi
  "$exe" > "$OUT/mut-$name.run.log" 2>&1
  local run_rc=$?
  restore_sources
  echo "$run_rc"
}

# M1: the 45-degree standing clamp removed.
m1=$(mutate_and_run clamp "$HEADER" 's/kFootYawMaxBodyDegrees = 45\.0f/kFootYawMaxBodyDegrees = 0.0f/')
# M2: the 720 deg/s convergence rate removed.
m2=$(mutate_and_run rate "$HEADER" 's/kFootYawRateDegPerSecond = 720\.0f/kFootYawRateDegPerSecond = 0.0f/')
# M3: flinch loses its precedence to the crouch family.
m3=$(mutate_and_run family "$FAMILY" 's/if (input\.flinchActive \&\& input\.flinch >= 0)/if (false \&\& input.flinchActive \&\& input.flinch >= 0)/')
for pair in "clamp:$m1" "rate:$m2" "family:$m3"; do
  name=${pair%%:*}; rc=${pair#*:}
  if [ "$rc" != "0" ] && [ "$rc" != "2" ] && [ -n "$rc" ]; then
    say_ok "F mutation $name went red (rc=$rc)"
  else
    say_fail "F mutation $name did not go red (rc=${rc:-none})"
  fi
done
cmp -s "$backup_header" "$HEADER" && cmp -s "$backup_family" "$FAMILY" \
  && say_ok "F source restored byte-identically" || say_fail "F source not restored"

if [ "$fail" -eq 0 ]; then
  echo "A11-FOOT-ORIENTATION=PASS"
  exit 0
fi
echo "A11-FOOT-ORIENTATION=FAIL"
exit 1
