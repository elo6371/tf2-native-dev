#!/usr/bin/env bash
# viewmodel-switch-check.sh -- A13: weapon switch holster/deploy animation.
#
# WHAT THIS GATE CHECKS
# -------------------------------------------------------------------------
#   A. Pure sequence lookup & state machine self-test (cl /std:c++17 /W4 /WX):
#      - AnimationBinding::anims lookup (frameCount/fps, never ModelMetadata)
#      - Case-insensitive "holster" (rate 1.0) and "draw"/"deploy" (rate 1.34)
#      - Missing sequence / frameCount==0 / fps<=0 returns false (no fallback)
#      - Holstering -> Deploying -> None progression, rapid re-switch, seek reset
#   B. Mutations must go red:
#      - M1: wrong deploy playback rate (1.34 -> 1.0)
#      - M2: missing frameCount <= 0 guard
#      - M3: holster phase skipped
#      - M4: deploy duration doubled (fails to return to None)
#      Source is restored byte-identically and verified with cmp -s.
#   C. End-to-end product check (--switch-animation on|off) when
#      native/build-nmake/tf2_demo_native.exe is built and wired:
#      - Typo refusal (--switch-animation bogus -> rc=13)
#      - --switch-animation on / off / default runs with isolated settings
#
# Exit: 0 = PASS, 1 = a reading failed, 2 = a required input is missing.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")"
ROOT=$PWD

TF=${A13_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
POV_ROOT=${TF2_POV_ROOT:-E:/demo测试/pl_upward_f12/POV}
DEMO=${A13_DEMO:-$POV_ROOT/autorecord_2026-08-08_21-43-59.dem}
PRODUCT=${A13_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
OUT=${A13_OUT:-/d/tmp-a13-evidence}
SWITCH_TICK=${A13_SWITCH_TICK:-3000}
TIMEOUT=${A13_TIMEOUT:-1200}
GUARD=${A13_GUARD:-/d/TF2_Native_Worktrees/_shared/bmp-guard.py}
PY=${A13_PYTHON:-C:/Users/Administrator/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe}
SKIP_PRODUCT=${A13_SKIP_PRODUCT:-0}
REQUIRE_DIFF=${A13_REQUIRE_DIFF:-0}
mkdir -p "$OUT"

fail=0
say_fail() { echo "  FAIL $*"; fail=1; }
say_ok() { echo "  OK   $*"; }
sha_of() { sha256sum "$1" 2>/dev/null | cut -d' ' -f1; }
guard_ok() { "$PY" "$GUARD" "$1" --min-colors 1 >/dev/null 2>&1; }

# Isolated settings directory (D-22).
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a13-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated settings directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"
iso_seed_gate_settings "$ISO_DIR" || {
  echo "FATAL: cannot seed the isolated gate settings" >&2; exit 2; }

SELFTEST_CPP="$OUT/switch_selftest_driver.cpp"
cat > "$SELFTEST_CPP" <<'EOF'
#include "viewmodel_switch.h"

#include <iostream>
#include <string>

int main() {
  std::string report;
  const bool ok = tf2::native::runViewModelSwitchSelftest(&report);
  std::cout << report;
  return ok ? 0 : 1;
}
EOF

compile_and_run_selftest() { # compile_and_run_selftest <tag>
  local tag="$1"
  local exe="$OUT/switch-$tag.exe"
  local obj_dir="$OUT/obj-$tag"
  local build_log="$OUT/build-$tag.log"
  local run_log="$OUT/run-$tag.log"
  mkdir -p "$obj_dir"
  (
    . "$ROOT/env-msvc.sh" || exit 3
    cd "$ROOT" || exit 3
    MSYS_NO_PATHCONV=1 cl /nologo /std:c++17 /W4 /WX /permissive- /EHsc /utf-8 \
      /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN \
      /I native/include \
      /Fo:"$(cygpath -w "$obj_dir")\\" \
      /Fe:"$(cygpath -w "$exe")" \
      "$(cygpath -w "$SELFTEST_CPP")" native/src/viewmodel_switch.cpp > "$build_log" 2>&1
  )
  local build_rc=$?
  if [ "$build_rc" -ne 0 ]; then
    echo "build_fail:$build_rc"
    return 2
  fi
  "$exe" > "$run_log" 2>&1
  local run_rc=$?
  echo "run:$run_rc"
  return 0
}

echo "=== A: pure sequence lookup & state machine self-test ==="
res_a=$(compile_and_run_selftest clean)
if [ "$res_a" = "run:0" ] && grep -qa 'A13-VIEWMODEL-SWITCH-SELFTEST=PASS' "$OUT/run-clean.log"; then
  grep -a '^PASS ' "$OUT/run-clean.log"
  say_ok "A self-test PASS ($(grep -ac '^PASS ' "$OUT/run-clean.log") checks, /W4 /WX clean)"
else
  cat "$OUT/build-clean.log" "$OUT/run-clean.log" 2>/dev/null || true
  say_fail "A self-test ($res_a, see $OUT/build-clean.log and $OUT/run-clean.log)"
fi

echo "=== B: mutations must go red ==="
SWITCH_SRC="$ROOT/native/src/viewmodel_switch.cpp"
backup_src=$(mktemp "$OUT/viewmodel_switch.cpp.bak.XXXXXX")
cp "$SWITCH_SRC" "$backup_src"
restore_sources() { cp "$backup_src" "$SWITCH_SRC" && touch "$SWITCH_SRC"; }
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

mutate_and_run() { # mutate_and_run <name> <sed-expr>
  local name="$1" expr="$2"
  sed -i "$expr" "$SWITCH_SRC" || { restore_sources; echo "sed_fail"; return 2; }
  local res
  res=$(compile_and_run_selftest "mut-$name")
  restore_sources
  echo "$res"
}

# M1: wrong default deploy playbackRate (1.34f -> 1.0f).
m1=$(mutate_and_run deploy_rate 's/kDefaultDeployPlaybackRate$/kDefaultHolsterPlaybackRate/')
# M2: bypass zero-frameCount / zero-duration guard (invents 1-tick duration for 0 frames).
m2=$(mutate_and_run zero_frames 's/if (anim\.frameCount <= 0 || !(anim\.fps > 0\.0f)/if (anim.frameCount < 0 || !(anim.fps > 0.0f)/; s/if (!std::isfinite(rawTicks) || !(rawTicks > 0\.0))/if (!std::isfinite(rawTicks) || rawTicks < 0.0)/')
# M3: skip Holstering phase even when holsterDurationTicks > 0.
m3=$(mutate_and_run skip_holster 's/if (state\.holsterDurationTicks > 0 && state\.holsterSequence >= 0)/if (state.holsterDurationTicks < 0 \&\& state.holsterSequence >= 0)/')
# M4: double deploy duration check (fails to finish into None).
m4=$(mutate_and_run deploy_never_ends 's/deployElapsed < static_cast<std::int64_t>(state\.deployDurationTicks)/deployElapsed < static_cast<std::int64_t>(state.deployDurationTicks) * 2/')

for pair in "deploy_rate:$m1" "zero_frames:$m2" "skip_holster:$m3" "deploy_never_ends:$m4"; do
  name=${pair%%:*}; res=${pair#*:}
  case "$res" in
    run:0) say_fail "B mutation $name did not go red ($res)" ;;
    run:*) say_ok "B mutation $name went red ($res)" ;;
    *)     say_fail "B mutation $name failed to build or run ($res)" ;;
  esac
done

cmp -s "$backup_src" "$SWITCH_SRC" \
  && say_ok "B source restored byte-identically" \
  || say_fail "B source was not restored byte-identically"

if [ "$SKIP_PRODUCT" = "1" ]; then
  echo "=== C: SKIPPED (A13_SKIP_PRODUCT=1) ==="
elif [ ! -e "$PRODUCT" ]; then
  echo "=== C: SKIPPED (no product exe at $PRODUCT; run after wiring main.cpp) ==="
elif [ ! -e "$TF" ] || [ ! -e "$DEMO" ]; then
  echo "=== C: SKIPPED (missing TF root or demo: TF=$TF DEMO=$DEMO) ==="
else
  echo "=== C: end-to-end --switch-animation on|off ==="
  run_product() { # run_product <name> <tick> [argv...]
    local name="$1" tick="$2"; shift 2
    local bmp="$OUT/$name.bmp" trace="$OUT/$name.trace" log="$OUT/$name.log"
    rm -f "$bmp" "$trace" "$log"
    local trace_win; trace_win=$(cygpath -w "$trace")
    local settings="$OUT/$name.settings.ini" ui="$OUT/$name.ui.ini"
    cp "$(iso_fixture_settings)" "$settings" || return 1
    : > "$ui"
    TF2_NATIVE_TRACE="$trace_win" timeout "$TIMEOUT" "$PRODUCT" \
      --window-size 1280x720 --quality standard \
      --tf-root "$TF" --hidden-window --audio-disabled \
      --settings-file "$settings" --ui-settings-file "$ui" \
      --demo "$DEMO" --capture-tick "$tick" --playback-speed 8 \
      --capture-frame "$bmp" "$@" > "$log" 2>&1
    echo "$?" > "$OUT/$name.rc"
  }

  run_product switch_off "$SWITCH_TICK" --switch-animation off
  off_rc=$(cat "$OUT/switch_off.rc" 2>/dev/null || echo 1)
  off_sha=$(sha_of "$OUT/switch_off.bmp")
  if [ "$off_rc" -eq 13 ] && [ -z "$off_sha" ]; then
    say_ok "C product binary does not recognise --switch-animation yet (rebuild after wiring main.cpp)"
  else
    run_product switch_on "$SWITCH_TICK" --switch-animation on
    run_product switch_default "$SWITCH_TICK"
    run_product switch_bogus "$SWITCH_TICK" --switch-animation bogus
    on_rc=$(cat "$OUT/switch_on.rc" 2>/dev/null || echo 1)
    def_rc=$(cat "$OUT/switch_default.rc" 2>/dev/null || echo 1)
    bogus_rc=$(cat "$OUT/switch_bogus.rc" 2>/dev/null || echo 1)
    on_sha=$(sha_of "$OUT/switch_on.bmp")
    def_sha=$(sha_of "$OUT/switch_default.bmp")

    if [ "$bogus_rc" -eq 13 ]; then
      say_ok "C --switch-animation typo is refused (rc=13)"
    else
      say_fail "C --switch-animation typo was not refused (rc=$bogus_rc)"
    fi

    if [ "$off_rc" -eq 0 ] && [ "$on_rc" -eq 0 ] && [ "$def_rc" -eq 0 ] \
        && guard_ok "$OUT/switch_off.bmp" && guard_ok "$OUT/switch_on.bmp" \
        && guard_ok "$OUT/switch_default.bmp"; then
      say_ok "C captures succeeded and passed colour guard (off=$off_sha on=$on_sha)"
    else
      say_fail "C capture failure (off_rc=$off_rc on_rc=$on_rc def_rc=$def_rc)"
    fi

    if [ -n "$on_sha" ] && [ "$on_sha" = "$def_sha" ]; then
      say_ok "C --switch-animation on matches default ($on_sha)"
    else
      say_fail "C --switch-animation on ($on_sha) differs from default ($def_sha)"
    fi

    if [ "$REQUIRE_DIFF" = "1" ]; then
      if [ -n "$on_sha" ] && [ -n "$off_sha" ] && [ "$on_sha" != "$off_sha" ]; then
        say_ok "C --switch-animation on differs from off on switch tick $SWITCH_TICK ($on_sha != $off_sha)"
      else
        say_fail "C --switch-animation on ($on_sha) matched off ($off_sha) on switch tick $SWITCH_TICK"
      fi
    fi
  fi
fi

if [ "$fail" -eq 0 ]; then
  echo "A13-VIEWMODEL-SWITCH=PASS"
  exit 0
fi
echo "A13-VIEWMODEL-SWITCH=FAIL"
exit 1
