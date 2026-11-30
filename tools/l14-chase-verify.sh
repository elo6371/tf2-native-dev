#!/usr/bin/env bash
# tools/l14-chase-verify.sh
# L14 chase acceptance, post-fix edition (owner ruling 2026-11-30).
#
# WHY THIS REPLACES THE PATCH HARNESS
#   The previous L14 runner (deepseek-harness .../chase-fix/l14-run-v2-adapted.sh)
#   was a patch A/B harness: clean-build base.exe, apply chase-camera-r1-v2.patch,
#   incremental-build patched.exe, then compare. The chase fix is now IN THE SOURCE
#   (chase_camera.h 16/96/6/48 + main.cpp trace convergence), so there is no patch
#   to apply and base==patched. This runner verifies the built product directly.
#
# CONSTANTS ([S] c_baseplayer, NOT hltvcamera -- owner ruling 2026-11-30)
#   min 16 / max 96 : game/client/c_baseplayer.h:61-62, clamp c_baseplayer.cpp:1555
#   hull +/-6       : c_baseplayer.h:63 WALL_OFFSET, c_baseplayer.cpp:82-83/1566
#   grow 48 u/s     : c_baseplayer.cpp:1525 m_flObserverChaseDistance += frametime*48
#   reset on change : c_baseplayer.cpp:1541-1544 (model scale squared -> max distance)
#
# USAGE (run under the shared lock):
#   L14_EXE=<abs exe> L14_TREE=<abs tree> L14_OUT=<abs out> \
#     bash tools/l14-chase-verify.sh [--unlocked]
#   L14_TREE defaults to this repo; L14_EXE defaults to <tree>/native/build-nmake/tf2_demo_native.exe.
#
# Exit: 0 PASS, 1 FAIL, 2 usage/preconditions.
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TREE="${L14_TREE:-$(cd "${SCRIPT_DIR}/.." && pwd)}"
EXE="${L14_EXE:-${TREE}/native/build-nmake/tf2_demo_native.exe}"
OUT="${L14_OUT:-${TREE}/.scratch/l14-chase}"
TICK="${L14_TICK:-64161}"
TF_ROOT="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
VIEWMODEL="models/weapons/v_models/v_scattergun_scout.mdl"
CHASE_MIN=16            # [S] c_baseplayer.h:61
CHASE_MAX=96            # [S] c_baseplayer.h:62
CHASE_RATE=48.0         # [S] c_baseplayer.cpp:1525
CHASE_HZ=66             # demo tick rate (SpectateDirector::kTickRate)
DEM_DIR="D:/TF2_Demo_Player/testdata/demos"
DEM_UP="${DEM_DIR}/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem"
DEM_SW="${DEM_DIR}/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem"
DEM_B13="${DEM_DIR}/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem"
DEM_B11="${DEM_DIR}/dfbce608c80a4d72a390c70c597f0377_match-20261101-1959-koth_bagel_rc11.dem"

fails=0
say() { echo "$@"; }
bad() { echo "FAIL $*"; fails=$((fails + 1)); }
ok()  { echo "  OK   $*"; }

to_win() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
sha256_file() { sha256sum "$1" | cut -d' ' -f1; }

[ -f "$EXE" ] || { echo "FAIL: exe not found: $EXE" >&2; exit 2; }
mkdir -p "$OUT"
REPORT="$OUT/report.txt"
: > "$REPORT"

TREE_WIN="$(to_win "$TF_ROOT")"
EXE_WIN="$(to_win "$EXE")"

# Isolated settings: the product writes them back on exit (N03/D40).
. "${TREE}/verify-iso.sh"
ISO_DIR="$(mktemp -d "${TMPDIR:-/tmp}/tf2-l14.XXXXXX")" || exit 2
iso_seed_gate_settings "$ISO_DIR" || { echo "FAIL: iso seed failed" >&2; exit 2; }
ISO_SETTINGS_WIN="$(to_win "$ISO_DIR/settings.ini")"
ISO_UI_WIN="$(to_win "$ISO_DIR/ui.ini")"

run_capture() { # run_capture <tag> <demo> [extra args...]
  local tag="$1" demo="$2"; shift 2
  local dir="$OUT/$tag"
  mkdir -p "$dir"
  local bmp="$dir/capture.bmp" trace="$dir/capture.trace" log="$dir/capture.log"
  rm -f "$bmp" "$trace" "$log"
  TF2_NATIVE_TRACE="$(to_win "$trace")" "$EXE" \
    --tf-root "$TREE_WIN" --demo "$(to_win "$demo")" \
    --audio-disabled --hidden-window \
    --settings-file "$ISO_SETTINGS_WIN" --ui-settings-file "$ISO_UI_WIN" \
    --playback-speed 32 --capture-tick "$TICK" --capture-frame "$(to_win "$bmp")" \
    --window-size 1280x720 --quality standard \
    --viewmodel "$VIEWMODEL" --viewmodel-render companion \
    "$@" > "$log" 2>&1
  local rc=$?
  if [ "$rc" -ne 0 ]; then echo "FAIL [$tag] exe rc=$rc"; tail -4 "$log"; return 1; fi
  if [ ! -s "$bmp" ]; then echo "FAIL [$tag] missing bmp"; return 1; fi
  # D-42 colour guard: a one-colour frame is INVALID, not a verdict.
  if grep -q "colors=1\b" "$log" "$trace" 2>/dev/null; then
    echo "FAIL [$tag] colors=1 (blank/invalid frame)"; return 1
  fi
  ok "$tag bmp=$(sha256_file "$bmp")"
}

audit_chase_trace() { # audit_chase_trace <tag> <trace>
  local tag="$1" trace="$2"
  awk -v cap="$CHASE_MAX" -v rate="$CHASE_RATE" -v hz="$CHASE_HZ" -v minD="$CHASE_MIN" -v tag="$tag" '
    function abs(x){return x<0?-x:x}
    BEGIN{prevapp=-1;prevtick=-1;prevcls="";lines=0;hard=0;fast=0;classSeen=0;tracedSeen=0}
    index($0,"chase: tick=")&&!index($0,"refused="){
      for(k in f)delete f[k]
      for(i=1;i<=NF;i++){p=index($i,"=");if(p>1)f[substr($i,1,p-1)]=substr($i,p+1)}
      lines++
      tick=f["tick"]+0
      if(("distWanted" in f)&&(f["distWanted"]+0)>cap+0.6)hard++
      if(("dist" in f)&&(f["dist"]+0)>cap+0.6)hard++
      if(("distApplied" in f)&&(f["distApplied"]+0)>cap+0.6)hard++
      if(("classSrc" in f)&&f["classSrc"]!="unresolved")classSeen++
      if(("traced" in f))tracedSeen++
      app=("distApplied" in f)?f["distApplied"]+0:-1
      # Recovery is only meaningful from a real prior distance: the first pose
      # (prev 0 -> max) is initialization, not a 48 u/s recovery frame.
      if(app>=0&&prevapp>=minD&&prevtick>=0&&tick>prevtick&&app>prevapp+1e-9){
        if((app-prevapp)/((tick-prevtick)/hz)>rate+0.5)fast++
      }
      prevapp=app;prevtick=tick
    }
    END{printf "%d %d %d %d %d\n",lines+0,hard+0,fast+0,classSeen+0,tracedSeen+0}
  ' "$trace" 2>/dev/null > "$OUT/$tag/audit.txt"
  local lines hard fast cls traced
  read -r lines hard fast cls traced < "$OUT/$tag/audit.txt"
  say "  $tag v2: applied=$lines hard_cap_violations=$hard recovery_fast=$fast class_lines=$cls traced_lines=$traced"
  [ "${lines:-0}" -gt 0 ] || { bad "$tag no applied chase line"; return 1; }
  [ "${hard:-1}" -eq 0 ] || { bad "$tag distance above $CHASE_MAX"; return 1; }
  [ "${fast:-1}" -eq 0 ] || { bad "$tag recovery faster than $CHASE_RATE u/s"; return 1; }
  if [ "${cls:-0}" -eq 0 ]; then say "  $tag class NOT-OBSERVED (classSrc=unresolved on every line)"; else ok "$tag class trace present"; fi
  # view height (14/45/72) is an hltvcamera field; c_baseplayer chase emits none.
  say "  $tag v2-4 view-height NOT RUN (trace carries no vh=/h= field)"
  return 0
}

say "== L14 chase verify $(date -u +%Y-%m-%dT%H:%M:%SZ) =="
say "tree=$TREE exe=$EXE tick=$TICK"

say "-- 0 default-off determinism (snakewater, no --chase-camera) --"
run_capture off1 "$DEM_SW" || bad "off1 capture"
run_capture off2 "$DEM_SW" || bad "off2 capture"
OFF1=$(sha256_file "$OUT/off1/capture.bmp" 2>/dev/null || true)
OFF2=$(sha256_file "$OUT/off2/capture.bmp" 2>/dev/null || true)
if [ -n "$OFF1" ] && [ "$OFF1" = "$OFF2" ]; then ok "OFF determinism $OFF1"; else bad "OFF repeat differs: $OFF1 vs $OFF2"; fi

say "-- 1 four-class chase frames at tick $TICK --"
run_capture upward "$DEM_UP" --chase-camera && audit_chase_trace upward "$OUT/upward/capture.trace" || bad "upward frame"
run_capture snakewater "$DEM_SW" --chase-camera && audit_chase_trace snakewater "$OUT/snakewater/capture.trace" || bad "snakewater frame"
run_capture bagel13 "$DEM_B13" --chase-camera && audit_chase_trace bagel13 "$OUT/bagel13/capture.trace" || bad "bagel13 frame"
run_capture bagel11 "$DEM_B11" --chase-camera && audit_chase_trace bagel11 "$OUT/bagel11/capture.trace" || bad "bagel11 frame"

say "-- 2 debug priority (chase + debug in one run) --"
if run_capture prio-debug "$DEM_SW" --chase-camera --debug-camera 5699 -1611 420 55 -143.3; then
  APPLIED=$(grep -a "chase: tick=" "$OUT/prio-debug/capture.trace" 2>/dev/null | grep -v "refused=" | wc -l | tr -d ' ')
  DBGSRC=$(grep -a "scene: camera" "$OUT/prio-debug/capture.trace" 2>/dev/null | grep -c "src=debug")
  say "  prio applied_chase=$APPLIED src_debug_lines=$DBGSRC (want 0 chase, >=1 src=debug)"
  [ "${APPLIED:-1}" -eq 0 ] || bad "debug priority: chase pose applied while debug active"
  [ "${DBGSRC:-0}" -ge 1 ] || bad "debug priority: no src=debug line"
else
  bad "prio-debug capture"
fi

if [ "$fails" -eq 0 ]; then
  echo "L14-CHASE=PASS exe=$EXE tick=$TICK"
  exit 0
fi
echo "L14-CHASE=FAIL fails=$fails"
exit 1
