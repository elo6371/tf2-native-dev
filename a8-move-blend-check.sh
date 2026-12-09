#!/usr/bin/env bash
# a8-move-blend-check.sh -- A8: Source's 9-way/8-way movement blend, the
# move_x/move_y parameters it writes, and the 3-way triangle inside a 2x2 grid.
#
# WHAT THIS GATE CAN GO RED ON (each is a named assertion)
# -------------------------------------------------------------------------
#   A. The pure rules match [S] multiplayer_animstate.cpp:1516-1599 /
#      1477-1503 / 900-911 and public/bone_setup.cpp:1847-1922: all eight
#      directions are pushed to the [-1,1] box edge, speed below the authored
#      ground speed scales the result, not moving writes (0,0), the 8-way leg
#      type writes move_yaw/move_scale, the "robot2" keyvalue selects 8-way,
#      and locomotion above the threshold is the RUN activity.
#   B. The real poseGridCoordinates consumes those parameters: at full speed the
#      eight directions select the eight boundary cells of a 3x3 grid (forward
#      is row 1, column 2 = cell 5, then clockwise), the centre input selects
#      cell 4, an interior half-speed lookup takes the 3-way triangle (three
#      cells, no fourth slot), and the same lookup with the flag off keeps all
#      four bilinear corners.
#   C. Mutations must go red: (M1) revert the box push to the old circular
#      scaling, (M2) break the diagonal clamp. Each is compiled with /W4 /WX,
#      must make the probe fail, and the source is restored byte-identically.
#   D. The two REGISTERED pin families (D84-7 §1.2/§1.3) are byte-identical:
#      alpha is anim-off + posegrid at 64161, beta is the product default
#      (legacy blend) + outline at 26866. A8 runs default-off, so neither moves.
#
# Builds and launches the product, so the caller holds the shared host lock:
#   bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh a8 -- \
#     bash -c 'cd /d/TF2_Native_Worktrees/t80-a8 && bash a8-move-blend-check.sh'
#
# Exit: 0 = PASS, 1 = a reading failed, 2 = a required input is missing.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")"
ROOT=$PWD
# The probe build and every mutation compile through CMake with the product's
# toolchain; source the same shim the other gates use so cl.exe is on PATH.
. "$ROOT/env-msvc.sh" || { echo "FATAL: cannot enter the MSVC environment" >&2; exit 3; }

TF=${A8_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${A8_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}
PRODUCT=${A8_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
PROBE=${A8_PROBE:-$ROOT/native/build-nmake/animation_move_blend_probe.exe}
OUT=${A8_OUT:-/d/tmp-a8-evidence}
HEADER=$ROOT/native/include/animation_move_blend.h
ALPHA_TICK=${A8_ALPHA_TICK:-64161}
PIN2_TICK=${A8_PIN2_TICK:-26866}
# The registered families (D84-7-PIN-REREGISTRATION-PLAN §1.2/§1.3).
# Re-baselined 2026-12-07 (w10-pins) after the 12-05/12-06 renderer work:
#   0dd18cf8 "Integrate replay audio, workspace overlays and model fixes" fixed
#            the player model (old beta frame was a flat red silhouette),
#   122b25db added world-space name labels via hudUpdateSceneText (beta passes
#            --outline on, so these labels are in the beta frame; alpha does not).
# Old values, no longer reproducible on this tree (kept for audit):
#   alpha 68fc0c59ea909d147c2392932018afdff0f4c711d62ce7bd2951e6a29801d82b
#   beta  4dc4f0517ed6b8f59019132d775d15604ed7e1952eaa546a31df56df243359c5
# Evidence: evidence/pixel-repin/README.md.
ALPHA_PIN=${A8_ALPHA_PIN:-3761b64c798e2d85dcdd7a5cb49688c1458467cf7dafb9970640b86c477d043e}
BETA_PIN=${A8_BETA_PIN:-18812312dad8816fc5c36ac737f7abda7e2a0f398928e50de7b3c4ead7916f25}
TIMEOUT=${A8_TIMEOUT:-1200}
GUARD=${A8_GUARD:-/d/TF2_Native_Worktrees/_shared/bmp-guard.py}
PY=${A8_PYTHON:-C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe}
CMAKE=${A8_CMAKE:-cmake}
mkdir -p "$OUT"

fail=0
say_fail() { echo "  FAIL $*"; fail=1; }
say_ok() { echo "  OK   $*"; }
sha_of() { sha256sum "$1" 2>/dev/null | cut -d' ' -f1; }
guard_ok() { "$PY" "$GUARD" "$1" --min-colors 1 >/dev/null 2>&1; }

for path in "$TF" "$DEMO" "$PRODUCT" "$PROBE" "$GUARD" "$PY" "$HEADER"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

# --- isolated settings (D-22) ----------------------------------------------
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a8-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated settings directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"
ISO_SETTINGS="$ISO_DIR/settings.ini"
ISO_UI="$ISO_DIR/ui.ini"
iso_seed_gate_settings "$ISO_DIR" || {
  echo "FATAL: cannot seed the isolated gate settings" >&2; exit 2; }

build_probe() { # build_probe -- rebuild just the probe (and the one core TU it uses)
  # Touch both consumers so the mutation cannot hide behind a dependency scanner
  # that missed the header: the probe includes it directly, and animation_binding
  # (in tf2_core) is the integration that the grid check exercises.
  touch "$ROOT/native/tools/animation_move_blend_selftest.cpp" \
    "$ROOT/native/src/animation_binding.cpp"
  "$CMAKE" --build "$ROOT/native/build-nmake" --target animation_move_blend_probe > "$OUT/build.log" 2>&1
}

echo "=== A/B: Source movement parameters and the eight-direction grid ==="
"$PROBE" > "$OUT/selftest.log" 2>&1
probe_rc=$?
grep -a '^PASS direction-\|^PASS speed-\|^PASS not-moving\|^PASS zero-ground\|^PASS eight-way\|^PASS leg-type\|^PASS walk-run\|^PASS three-way\|^PASS grid-' "$OUT/selftest.log" | tail -40
direction_pass=$(grep -ac '^PASS direction-' "$OUT/selftest.log" || true)
grid_pass=$(grep -ac '^PASS grid-' "$OUT/selftest.log" || true)
if [ "$probe_rc" -eq 0 ] && grep -qa 'A8-MOVE-BLEND=PASS' "$OUT/selftest.log" \
    && [ "${direction_pass:-0}" -eq 8 ]; then
  say_ok "A selftest PASS (directions=$direction_pass grid=$grid_pass)"
else
  say_fail "A selftest (rc=$probe_rc directions=${direction_pass:-0} grid=${grid_pass:-0}, see $OUT/selftest.log)"
fi

# The eight readings the task asks for, lifted verbatim from the probe.
{
  echo "direction    moveX      moveY"
  grep -aoE 'direction-[a-z-]+ relative=[0-9]+ move=\([-0-9.,]+\)' "$OUT/selftest.log" \
    | sed -E 's/.*(direction-[a-z-]+) relative=[0-9]+ move=\(([-0-9.]+),([-0-9.]+)\)/\1 \2 \3/'
} > "$OUT/directions.txt"
cat "$OUT/directions.txt"

echo "=== C: mutations must go red ==="
HEADER_SHA=$(sha_of "$HEADER")
cp "$HEADER" "$OUT/animation_move_blend.h.orig"

# M1: revert the box push. The 45-degree direction must become the circular
# (0.7071,0.7071) instead of the box edge (1,1), so the direction table fails.
"$PY" -I - "$HEADER" <<'PY'
import sys
path = sys.argv[1]
text = open(path, encoding='utf-8').read()
old = """  const float invScale = (std::max)(std::fabs(x), std::fabs(y));
  if (invScale != 0.0f) {
    x /= invScale;
    y /= invScale;
  }
"""
new = """  // A8 M1 mutation: box push removed (circular scaling).
"""
if text.count(old) != 1:
    raise SystemExit('M1 anchor count=%d' % text.count(old))
open(path, 'w', encoding='utf-8', newline='\n').write(text.replace(old, new, 1))
PY
build_probe
m1_rc=0
"$PROBE" > "$OUT/mutation-m1.log" 2>&1 || m1_rc=$?
if [ "$m1_rc" -ne 0 ] && grep -qa 'A8-MOVE-BLEND=FAIL' "$OUT/mutation-m1.log"; then
  say_ok "C M1 circular-scaling revert goes red (rc=$m1_rc)"
else
  say_fail "C M1 mutation did not go red (rc=$m1_rc)"
fi

# Restore, then M2: break the diagonal clamp so every diagonal reading loses its
# middle weight. The 3-way table and the integration check must fail.
cp "$OUT/animation_move_blend.h.orig" "$HEADER"
"$PY" -I - "$HEADER" <<'PY'
import sys
path = sys.argv[1]
text = open(path, encoding='utf-8').read()
old = 'inline constexpr float kSourceThreeWayDiagonalEpsilon = 0.001f;'
new = 'inline constexpr float kSourceThreeWayDiagonalEpsilon = 1000.0f;'
if text.count(old) != 1:
    raise SystemExit('M2 anchor count=%d' % text.count(old))
open(path, 'w', encoding='utf-8', newline='\n').write(text.replace(old, new, 1))
PY
build_probe
m2_rc=0
"$PROBE" > "$OUT/mutation-m2.log" 2>&1 || m2_rc=$?
if [ "$m2_rc" -ne 0 ] && grep -qa 'A8-MOVE-BLEND=FAIL' "$OUT/mutation-m2.log"; then
  say_ok "C M2 diagonal-clamp mutation goes red (rc=$m2_rc)"
else
  say_fail "C M2 mutation did not go red (rc=$m2_rc)"
fi

# Restore and prove the source is byte-identical before the clean rebuild.
cp "$OUT/animation_move_blend.h.orig" "$HEADER"
restored_sha=$(sha_of "$HEADER")
if [ "$restored_sha" = "$HEADER_SHA" ]; then
  say_ok "C source restored byte-identically ($restored_sha)"
else
  say_fail "C source restore mismatch ($restored_sha != $HEADER_SHA)"
fi
build_probe
"$PROBE" > "$OUT/selftest-restored.log" 2>&1
restored_rc=$?
if [ "$restored_rc" -eq 0 ] && grep -qa 'A8-MOVE-BLEND=PASS' "$OUT/selftest-restored.log"; then
  say_ok "C restored build PASS"
else
  say_fail "C restored build (rc=$restored_rc)"
fi

echo "=== D: the two registered pin families ==="
run_pin() { # run_pin <name> <tick> [argv...]
  local name="$1" tick="$2"; shift 2
  local bmp="$OUT/$name.bmp" trace="$OUT/$name.trace" log="$OUT/$name.log"
  rm -f "$bmp" "$trace" "$log"
  local trace_win; trace_win=$(cygpath -w "$trace")
  local settings="$OUT/$name.settings.ini" ui="$OUT/$name.ui.ini"
  cp "$(iso_fixture_settings)" "$settings" || return 1
  : > "$ui"
  TF2_NATIVE_TRACE="$trace_win" timeout "$TIMEOUT" "$PRODUCT" \
    --window-size 1280x720 --quality standard --lighting-preset da --capture-warp \
    --tf-root "$TF" --hidden-window --audio-disabled \
    --settings-file "$settings" --ui-settings-file "$ui" \
    --demo "$DEMO" --capture-tick "$tick" --playback-speed 8 \
    --capture-frame "$bmp" "$@" > "$log" 2>&1
  echo "$?" > "$OUT/$name.rc"
  return 0
}
run_pin alpha "$ALPHA_TICK" --ui-shell off --player-weapon-attach off --debug-camera 5363.8 -1102.1 5.9 4.1 0.0 \
  --animation-blend posegrid --player-animation off
run_pin beta "$PIN2_TICK" --ui-shell off --player-weapon-attach off --outline on --debug-camera 3747 -860 73 16.7 0
alpha_rc=$(cat "$OUT/alpha.rc"); beta_rc=$(cat "$OUT/beta.rc")
alpha_sha=$(sha_of "$OUT/alpha.bmp"); beta_sha=$(sha_of "$OUT/beta.bmp")
if [ "$alpha_rc" -eq 0 ] && [ "$alpha_sha" = "$ALPHA_PIN" ] && guard_ok "$OUT/alpha.bmp"; then
  say_ok "D family alpha SAME ($alpha_sha)"
else
  say_fail "D family alpha changed (rc=$alpha_rc got=${alpha_sha:-none} want=$ALPHA_PIN)"
fi
if [ "$beta_rc" -eq 0 ] && [ "$beta_sha" = "$BETA_PIN" ] && guard_ok "$OUT/beta.bmp"; then
  say_ok "D family beta SAME ($beta_sha)"
else
  say_fail "D family beta changed (rc=$beta_rc got=${beta_sha:-none} want=$BETA_PIN)"
fi

echo "=== E: the switch is default-off in the source and the wiring patch ==="
PATCH=$ROOT/native/patches/a8-main-cpp-wiring.patch
if grep -q 'inline bool g_cliMoveBlendSource = false;' "$ROOT/native/src/main_cli.h"; then
  say_ok "E --move-blend defaults to legacy (g_cliMoveBlendSource=false)"
else
  say_fail "E --move-blend is not default-off in native/src/main_cli.h"
fi
if [ -e "$PATCH" ] \
    && grep -qa 'g_cliMoveBlendSource' "$PATCH" \
    && grep -qa 'request.pose.sourceThreeWay = true;' "$PATCH"; then
  say_ok "E wiring patch gates the Source rule on the default-off switch"
else
  say_fail "E wiring patch missing or does not gate on g_cliMoveBlendSource ($PATCH)"
fi
# The patch is delivered unapplied (main.cpp is owned by the integration
# branch); it must still adjust the current tree cleanly. If the tree already
# carries the wiring, the check is expected to fail and the wiring itself is
# the stronger assertion.
if git -C "$ROOT" apply --check "$PATCH" >/dev/null 2>&1; then
  say_ok "E wiring patch applies cleanly (git apply --check)"
elif grep -q 'g_cliMoveBlendSource' "$ROOT/native/src/main.cpp"; then
  say_ok "E wiring is already applied in native/src/main.cpp"
else
  say_fail "E wiring patch does not apply (git apply --check)"
fi

echo
if [ "$fail" -eq 0 ]; then
  echo "A8-MOVE-BLEND=PASS"
  exit 0
fi
echo "A8-MOVE-BLEND=FAIL"
exit 1
