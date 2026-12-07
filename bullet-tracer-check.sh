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
#      - §17.5 width: the on/off ink difference must be a ribbon, not a 1px
#        LINELIST. It measures the changed-pixel count and the orientation-free
#        thickness of the tracer ink at the fixed tick/camera and requires both
#        to clear thresholds a one-pixel line cannot reach (the pre-ribbon
#        baseline was ink=326 px, thickness=1.0 px). Red control: patch
#        native/src/bullet_tracer.cpp to emit halfWidth = 0 (degenerate strip =
#        zero ink), rebuild, and require the width assertion to FAIL; then
#        restore the source byte-identically, rebuild, and require the capture
#        to return to the pinned green frame.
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

    // §17.5: every emitted segment must carry the same positive half width;
    // the renderer scales it into a world-space ribbon, and a zero here is the
    // degenerate strip the product red control mutates in.
    const bool widthOk = s0.halfWidth > 0.0f
                         && approx(s0.halfWidth, s1.halfWidth)
                         && approx(s1.halfWidth, s2.halfWidth);
    allOk = check(widthOk, "segments_carry_uniform_positive_half_width") && allOk;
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

    # §17.5: the pass must draw a widened ribbon, not a 1px LINELIST. D3D11's
    # LINELIST has no width state, so before the ribbon "on" minus "off" was
    # exactly the one-pixel line: 326 changed pixels, thickness 1.0 px at this
    # tick/camera. Require ink and thickness a one-pixel line cannot produce.
    WIDTH_MIN_INK=900
    WIDTH_MIN_THICKNESS=3.0
    WIDTH_PROBE="$OUT/tracer_width_probe.py"
    cat > "$WIDTH_PROBE" <<'PYEOF'
import struct
import sys

def read_bmp(path):
    data = open(path, 'rb').read()
    if data[:2] != b'BM':
        raise SystemExit('not a BMP: %s' % path)
    off = struct.unpack_from('<I', data, 10)[0]
    w = struct.unpack_from('<i', data, 18)[0]
    h = struct.unpack_from('<i', data, 22)[0]
    bpp = struct.unpack_from('<H', data, 28)[0]
    if bpp not in (24, 32):
        raise SystemExit('unsupported bpp %d' % bpp)
    top_down = h < 0
    h = abs(h)
    stride = ((w * (bpp // 8)) + 3) & ~3
    px = bpp // 8
    rows = []
    for y in range(h):
        base = off + (y if top_down else (h - 1 - y)) * stride
        rows.append(data[base:base + w * px])
    return w, h, px, rows

on_path, off_path = sys.argv[1], sys.argv[2]
thresh = int(sys.argv[3]) if len(sys.argv) > 3 else 8
w, h, px, on = read_bmp(on_path)
w2, h2, px2, off = read_bmp(off_path)
if (w, h, px) != (w2, h2, px2):
    raise SystemExit('frame size mismatch')
ink = 0
max_row_run = 0
xmin, xmax, ymin, ymax = w, -1, h, -1
for y in range(h):
    rowon = on[y]
    rowoff = off[y]
    run = 0
    for x in range(w):
        i = x * px
        d0 = abs(rowon[i] - rowoff[i])
        d1 = abs(rowon[i + 1] - rowoff[i + 1])
        d2 = abs(rowon[i + 2] - rowoff[i + 2])
        if d0 >= thresh or d1 >= thresh or d2 >= thresh:
            ink += 1
            run += 1
            if run > max_row_run:
                max_row_run = run
            if x < xmin: xmin = x
            if x > xmax: xmax = x
            if y < ymin: ymin = y
            if y > ymax: ymax = y
        else:
            run = 0
bw = (xmax - xmin + 1) if ink else 0
bh = (ymax - ymin + 1) if ink else 0
span = max(bw, bh)
thickness = (float(ink) / float(span)) if span else 0.0
print('frame=%dx%d' % (w, h))
print('ink_pixels=%d' % ink)
print('bbox_w=%d' % bw)
print('bbox_h=%d' % bh)
print('max_row_run=%d' % max_row_run)
print('thickness_px=%.3f' % thickness)
PYEOF

    width_ink=0
    width_thickness=0
    if [ -x "$PY" ]; then
      "$PY" "$WIDTH_PROBE" "$OUT/on.bmp" "$OUT/off.bmp" > "$OUT/width-on.txt" 2>"$OUT/width-on.err"
      width_ink=$(sed -n 's/^ink_pixels=//p' "$OUT/width-on.txt" | head -1)
      width_thickness=$(sed -n 's/^thickness_px=//p' "$OUT/width-on.txt" | head -1)
      [ -n "$width_ink" ] || width_ink=0
      [ -n "$width_thickness" ] || width_thickness=0
    fi
    width_ok=0
    if [ "$width_ink" -ge "$WIDTH_MIN_INK" ] \
        && awk -v t="$width_thickness" -v m="$WIDTH_MIN_THICKNESS" 'BEGIN { exit !(t + 0 >= m + 0) }'; then
      width_ok=1
    fi
    if [ "$width_ok" -eq 1 ]; then
      say_ok "C tracer ink is a widened ribbon (ink=$width_ink px, thickness=$width_thickness px >= $WIDTH_MIN_INK px / $WIDTH_MIN_THICKNESS px)"
    else
      say_fail "C tracer ink is too thin for a ribbon (ink=$width_ink px, thickness=$width_thickness px; require >= $WIDTH_MIN_INK px and >= $WIDTH_MIN_THICKNESS px, a 1px LINELIST measures 326 / 1.0)"
    fi

    # C red control: the assertion above must measure the ribbon width, not just
    # "on != off". Force the builder to emit halfWidth = 0 (degenerate strip,
    # zero area -> no ink), rebuild, and require the width assertion to FAIL.
    if [ -x "$PY" ] && [ -f "$ROOT/env-msvc.sh" ]; then
      echo "--- C width red control: halfWidth=0 must fail the width assertion ---"
      width_bak="$OUT/bullet_tracer.width.bak"
      width_src="$ROOT/native/src/bullet_tracer.cpp"
      cp "$width_src" "$width_bak"
      width_patch_ok=0
      "$PY" - "$width_src" <<'PYEOF' && width_patch_ok=1
import sys
path = sys.argv[1]
data = open(path, 'r', encoding='utf-8').read()
old = 'segment.halfWidth = kTracerHalfWidth;'
new = 'segment.halfWidth = 0.0f;'
if data.count(old) != 1:
    sys.stderr.write('halfWidth anchor count %d\n' % data.count(old))
    raise SystemExit(1)
open(path, 'w', encoding='utf-8', newline='').write(data.replace(old, new))
raise SystemExit(0)
PYEOF
      if [ "$width_patch_ok" -eq 1 ] \
          && bash "$ROOT/build-target.sh" tf2_demo_native > "$OUT/width-red-build.log" 2>&1; then
        run_capture on_width0 --bullet-tracer on
        width0_ink=0
        width0_thickness=0
        "$PY" "$WIDTH_PROBE" "$OUT/on_width0.bmp" "$OUT/off.bmp" > "$OUT/width-on-width0.txt" 2>/dev/null
        width0_ink=$(sed -n 's/^ink_pixels=//p' "$OUT/width-on-width0.txt" | head -1)
        width0_thickness=$(sed -n 's/^thickness_px=//p' "$OUT/width-on-width0.txt" | head -1)
        [ -n "$width0_ink" ] || width0_ink=0
        [ -n "$width0_thickness" ] || width0_thickness=0
        width0_ok=0
        if [ "$width0_ink" -ge "$WIDTH_MIN_INK" ] \
            && awk -v t="$width0_thickness" -v m="$WIDTH_MIN_THICKNESS" 'BEGIN { exit !(t + 0 >= m + 0) }'; then
          width0_ok=1
        fi
        if [ "$width0_ok" -eq 0 ]; then
          say_ok "C width red control went red (halfWidth=0: ink=$width0_ink px, thickness=$width0_thickness px)"
        else
          say_fail "C width red control stayed green (halfWidth=0 still measures ink=$width0_ink px / $width0_thickness px -- the assertion is not measuring the width)"
        fi
        cp "$width_bak" "$width_src"
        touch "$width_src"
        if cmp -s "$width_bak" "$width_src" \
            && bash "$ROOT/build-target.sh" tf2_demo_native > "$OUT/width-restore-build.log" 2>&1; then
          run_capture on_restored --bullet-tracer on
          restored_sha=$(sha_of "$OUT/on_restored.bmp")
          if [ -n "$restored_sha" ] && [ "$restored_sha" = "$on_sha" ]; then
            say_ok "C width restore rebuilt to the pinned green frame ($restored_sha)"
          else
            say_fail "C width restore frame mismatch (restored=$restored_sha pinned=$on_sha)"
          fi
        else
          say_fail "C width restore rebuild failed (see $OUT/width-restore-build.log)"
        fi
      else
        cp "$width_bak" "$width_src" 2>/dev/null
        touch "$width_src" 2>/dev/null
        say_fail "C width red control could not run (patch=$width_patch_ok, see $OUT/width-red-build.log)"
        bash "$ROOT/build-target.sh" tf2_demo_native > "$OUT/width-restore-build.log" 2>&1
      fi
    else
      say_fail "C width red control could not run (needs python and env-msvc.sh)"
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
