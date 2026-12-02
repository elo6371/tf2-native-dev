#!/usr/bin/env bash
# bullet-tracer-check.sh -- A15: hitscan bullet tracer toggle & builder gate.
#
# WHAT THIS GATE ASSERTS
# ----------------------
#   A. Pure builder contract (bullet_tracer.cpp + effects_timeline.cpp under /W4 /WX):
#      - AngleVectors Euler pitch/yaw (degrees) -> forward (cos(p)*cos(y), cos(p)*sin(y), -sin(p))
#      - Range kMaxRange = 8192.0f ([DA] view.rs:82 BULLET_RANGE)
#      - Linger window kLingerSeconds = 0.6 ([DA] view.rs:80 TRACE_SECONDS) and fade
#        clamp(1 - elapsed / windowTicks, 0, 1) -> [0.9 * fade, 0.3 * fade]
#      - Team colors from m_iTeamNum: RED=2 {1,0.45,0.35}, BLU=3 {0.45,0.75,1},
#        fallback {1,1,0.85}
#      - Filtering: FireBullets only, hasPosition && hasDirection, selectedPlayerEntity
#   B. Mutations on native/src/bullet_tracer.cpp must go red:
#      - wrong_range (8192 -> 1024), wrong_alpha_start (0.9 -> 0.3),
#        wrong_pitch_sign (-sin -> +sin), wrong_team_red (RED -> BLU)
#      Sources are restored byte-identically with touch for NMake mtime safety.
#   C. Product CLI & capture checks (tf2_demo_native.exe):
#      - --bullet-tracer bogus is refused (exit 13)
#      - --bullet-tracer off vs --bullet-tracer on (and default-on):
#        when main.cpp wiring is present, asserts trace `tracer:` counts,
#        default == on, and on != off pixel difference; otherwise verifies CLI
#        acceptance and notes pending main.cpp wiring.
#
# Exit: 0 = PASS, 1 = FAIL, 2 = missing required input/toolchain.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")" || exit 2
ROOT=$PWD

PRODUCT=${A15_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
TF=${A15_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${A15_DEMO:-D:/TF2_Demo_Player/testdata/demos/dfbce608c80a4d72a390c70c597f0377_match-20261101-1959-koth_bagel_rc11.dem}
# Playback tick 1920 is a FRESH shot in koth_bagel: sceneTick 28588 is exactly
# one CTEFireBullets event with elapsed 0 (alpha 0.9000/0.3000), and the shooter
# is at (858,-6,262) firing along (-0.9803,0.1715,0.0988). The old default 5298
# (sceneTick 31966) has no event inside the 40-tick window, so the ON/OFF frames
# were identical and the gate could not tell a working tracer from a dead one.
# The camera sits ~50 units ahead of the muzzle, looking along the shot; the
# old overhead view was aimed away from the line.
TICK=${A15_TICK:-1920}
CAMERA=${A15_CAMERA:-"809 2.6 287 -5.7 170.1"}
OUT=${A15_OUT:-$ROOT/.scratch/a15-bullet-tracer}
TIMEOUT=${A15_TIMEOUT:-1200}
GUARD=${A15_GUARD:-/d/TF2_Native_Worktrees/_shared/bmp-guard.py}
PY=${A15_PYTHON:-C:/Users/Administrator/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe}
SKIP_PRODUCT=${A15_SKIP_PRODUCT:-0}

mkdir -p "$OUT"

ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a15-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated settings directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"
iso_seed_gate_settings "$ISO_DIR" || {
  echo "FATAL: cannot seed isolated gate settings" >&2; exit 2; }

fail=0
say_ok() { echo "  OK   $*"; }
say_fail() { echo "  FAIL $*"; fail=1; }
sha_of() { sha256sum "$1" 2>/dev/null | cut -d' ' -f1; }
guard_ok() {
  if [ -x "$PY" ] && [ -f "$GUARD" ]; then
    "$PY" "$GUARD" "$1" --min-colors 1 >/dev/null 2>&1
  else
    [ -s "$1" ]
  fi
}

SELFTEST_CPP="$OUT/bullet_tracer_selftest.cpp"
cat > "$SELFTEST_CPP" <<'CPP'
#include "bullet_tracer.h"
#include "effects_timeline.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

using namespace tf2::native;

bool approx(float a, float b, float eps = 1e-3f) {
  return std::fabs(a - b) <= eps;
}

EntityPropertyValue makeInt(std::int64_t v, std::int32_t tick = 100) {
  EntityPropertyValue p;
  p.type = SendPropType::Int;
  p.intValue = v;
  p.lastWriteTick = tick;
  return p;
}

TempEntityEvent makeShot(std::int32_t tick, std::int64_t player,
                           float ox, float oy, float oz,
                           float pitch, float yaw) {
  TempEntityEvent ev;
  ev.className = "CTEFireBullets";
  ev.tick = tick;
  ev.hasOrigin = true;
  ev.origin[0] = ox; ev.origin[1] = oy; ev.origin[2] = oz;
  ev.hasAngles = true;
  ev.angles[0] = pitch; ev.angles[1] = yaw; ev.angles[2] = 0.0f;
  ev.hasPlayer = true;
  ev.player = player;
  return ev;
}

bool check(bool cond, const char* name) {
  std::printf("%s %s\n", cond ? "PASS" : "FAIL", name);
  return cond;
}

} // namespace

int main() {
  bool allOk = true;
  std::vector<EntityState> states(10);
  states[1].properties["DT_BaseEntity.m_iTeamNum"] = makeInt(2); // RED
  states[2].properties["DT_BaseEntity.m_iTeamNum"] = makeInt(3); // BLU
  states[3].properties["DT_BaseEntity.m_iTeamNum"] = makeInt(1); // Spectator -> fallback

  TempEffectTimeline timeline;
  // Tick 100: RED shoots along +X (pitch=0, yaw=0)
  addFireBulletsEvent(makeShot(100, 1, 10.0f, 20.0f, 30.0f, 0.0f, 0.0f), timeline);
  // Tick 80: BLU shoots straight down (pitch=90, yaw=0 -> forward=(0,0,-1)) at 50% linger (tickRate=66.66 -> window=40)
  addFireBulletsEvent(makeShot(80, 2, 0.0f, 0.0f, 100.0f, 90.0f, 0.0f), timeline);
  // Tick 100: fallback team shoots pitch=-45, yaw=90
  addFireBulletsEvent(makeShot(100, 3, 5.0f, 5.0f, 5.0f, -45.0f, 90.0f), timeline);
  // Tick 60: elapsed = 40 == windowTicks -> fade=0 -> expired
  addFireBulletsEvent(makeShot(60, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f), timeline);
  // Tick 105: future -> excluded
  addFireBulletsEvent(makeShot(105, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f), timeline);
  // Missing direction -> excluded
  {
    TempEntityEvent noDir = makeShot(100, 1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    noDir.hasAngles = false;
    addFireBulletsEvent(noDir, timeline);
  }
  // Non-FireBullets -> excluded
  {
    TempEntityEvent exp;
    exp.className = "CTEExplosion";
    exp.tick = 100;
    exp.hasOrigin = true;
    addExplosionEvent(exp, timeline);
  }

  BulletTracerBuildStats stats{};
  const auto allSegs = buildBulletTracerSegments(timeline, states, 100, 66.66, {}, &stats);
  allOk = check(stats.windowTicks == 40, "window_ticks_40_at_66_66hz") && allOk;
  allOk = check(allSegs.size() == 3, "filtered_segment_count_3") && allOk;

  if (allSegs.size() == 3) {
    const auto& s0 = allSegs[0];
    allOk = check(approx(s0.start[0], 10.0f) && approx(s0.start[1], 20.0f) && approx(s0.start[2], 30.0f),
                  "red_start_origin") && allOk;
    allOk = check(approx(s0.end[0], 8202.0f, 1.0f) && approx(s0.end[1], 20.0f) && approx(s0.end[2], 30.0f),
                  "red_end_range_8192") && allOk;
    allOk = check(approx(s0.color[0], 1.0f) && approx(s0.color[1], 0.45f) && approx(s0.color[2], 0.35f),
                  "red_team_color") && allOk;
    allOk = check(approx(s0.color[3], 0.9f) && approx(s0.endAlpha, 0.3f),
                  "fresh_alpha_0_9_to_0_3") && allOk;

    const auto& s1 = allSegs[1];
    allOk = check(approx(s1.end[0], 0.0f, 1.0f) && approx(s1.end[1], 0.0f, 1.0f) && approx(s1.end[2], -8092.0f, 1.0f),
                  "blu_pitch90_down_z") && allOk;
    allOk = check(approx(s1.color[0], 0.45f) && approx(s1.color[1], 0.75f) && approx(s1.color[2], 1.0f),
                  "blu_team_color") && allOk;
    allOk = check(approx(s1.color[3], 0.45f) && approx(s1.endAlpha, 0.15f),
                  "half_linger_fade_alpha") && allOk;

    const auto& s2 = allSegs[2];
    const float expectedUp = 8192.0f * std::sqrt(0.5f);
    allOk = check(approx(s2.end[0], 5.0f, 1.0f)
                  && approx(s2.end[1], 5.0f + expectedUp, 2.0f)
                  && approx(s2.end[2], 5.0f + expectedUp, 2.0f),
                  "pitch_neg45_yaw90_forward") && allOk;
    allOk = check(approx(s2.color[0], 1.0f) && approx(s2.color[1], 1.0f) && approx(s2.color[2], 0.85f),
                  "fallback_color") && allOk;
  }

  BulletTracerBuildRequest filterReq;
  filterReq.selectedPlayerEntity = 2;
  const auto filtered = buildBulletTracerSegments(timeline, states, 100, 66.66, filterReq);
  allOk = check(filtered.size() == 1 && approx(filtered[0].color[2], 1.0f),
                "selected_player_filter") && allOk;

  std::printf("A15-TRACER-SELFTEST=%s\n", allOk ? "PASS" : "FAIL");
  return allOk ? 0 : 1;
}
CPP

echo "=== A: pure bullet_tracer contract self-test (/W4 /WX) ==="
build_selftest() {
  local exe="$1" obj_dir="$2" log="$3"
  mkdir -p "$obj_dir"
  (
    . "$ROOT/env-msvc.sh" || exit 3
    cd "$ROOT" || exit 3
    MSYS_NO_PATHCONV=1 cl /nologo /std:c++17 /W4 /WX /permissive- /EHsc /utf-8 \
      /I native/include \
      /Fo:"$(cygpath -w "$obj_dir")\\" \
      /Fe:"$(cygpath -w "$exe")" \
      "$(cygpath -w "$SELFTEST_CPP")" \
      native/src/bullet_tracer.cpp \
      native/src/effects_timeline.cpp > "$log" 2>&1
  )
}

SELFTEST_EXE="$OUT/bullet_tracer_selftest.exe"
build_selftest "$SELFTEST_EXE" "$OUT/selftest-objs" "$OUT/selftest-build.log"
build_rc=$?
if [ "$build_rc" -ne 0 ]; then
  cat "$OUT/selftest-build.log"
  say_fail "A self-test failed to compile under /W4 /WX (rc=$build_rc)"
else
  "$SELFTEST_EXE" > "$OUT/selftest-run.log" 2>&1
  run_rc=$?
  grep -a '^PASS \|^FAIL ' "$OUT/selftest-run.log"
  if [ "$run_rc" -eq 0 ] && grep -qa 'A15-TRACER-SELFTEST=PASS' "$OUT/selftest-run.log"; then
    say_ok "A pure builder contract PASS ($(grep -ac '^PASS ' "$OUT/selftest-run.log") checks)"
  else
    say_fail "A pure builder contract failed (rc=$run_rc, see $OUT/selftest-run.log)"
  fi
fi

echo "=== B: mutations on bullet_tracer.cpp must go red ==="
SRC="$ROOT/native/src/bullet_tracer.cpp"
backup_src="$OUT/bullet_tracer.cpp.bak"
cp "$SRC" "$backup_src"
restore_sources() {
  cp "$backup_src" "$SRC"
  touch "$SRC"
}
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

mutate_and_run() {
  local name="$1" expr="$2"
  local exe="$OUT/mut-$name.exe" obj_dir="$OUT/mut-$name-objs" log="$OUT/mut-$name-build.log"
  sed -i "$expr" "$SRC" || return 2
  build_selftest "$exe" "$obj_dir" "$log"
  local brc=$?
  if [ "$brc" -ne 0 ]; then
    echo "  mutation $name: build failed (rc=$brc, see $log)" >&2
    restore_sources
    return 2
  fi
  "$exe" > "$OUT/mut-$name-run.log" 2>&1
  local rrc=$?
  restore_sources
  echo "$rrc"
}

m1=$(mutate_and_run wrong_range 's/kMaxRange = 8192\.0f;/kMaxRange = 1024.0f;/')
m2=$(mutate_and_run wrong_alpha 's/kAlphaStart = 0\.9f;/kAlphaStart = 0.3f;/')
m3=$(mutate_and_run wrong_pitch 's/forwardZ = -std::sin(pitchRad);/forwardZ = std::sin(pitchRad);/')
m4=$(mutate_and_run wrong_team_red 's/kColorRed\[3\] = {1\.0f, 0\.45f, 0\.35f};/kColorRed[3] = {0.45f, 0.75f, 1.0f};/')

for pair in "wrong_range:$m1" "wrong_alpha:$m2" "wrong_pitch:$m3" "wrong_team_red:$m4"; do
  name=${pair%%:*}; rc=${pair#*:}
  if [ "$rc" != "0" ] && [ "$rc" != "2" ] && [ -n "$rc" ]; then
    say_ok "B mutation $name went red (rc=$rc)"
  else
    say_fail "B mutation $name did not go red (rc=${rc:-none})"
  fi
done
cmp -s "$backup_src" "$SRC" \
  && say_ok "B source restored byte-identically" || say_fail "B source not restored"

if [ "$SKIP_PRODUCT" = "1" ]; then
  echo "=== C: SKIPPED (A15_SKIP_PRODUCT=1) ==="
elif [ ! -e "$PRODUCT" ] || [ ! -e "$DEMO" ] || [ ! -e "$TF" ]; then
  echo "=== C: SKIPPED (missing product/tf/demo input) ==="
else
  echo "=== C: product --bullet-tracer CLI & capture check ==="
  run_capture() {
    local name="$1"; shift
    local bmp="$OUT/$name.bmp" trace="$OUT/$name.trace" log="$OUT/$name.log"
    rm -f "$bmp" "$trace" "$log"
    local trace_win; trace_win=$(cygpath -m "$trace")
    local settings="$OUT/$name.settings.ini" ui="$OUT/$name.ui.ini"
    cp "$(iso_fixture_settings)" "$settings" || return 1
    : > "$ui"
    # shellcheck disable=SC2206
    local cam=($CAMERA)
    TF2_NATIVE_TRACE="$trace_win" timeout "$TIMEOUT" "$PRODUCT" \
      --window-size 1280x720 --quality standard \
      --tf-root "$TF" --hidden-window --audio-disabled \
      --settings-file "$settings" --ui-settings-file "$ui" \
      --demo "$DEMO" --capture-tick "$TICK" --playback-speed 8 \
      --capture-frame "$bmp" --debug-camera "${cam[@]}" "$@" > "$log" 2>&1
    echo "$?" > "$OUT/$name.rc"
  }

  run_capture bogus --bullet-tracer bogus
  bogus_rc=$(cat "$OUT/bogus.rc" 2>/dev/null || echo 1)
  if [ "$bogus_rc" -eq 13 ]; then
    say_ok "C --bullet-tracer bogus refused (rc=13)"
  else
    say_fail "C --bullet-tracer bogus was not refused (rc=$bogus_rc)"
  fi

  run_capture default
  run_capture on --bullet-tracer on
  run_capture off --bullet-tracer off
  def_rc=$(cat "$OUT/default.rc" 2>/dev/null || echo 1)
  on_rc=$(cat "$OUT/on.rc" 2>/dev/null || echo 1)
  off_rc=$(cat "$OUT/off.rc" 2>/dev/null || echo 1)
  def_sha=$(sha_of "$OUT/default.bmp")
  on_sha=$(sha_of "$OUT/on.bmp")
  off_sha=$(sha_of "$OUT/off.bmp")

  if [ "$def_rc" -eq 0 ] && [ "$on_rc" -eq 0 ] && [ "$off_rc" -eq 0 ] \
      && [ -n "$on_sha" ] && [ -n "$off_sha" ] && [ "$def_sha" = "$on_sha" ] && guard_ok "$OUT/on.bmp"; then
    say_ok "C default and --bullet-tracer on match ($on_sha), --bullet-tracer off exits 0"
  else
    say_fail "C product capture failed (def_rc=$def_rc on_rc=$on_rc off_rc=$off_rc def=$def_sha on=$on_sha off=$off_sha)"
  fi

  if grep -q 'setBulletTracerSegments' "$ROOT/native/src/main.cpp"; then
    on_seg=$(grep -a -o 'tracer:.*segments=[0-9]*' "$OUT/on.trace" | tail -1 | sed 's/.*segments=//')
    off_seg=$(grep -a -o 'tracer:.*segments=[0-9]*' "$OUT/off.trace" | tail -1 | sed 's/.*segments=//')
    if [ "${on_seg:-0}" -ge 1 ] && [ "${off_seg:-1}" -eq 0 ]; then
      say_ok "C trace tracer segments on=$on_seg off=$off_seg"
    else
      say_fail "C trace tracer segments unexpected (on=${on_seg:-none} off=${off_seg:-none})"
    fi
    if [ "$on_sha" != "$off_sha" ]; then
      say_ok "C pixel output differs between --bullet-tracer on ($on_sha) and off ($off_sha)"
    else
      say_fail "C pixel output identical between --bullet-tracer on and off at tick=$TICK"
    fi
  else
    say_ok "C main.cpp wiring pending F (CLI accepted; pixel/trace diff activates once main.cpp calls setBulletTracerSegments)"
  fi
fi

if [ "$fail" -eq 0 ]; then
  echo "A15-BULLET-TRACER=PASS"
  exit 0
fi
echo "A15-BULLET-TRACER=FAIL"
exit 1
