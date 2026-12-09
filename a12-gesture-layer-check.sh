#!/usr/bin/env bash
# a12-gesture-layer-check.sh -- A12: the TE-event driven gesture layer.
#
# WHAT THIS GATE CAN GO RED ON (each is a named assertion)
# -------------------------------------------------------------------------
#   A. The pure event table and lifecycle: every event routes to the slot the
#      Source switch names, the six FLINCH_* values map to their exact region,
#      a no-clip gesture is dropped, a same-activity event restarts, an
#      autokill one-shot finishes, a non-autokill one holds, and SPAWN clears.
#   B. A real recording replays through the layer: the demo's
#      CTEPlayerAnimEvent values start slots, FLINCH_* values are observed and
#      accepted (not the old health-drop trigger), and the slot lifecycle
#      prints start/active/finish lines.
#   C. The six FLINCH_* mappings are printed with Source citations and match
#      the expected activity per value.
#   D. The default-off switch: the two registered pin families are byte-
#      identical, and (when the product binary carries the wiring patch) both
#      --gesture-layer off and the default produce those same pins.
#   E. Mutations must go red: a wrong FLINCH region, an autokill that never
#      fires, a flinch that ignores an active slot, a no-clip gesture that starts
#      anyway, and an inverted crouch stance preference each make the self-test
#      fail. Sources are restored byte-identically.
#
# The product captures need the shared host lock. Builds are not repeated here:
#   bash build-target.sh animation_gesture_probe model_pose_probe tf2_demo_native
#
# Exit: 0 = PASS, 1 = a reading failed, 2 = a required input is missing.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")"
ROOT=$PWD

TF=${A12_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${A12_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}
PIN_DEMO=${A12_PIN_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}
MODEL=${A12_MODEL:-models/player/scout.mdl}
PRODUCT=${A12_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
SELFTEST=${A12_SELFTEST:-$ROOT/native/build-nmake/animation_gesture_probe.exe}
POSE_PROBE=${A12_POSE_PROBE:-$ROOT/native/build-nmake/model_pose_probe.exe}
OUT=${A12_OUT:-/d/tmp-a12-evidence}
ENTITY=${A12_ENTITY:-0}
ALPHA_TICK=${A12_ALPHA_TICK:-64161}
PIN2_TICK=${A12_PIN2_TICK:-26866}
# A capture where a player body with an active gesture is inside the frame.
# The alpha family runs --player-animation off, so ON cannot move that picture
# by construction; this pair is the ON-differs reading. The camera is aimed at
# entity 15's origin near tick 26320 on snakewater.
ON_TICK=${A12_ON_TICK:-26320}
ON_CAMERA=${A12_ON_CAMERA:-442 -794 128.7 0 -10}
# Re-baselined 2026-12-07 (w10-pins) after the 12-05/12-06 renderer work
# (0dd18cf8 player-model fixes, 122b25db hudUpdateSceneText name labels; beta
# runs --outline on and therefore carries the labels). Old values kept for audit:
#   alpha 68fc0c59ea909d147c2392932018afdff0f4c711d62ce7bd2951e6a29801d82b
#   beta  4dc4f0517ed6b8f59019132d775d15604ed7e1952eaa546a31df56df243359c5
# Evidence: evidence/pixel-repin/README.md.
ALPHA_PIN=${A12_ALPHA_PIN:-3761b64c798e2d85dcdd7a5cb49688c1458467cf7dafb9970640b86c477d043e}
BETA_PIN=${A12_BETA_PIN:-18812312dad8816fc5c36ac737f7abda7e2a0f398928e50de7b3c4ead7916f25}
TIMEOUT=${A12_TIMEOUT:-1200}
GUARD=${A12_GUARD:-/d/TF2_Native_Worktrees/_shared/bmp-guard.py}
PY=${A12_PYTHON:-C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe}
SKIP_PINS=${A12_SKIP_PINS:-0}
mkdir -p "$OUT"

# The product writes --settings-file back on exit, so a gate must never point it
# at a tracked fixture (D-22). Every capture uses this isolated copy.
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a12-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated settings directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"
iso_seed_gate_settings "$ISO_DIR" || {
  echo "FATAL: cannot seed the isolated gate settings" >&2; exit 2; }

fail=0
say_fail() { echo "  FAIL $*"; fail=1; }
say_ok() { echo "  OK   $*"; }
sha_of() { sha256sum "$1" 2>/dev/null | cut -d' ' -f1; }
guard_ok() { "$PY" "$GUARD" "$1" --min-colors 1 >/dev/null 2>&1; }

for path in "$TF" "$DEMO" "$SELFTEST" "$POSE_PROBE"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

echo "=== A: pure event table, FLINCH mapping, lifecycle ==="
"$SELFTEST" > "$OUT/gesture-selftest.log" 2>&1
selftest_rc=$?
grep -a '^PASS ' "$OUT/gesture-selftest.log" | tail -8
if [ "$selftest_rc" -eq 0 ] && grep -qa 'A12-GESTURE-SELFTEST=PASS' "$OUT/gesture-selftest.log"; then
  say_ok "A event table / lifecycle PASS ($(grep -ac '^PASS ' "$OUT/gesture-selftest.log") checks)"
else
  say_fail "A self-test (rc=$selftest_rc, see $OUT/gesture-selftest.log)"
fi

echo "=== B: a real recording replays through the gesture layer ==="
"$POSE_PROBE" --gesture-replay --tf-root "$TF" --model "$MODEL" --demo "$DEMO" \
  --entity "$ENTITY" > "$OUT/gesture-replay.log" 2>&1
replay_rc=$?
head -1 "$OUT/gesture-replay.log"
sum=$(grep -a '^gesturesum ' "$OUT/gesture-replay.log" | tail -1)
echo "  $sum"
num() { printf '%s\n' "$sum" | grep -o "$1=[0-9]*" | head -1 | cut -d= -f2; }
events=$(num events); started=$(num started); blocked=$(num blocked)
noclip=$(num noClip); flinch=$(num flinchObserved); finish=$(num finishLines)
slotlines=$(num slotLines)
if [ "$replay_rc" -eq 0 ] && [ "${events:-0}" -ge 1 ] && [ "${started:-0}" -ge 1 ]; then
  say_ok "B replay events=$events started=$started finished=${finish:-0} slotLines=${slotlines:-0}"
else
  say_fail "B replay (rc=$replay_rc events=${events:-0} started=${started:-0})"
fi
if [ "${flinch:-0}" -ge 1 ]; then
  say_ok "B FLINCH_* values observed and routed ($flinch events, blocked=${blocked:-0}, noClip=${noclip:-0})"
else
  say_fail "B no FLINCH_* gesture event observed in the recording"
fi
if [ "${finish:-0}" -ge 1 ] && [ "${slotlines:-0}" -ge "$started" ]; then
  say_ok "B slot lifecycle printed start/active/finish (slotLines=$slotlines finishLines=$finish)"
else
  say_fail "B slot lifecycle incomplete (slotLines=${slotlines:-0} start=$started finish=${finish:-0})"
fi
# At least one start and one replace/restart line prove the slot contents are
# being reported, not only counted.
start_lines=$(grep -ac '^gesture-event .*result=start' "$OUT/gesture-replay.log" || true)
if [ "${start_lines:-0}" -ge 1 ]; then
  say_ok "B gesture-event start lines=$start_lines"
  grep -a '^gesture-event ' "$OUT/gesture-replay.log" | head -4
else
  say_fail "B no gesture-event start line"
fi

echo "=== C: the six FLINCH_* mappings ==="
map_expect='9:FLINCH_CHEST:flinch-chest 10:FLINCH_HEAD:flinch-head 11:FLINCH_LEFTARM:flinch-leftarm 12:FLINCH_RIGHTARM:flinch-rightarm 13:FLINCH_LEFTLEG:flinch-leftleg 14:FLINCH_RIGHTLEG:flinch-rightleg'
map_ok=1
for row in $map_expect; do
  ev=${row%%:*}; rest=${row#*:}; name=${rest%%:*}; act=${rest#*:}
  line=$(grep -a "^gesture-flinch-map event=$ev " "$OUT/gesture-replay.log" | head -1)
  case "$line" in
    *"name=$name"*"slot=flinch"*"activity=$act"*) ;;
    *) map_ok=0; echo "  missing/wrong: $row -> ${line:-none}";;
  esac
done
if [ "$map_ok" -eq 1 ]; then
  say_ok "C all six FLINCH_* region mappings match [S] multiplayer_animstate.cpp:312-329"
else
  say_fail "C FLINCH mapping table"
fi

echo "=== E: mutations must go red ==="
HEADER="$ROOT/native/include/animation_gesture.h"
# T119: the action-clip picker lives in its own header, so a mutation there needs
# the same backup/restore pair instead of a second gate script.
MATCH_HEADER="$ROOT/native/include/animation_sequence_match.h"
TMP_SRC="$OUT/mut-src"
mkdir -p "$TMP_SRC"
backup_header=$(mktemp "$OUT/gesture-header.XXXXXX")
cp "$HEADER" "$backup_header"
backup_match=$(mktemp "$OUT/match-header.XXXXXX")
cp "$MATCH_HEADER" "$backup_match"
restore_sources() { cp "$backup_header" "$HEADER"; cp "$backup_match" "$MATCH_HEADER"; }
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

mutate_and_run() { # mutate_and_run <name> <sed-expr> [header]
  local name="$1" expr="$2" target="${3:-$HEADER}"
  local exe="$OUT/mut-$name.exe" obj="$OUT/mut-$name.obj" log="$OUT/mut-$name.log"
  sed -i "$expr" "$target" || return 2
  (
    . "$ROOT/env-msvc.sh" || exit 3
    cd "$ROOT" || exit 3
    MSYS_NO_PATHCONV=1 cl /nologo /std:c++17 /W4 /WX /permissive- /EHsc /utf-8 /I native/include \
      /Fe:"$(cygpath -w "$exe")" /Fo:"$(cygpath -w "$obj")" \
      native/tools/animation_gesture_selftest.cpp > "$log" 2>&1
  )
  local build_rc=$?
  if [ "$build_rc" -ne 0 ]; then
    echo "  mutation $name: build failed (rc=$build_rc, $log)" >&2
    restore_sources
    return 2
  fi
  "$exe" > "$OUT/mut-$name.run.log" 2>&1
  local run_rc=$?
  restore_sources
  echo "$run_rc"
}

# M1: FLINCH_HEAD plays the chest activity.
m1=$(mutate_and_run flinch_head 's/case kAnimEventFlinchHead: return GestureActivity::FlinchHead;/case kAnimEventFlinchHead: return GestureActivity::FlinchChest;/')
# M2: an autokill one-shot never finishes inside its duration.
m2=$(mutate_and_run autokill 's/tick - slot.startTick >= slot.durationTicks/tick - slot.startTick >= slot.durationTicks * 2/')
# M3: a flinch ignores whether the flinch slot is already active.
m3=$(mutate_and_run flinch_block 's/&& gestureSlotActive(state, GestureSlot::Flinch, tick))/\&\& tick - state.slots[static_cast<std::size_t>(GestureSlot::Flinch)].startTick >= state.slots[static_cast<std::size_t>(GestureSlot::Flinch)].durationTicks)/')
# M4: a gesture with no sequence is started instead of dropped.
m4=$(mutate_and_run no_clip 's/if (sequence <= 0 || duration <= 0)/if (duration <= 0)/')
# M5 (T119): the crouch stance term is inverted, so a ducked body is handed the
# standing attack/reload clip again -- the 19.1 shape. It must go red through the
# reload assertions: without the term the crouch reload ties the standing one and
# the earlier index wins.
m5=$(mutate_and_run crouch_score 's/if (sequenceLabelHasToken(label, "crouch")) score += 40;/if (sequenceLabelHasToken(label, "crouch")) score -= 40;/' "$MATCH_HEADER")
# M6 (T122): the standing-stance predicate always answers "not standing", so the
# crouched branch stops filtering the standing arms layer and a ducked body is
# handed standing arms again whenever that layer outscores the crouch body.
# The mutated body still references its parameter: /W4 /WX rejects C4100 instead
# of the assertion, and a mutation that does not build is not a red reading.
m6=$(mutate_and_run crouch_filter 's#  return sequenceLabelHasToken(label, "stand") || sequenceLabelHasToken(label, "standing");#  (void)label; return false;#' "$MATCH_HEADER")
# M7 (T122 B): the stance predicate always answers "this body may play it", so a
# standing body keeps the crouch windup the needle chose and the pre-fire
# assertions go red. The mutated body still references both locals (/W4 /WX).
m7=$(mutate_and_run prefire_stance 's#  return crouched ? crouching : standing;#  (void)crouched; (void)standing; (void)crouching; return true;#' "$MATCH_HEADER")
# M8 (§19.3): the windup feed ignores the minigun flag, so any body whose weapon
# is not a minigun starts holding the spoolup clip. The selftest's default-behaviour
# assertion ("a body that is not winding up is a no-op") goes red; the mutated body
# stays reachable and still references both parameters (/W4 /WX).
m8=$(mutate_and_run windup_gate 's#  if (!context.minigun) return outcome;#  if (!context.minigun \&\& clip.durationTicks < 0) return outcome;#' "$HEADER")
# M9 (§19.2): the deployed term is inverted, so a zoomed sniper's standing
# deployed row drops below its plain standing clip and the pick falls back to a
# row that is not the aimed one. The selftest's "standing deployed pick is the
# standing deployed row" assertion is the one that goes red; the plain (deployed
# == false) picks are unaffected because the term only runs on that flag.
# The mutated line keeps both the label and the score in use (/W4 /WX).
m9=$(mutate_and_run deployed_score 's/if (sequenceLabelHasToken(label, "deployed")) score += 80;/if (sequenceLabelHasToken(label, "deployed")) score -= 80;/' "$MATCH_HEADER")
for pair in "flinch_head:$m1" "autokill:$m2" "flinch_block:$m3" "no_clip:$m4" "crouch_score:$m5" "crouch_filter:$m6" "prefire_stance:$m7" "windup_gate:$m8" "deployed_score:$m9"; do
  name=${pair%%:*}; rc=${pair#*:}
  # A build failure is not a red reading: mutate_and_run returns 2 (and writes
  # its note to stderr), so only a numeric rc that is neither 0 nor 2 counts.
  if [[ "$rc" =~ ^[0-9]+$ ]] && [ "$rc" != "0" ] && [ "$rc" != "2" ]; then
    say_ok "E mutation $name went red (rc=$rc)"
  else
    say_fail "E mutation $name did not go red (rc=${rc:-none})"
  fi
done
cmp -s "$backup_header" "$HEADER" && cmp -s "$backup_match" "$MATCH_HEADER" \
  && say_ok "E sources restored byte-identically" || say_fail "E source not restored"

if [ "$SKIP_PINS" = "1" ]; then
  echo "=== D: SKIPPED (A12_SKIP_PINS=1) ==="
elif [ ! -e "$PRODUCT" ]; then
  echo "=== D: SKIPPED (no product exe at $PRODUCT; wiring is a patch, see native/patches/a12-main-cpp-wiring.patch) ==="
else
  echo "=== D: default-off switch and the two pin families ==="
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
      --demo "$PIN_DEMO" --capture-tick "$tick" --playback-speed 8 \
      --capture-frame "$bmp" "$@" > "$log" 2>&1
    echo "$?" > "$OUT/$name.rc"
  }
  run_pin alpha "$ALPHA_TICK" --ui-shell off --player-weapon-attach off --debug-camera 5363.8 -1102.1 5.9 4.1 0.0 \
    --animation-blend posegrid --player-animation off
  run_pin beta "$PIN2_TICK" --ui-shell off --player-weapon-attach off --outline on --debug-camera 3747 -860 73 16.7 0
  alpha_rc=$(cat "$OUT/alpha.rc" 2>/dev/null || echo 1)
  beta_rc=$(cat "$OUT/beta.rc" 2>/dev/null || echo 1)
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
  # The wiring patch is default-off. The explicit `off` arm must use EXACTLY
  # the alpha family's argv, settings and window/quality: the earlier version
  # of this gate omitted --window-size/--quality and used an unseeded settings
  # file, so it measured the window/quality difference, not the switch.
  # 2026-12-07 (t117-merge, w10-pins): the alpha arm gained --ui-shell off in
  # ab506ada (2026-12-03) and --player-weapon-attach off in ccfb4a78 (2026-12-04),
  # but this secondary arm kept the pre-12-03 argv. Without the flags the capture
  # is 1264x661 -- the Win32 shell costs a 20 px client bar -- while the family
  # pin is 1264x681, so the comparison could not pass for a reason that has
  # nothing to do with the gesture switch: a12 was red on a stale argv, not on a
  # moved pin. Measured 2026-12-07 in /d/tmp-a12-evidence: alpha 1264x681,
  # alpha_off 1264x661. The arm now runs the family's own argv plus the switch,
  # which is what the comment above already requires.
  run_pin alpha_off "$ALPHA_TICK" --ui-shell off --player-weapon-attach off --gesture-layer off \
    --debug-camera 5363.8 -1102.1 5.9 4.1 0.0 \
    --animation-blend posegrid --player-animation off
  alpha_off_rc=$(cat "$OUT/alpha_off.rc" 2>/dev/null || echo 1)
  alpha_off_sha=$(sha_of "$OUT/alpha_off.bmp")
  if [ "$alpha_off_rc" -eq 13 ] && [ -z "$alpha_off_sha" ]; then
    say_ok "D product binary does not carry the wiring patch yet; default-off is asserted by the patch text"
    grep -q 'g_cliGestureLayer = false' native/patches/a12-main-cpp-wiring.patch \
      && say_ok "D patch declares the gesture layer default-off" \
      || say_fail "D patch does not declare the default-off flag"
  else
    if [ "$alpha_off_rc" -eq 0 ] && [ "$alpha_off_sha" = "$ALPHA_PIN" ]; then
      say_ok "D --gesture-layer off reproduces the alpha pin byte-identically ($alpha_off_sha)"
    else
      say_fail "D --gesture-layer off moved the alpha pin (rc=$alpha_off_rc got=${alpha_off_sha:-none} want=$ALPHA_PIN)"
    fi
    # A typo is refused rather than silently treated as off.
    run_pin bogus "$ALPHA_TICK" --gesture-layer bogus \
      --debug-camera 5363.8 -1102.1 5.9 4.1 0.0 \
      --animation-blend posegrid --player-animation off
    bogus_rc=$(cat "$OUT/bogus.rc" 2>/dev/null || echo 1)
    if [ "$bogus_rc" -eq 13 ]; then
      say_ok "D --gesture-layer typo is refused (rc=13)"
    else
      say_fail "D --gesture-layer typo was not refused (rc=$bogus_rc)"
    fi

    # ON must move the picture where an animated body with an active gesture
    # is in frame. `plain` (no switch) and `off` must agree byte-for-byte,
    # including trace content, because off is the old path.
    # shellcheck disable=SC2206
    on_camera=($ON_CAMERA)
    run_pin on_plain "$ON_TICK" --debug-camera "${on_camera[@]}"
    run_pin on_off "$ON_TICK" --gesture-layer off --debug-camera "${on_camera[@]}"
    run_pin on_on "$ON_TICK" --gesture-layer on --debug-camera "${on_camera[@]}"
    on_plain_rc=$(cat "$OUT/on_plain.rc" 2>/dev/null || echo 1)
    on_off_rc=$(cat "$OUT/on_off.rc" 2>/dev/null || echo 1)
    on_on_rc=$(cat "$OUT/on_on.rc" 2>/dev/null || echo 1)
    on_plain_sha=$(sha_of "$OUT/on_plain.bmp")
    on_off_sha=$(sha_of "$OUT/on_off.bmp")
    on_on_sha=$(sha_of "$OUT/on_on.bmp")
    if [ "$on_plain_rc" -eq 0 ] && [ -n "$on_plain_sha" ] && [ "$on_plain_sha" != "$on_off_sha" ] \
        && guard_ok "$OUT/on_plain.bmp"; then
      say_ok "D ON-tick default is on and differs from explicit off (plain=$on_plain_sha off=$on_off_sha)"
    else
      say_fail "D ON-tick default did not differ from off (plain=${on_plain_sha:-none} off=${on_off_sha:-none})"
    fi
    if [ "$on_on_rc" -eq 0 ] && [ -n "$on_on_sha" ] && [ "$on_on_sha" = "$on_plain_sha" ]; then
      say_ok "D explicit on equals the default (default-on flip)"
    else
      say_fail "D explicit on differs from the default (plain=${on_plain_sha:-none} on=${on_on_sha:-none})"
    fi
    if [ "$on_on_rc" -eq 0 ] && [ -n "$on_on_sha" ] && [ "$on_on_sha" != "$on_off_sha" ] \
        && guard_ok "$OUT/on_on.bmp"; then
      say_ok "D --gesture-layer on changes the picture ($on_on_sha != $on_off_sha)"
    else
      say_fail "D --gesture-layer on did not change the picture (off=${on_off_sha:-none} on=${on_on_sha:-none})"
    fi
    # Trace audit: off adds no gesture rows and its anim rows are the default
    # run's anim rows (timings and the args line are the only trace differences).
    trace_norm() {
      grep -a " anim: posecheck \| anim: ent=\| anim: state \| anim: gesture " "$1" \
        | sed -E 's/^[0-9.]+ //' | sort
    }
    norm_plain="$OUT/on_plain.animrows"; norm_off="$OUT/on_off.animrows"
    trace_norm "$OUT/on_plain.trace" > "$norm_plain"
    trace_norm "$OUT/on_off.trace" > "$norm_off"
    off_gesture_rows=$(grep -ac 'anim: gesture' "$norm_off" 2>/dev/null || true)
    plain_gesture_rows=$(grep -ac 'anim: gesture' "$norm_plain" 2>/dev/null || true)
    if [ "${off_gesture_rows:-0}" -eq 0 ] && [ "${plain_gesture_rows:-0}" -gt 0 ]; then
      say_ok "D off trace has no gesture rows while the default emits them (offRows=$(wc -l < "$norm_off") plainGesture=$plain_gesture_rows)"
    else
      say_fail "D trace audit failed (offGesture=${off_gesture_rows:-0} plainGesture=${plain_gesture_rows:-0})"
    fi
  fi
fi

# F (§19.2, 2026-12-08): the deployed family has to FIRE on a real recording,
# not only on a synthetic pool. The snakewater pin demo carries no zoomed
# sniper, so every earlier arm reported deployed=0 and the ON trigger of the
# new family was unproven (grep 'deployed=1' over the whole evidence directory
# returned 0 rows). pl_upward_f12 carries two snipers whose TF_COND_ZOOMED bit
# rises and falls, so the switch can be read where it fires. The demo and the
# tick are named here, not hidden in a default.
ZOOM_DEMO=${A12_ZOOM_DEMO:-D:/TF2_Demo_Player/testdata/demos/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem}
ZOOM_TICK=${A12_ZOOM_TICK:-14153}
if [ "$SKIP_PINS" = "1" ]; then
  echo "=== F: SKIPPED (A12_SKIP_PINS=1) ==="
elif [ ! -e "$PRODUCT" ]; then
  echo "=== F: SKIPPED (no product exe at $PRODUCT) ==="
elif [ ! -e "$ZOOM_DEMO" ]; then
  echo "=== F: SKIPPED (no demo at $ZOOM_DEMO) ==="
else
  echo "=== F: the deployed family fires on a real recording ==="
  zoom_trace="$OUT/zoom.trace" zoom_bmp="$OUT/zoom.bmp" zoom_log="$OUT/zoom.log"
  rm -f "$zoom_trace" "$zoom_bmp" "$zoom_log"
  zoom_settings="$OUT/zoom.settings.ini" zoom_ui="$OUT/zoom.ui.ini"
  cp "$(iso_fixture_settings)" "$zoom_settings" || exit 1
  : > "$zoom_ui"
  TF2_NATIVE_TRACE=$(cygpath -w "$zoom_trace") timeout "$TIMEOUT" "$PRODUCT" \
    --window-size 1280x720 --quality standard \
    --tf-root "$TF" --hidden-window --audio-disabled \
    --settings-file "$zoom_settings" --ui-settings-file "$zoom_ui" \
    --demo "$ZOOM_DEMO" --capture-tick "$ZOOM_TICK" --playback-speed 8 \
    --capture-frame "$(cygpath -w "$zoom_bmp")" > "$zoom_log" 2>&1
  zoom_rc=$?
  if [ "$zoom_rc" -ne 0 ] || ! guard_ok "$zoom_bmp"; then
    say_fail "F the zoom capture did not produce a valid frame (rc=$zoom_rc bmp=$(sha_of "$zoom_bmp"))"
  else
    say_ok "F the zoom capture produced a valid frame ($(sha_of "$zoom_bmp"))"
  fi
  # The reading: a zoomed sniper ATTACK_PRIMARY, the deployed rule, and the
  # deployed CLIP the state machine actually handed to the slot. The clip is the
  # assertion that matters -- a rule name that routed to AttackStand_PRIMARY
  # would print the same rule and prove nothing about what is drawn.
  zoom_deployed=$(grep -ac 'event=ATTACK_PRIMARY rule=tf-primary-sniper-deployed zoomed=1 sniper=1 deployed=1 weapon=CTFSniperRifle' "$zoom_trace" 2>/dev/null || true)
  zoom_clip=$(grep -ac 'rule=tf-primary-sniper-deployed .*seqLabel=attackstand_Primary_deployed_fire' "$zoom_trace" 2>/dev/null || true)
  zoom_plain=$(grep -ac 'event=ATTACK_PRIMARY rule=attack-primary .*deployed=0 weapon=CTFSniperRifle' "$zoom_trace" 2>/dev/null || true)
  if [ "${zoom_deployed:-0}" -gt 0 ]; then
    say_ok "F a zoomed sniper primary fired the deployed rule (${zoom_deployed} events)"
  else
    say_fail "F no zoomed sniper primary fired the deployed rule (count=${zoom_deployed:-0}; reading is UNPROVEN on this demo)"
  fi
  if [ "${zoom_clip:-0}" -gt 0 ]; then
    say_ok "F the deployed rule resolved to the deployed clip attackstand_Primary_deployed_fire (${zoom_clip} events)"
  else
    say_fail "F the deployed rule did not resolve to the deployed clip (count=${zoom_clip:-0})"
  fi
  # Contrast: the SAME capture has the unzoomed sniper firing the plain rule and
  # the plain clip. Without this pair a run where the deployed branch fired on
  # every sniper attack would read exactly the same on the two lines above.
  if [ "${zoom_plain:-0}" -gt 0 ]; then
    say_ok "F the same capture has unzoomed sniper primaries on the plain rule (${zoom_plain} events)"
  else
    say_fail "F the same capture has no unzoomed sniper primary as a contrast (${zoom_plain:-0})"
  fi
  if [ "${zoom_plain:-0}" -gt 0 ] \
      && grep -aq 'rule=attack-primary .*seqLabel=AttackStand_PRIMARY' "$zoom_trace"; then
    say_ok "F the plain rule resolves to the plain clip AttackStand_PRIMARY"
  else
    say_fail "F the plain sniper primary did not resolve to AttackStand_PRIMARY"
  fi
fi

if [ "$fail" -eq 0 ]; then
  echo "A12-GESTURE-LAYER=PASS"
  exit 0
fi
echo "A12-GESTURE-LAYER=FAIL"
exit 1
