#!/usr/bin/env bash
# crosshair-check.sh -- A17 gate: first-person seekerOL crosshair overlay.
#
# WHAT IT ASSERTS
#   1. Geometry contract (--selftest-geometry):
#      - scale = 32 / 480 * viewportHeight rounded, clamped >= 16px ([DA] view.rs:73-74,4572);
#      - only HudPrimitiveKind::Rect (filled=true) primitives;
#      - all black outline rects precede white fill rects with >= 1px border;
#      - center dot covers (cx, cy); left '(' and right ')' arcs curve inward
#        (tip horizontal offset < midline horizontal offset);
#      - every rect sits inside the reported bounding box.
#   2. Product capture without --hud-live (default FirstPerson on cp_snakewater_final1):
#      - crosshair draws even when --hud-live is NOT passed;
#      - zero differing pixels outside crosshair bounding box vs --hud-off;
#      - inside the box: white center dot with black outline, white left/right
#        arcs with black outline, and inward curvature verified against straight
#        vertical coordinates;
#   3. Coexistence with --hud-live:
#      - both live readout header and center crosshair appear without clobbering;
#   4. Suppression guards (byte-identical crosshair box vs --hud-off control):
#      - --hud-off suppresses crosshair;
#      - --first-person off suppresses crosshair;
#      - --debug-camera suppresses crosshair (protects alpha/beta pins);
#      - --chase-camera suppresses crosshair;
#   5. Resolution scaling (--window-size 1920x1080):
#      - the crosshair grows with the CLIENT height and stays centred, with zero
#        differing pixels outside the 1080p box.
#   --window-size and TF2_NATIVE_WINDOW_SIZE pin the OUTER window (W1), so the
#   client is 1264x681 for a 1280x720 request and 1904x1041 for a 1920x1080
#   request at DPI 96. Expected size/centre/probes are derived from the trace's
#   client rect; the pure geometry self-test above pins the 32/480 rule itself.
#   6. --mutation: drops the center dot or outline in crosshair_overlay.cpp and
#      requires the gate to go red, then restores byte-identically via gl_restore.
#
# Usage: bash crosshair-check.sh [--selftest-geometry] [--print-out] [--mutation]
# Exit:  0 = every assertion held.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")" || exit 2
export LC_ALL=C
ROOT="$PWD"

. "$ROOT/tools/gate-lib.sh"
. "$ROOT/verify-iso.sh"

EXE="${CROSSHAIR_CHECK_EXE:-$ROOT/native/build-nmake/tf2_demo_native.exe}"
TF="${CROSSHAIR_CHECK_TF:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}"
DEMO="${CROSSHAIR_CHECK_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}"
RUN_TAG="$(date +%Y%m%d%H%M%S)-$$"
OUT="${CROSSHAIR_CHECK_OUT:-$ROOT/.scratch/a17-crosshair/$RUN_TAG}"
SCRATCH="${CROSSHAIR_CHECK_SCRATCH:-$ROOT/.scratch/a17-crosshair-work/$RUN_TAG}"
TICK="${CROSSHAIR_CHECK_TICK:-2000}"
RUN_TIMEOUT="${CROSSHAIR_CHECK_TIMEOUT:-300}"

PY=""
for cand in "${CROSSHAIR_CHECK_PYTHON:-}" \
  "C:/Users/Administrator/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe" \
  "C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe" \
  "C:/Users/Administrator/AppData/Local/Programs/Python/Python310/python.exe" \
  python python3 py; do
  [ -n "$cand" ] || continue
  if [ -x "$cand" ] || command -v "$cand" >/dev/null 2>&1; then PY="$cand"; break; fi
done

SELFTEST_GEOMETRY=0
PRINT_OUT=0
MUTATION=0
for arg in "$@"; do
  case "$arg" in
    --selftest-geometry) SELFTEST_GEOMETRY=1 ;;
    --print-out) PRINT_OUT=1 ;;
    --mutation) MUTATION=1 ;;
    *) echo "unknown argument: $arg" >&2; exit 2 ;;
  esac
done

if [ "$PRINT_OUT" -eq 1 ]; then
  echo "CROSSHAIR-OUT out=$OUT scratch=$SCRATCH"
  exit 0
fi

[ -n "$PY" ] || { echo "FATAL: no python interpreter found" >&2; exit 2; }
mkdir -p "$OUT" "$SCRATCH" || exit 2

ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a17-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated settings directory" >&2; exit 2; }
iso_chain_exit "$ISO_DIR"
iso_seed_gate_settings "$ISO_DIR" || {
  echo "FATAL: cannot seed isolated gate settings" >&2; exit 2; }
ISO_SETTINGS=$(cygpath -m "$ISO_DIR/settings.ini")
ISO_UI=$(cygpath -m "$ISO_DIR/ui.ini")

fail=0
say_ok() { echo "  OK   $*"; }
say_fail() { echo "  FAIL $*"; fail=1; }

run_geometry_selftest() {
  echo "=== 1. crosshair_overlay pure geometry self-test ==="
  local probe_cpp="$SCRATCH/crosshair_selftest.cpp"
  local probe_exe="$SCRATCH/crosshair_selftest.exe"
  local probe_log="$SCRATCH/crosshair_selftest_build.log"
  cat > "$probe_cpp" <<'EOF'
#include "crosshair_overlay.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

bool approx(float a, float b, float eps = 1e-4f) {
  return std::fabs(a - b) <= eps;
}

bool checkViewport(int w, int h, int expectSize) {
  const auto m = tf2::native::computeCrosshairMetrics(w, h);
  const auto prims = tf2::native::buildCrosshairPrimitives(w, h);
  if (m.sizePx != expectSize) {
    std::printf("FAIL %dx%d: sizePx=%d expect=%d\n", w, h, m.sizePx, expectSize);
    return false;
  }
  if (m.centerX != w / 2 || m.centerY != h / 2) {
    std::printf("FAIL %dx%d: center=(%d,%d)\n", w, h, m.centerX, m.centerY);
    return false;
  }
  if (prims.size() < 6u || (prims.size() % 2u) != 0u) {
    std::printf("FAIL %dx%d: unexpected primitive count=%zu\n", w, h, prims.size());
    return false;
  }
  const std::size_t half = prims.size() / 2u;
  for (std::size_t i = 0; i < prims.size(); ++i) {
    const auto& p = prims[i];
    if (p.kind != tf2::native::Renderer::HudPrimitiveKind::Rect || !p.filled) {
      std::printf("FAIL %dx%d: prim[%zu] not filled Rect\n", w, h, i);
      return false;
    }
    const bool expectOutline = i < half;
    const float target = expectOutline ? 0.0f : 1.0f;
    if (!approx(p.colour[0], target) || !approx(p.colour[1], target)
        || !approx(p.colour[2], target) || !approx(p.colour[3], 1.0f)) {
      std::printf("FAIL %dx%d: prim[%zu] wrong colour\n", w, h, i);
      return false;
    }
    if (p.x < static_cast<float>(m.boxX) || p.y < static_cast<float>(m.boxY)
        || p.x + p.w > static_cast<float>(m.boxX + m.boxW)
        || p.y + p.h > static_cast<float>(m.boxY + m.boxH)) {
      std::printf("FAIL %dx%d: prim[%zu] outside bbox\n", w, h, i);
      return false;
    }
  }
  // Every fill rect has a matching larger outline rect at index - half.
  for (std::size_t i = half; i < prims.size(); ++i) {
    const auto& ol = prims[i - half];
    const auto& fl = prims[i];
    if (!(ol.x <= fl.x - 1.0f && ol.y <= fl.y - 1.0f
          && ol.x + ol.w >= fl.x + fl.w + 1.0f
          && ol.y + ol.h >= fl.y + fl.h + 1.0f)) {
      std::printf("FAIL %dx%d: fill[%zu] missing >=1px outline\n", w, h, i);
      return false;
    }
  }
  // Center dot (first fill rect) covers (centerX, centerY).
  const auto& dot = prims[half];
  if (!(dot.x <= static_cast<float>(m.centerX)
        && static_cast<float>(m.centerX) < dot.x + dot.w
        && dot.y <= static_cast<float>(m.centerY)
        && static_cast<float>(m.centerY) < dot.y + dot.h)) {
    std::printf("FAIL %dx%d: dot does not cover center\n", w, h);
    return false;
  }
  // Arcs curve inward: tip x distance from centerX < midline x distance.
  const auto& topLeftTip = prims[half + 1u];
  const auto& midLeft = prims[half + 1u + 2u * (tf2::native::kCrosshairArcSegments / 2)];
  const float tipDist = static_cast<float>(m.centerX) - (topLeftTip.x + 0.5f * topLeftTip.w);
  const float midDist = static_cast<float>(m.centerX) - (midLeft.x + 0.5f * midLeft.w);
  if (!(tipDist > 0.0f && midDist > tipDist + 1.0f)) {
    std::printf("FAIL %dx%d: arc does not curve inward (tip=%.2f mid=%.2f)\n",
      w, h, tipDist, midDist);
    return false;
  }
  std::printf("PASS %dx%d size=%d prims=%zu box=%d,%d,%d,%d\n",
    w, h, m.sizePx, prims.size(), m.boxX, m.boxY, m.boxW, m.boxH);
  return true;
}

}  // namespace

int main() {
  if (!tf2::native::buildCrosshairPrimitives(0, 0).empty()) return 1;
  if (!tf2::native::buildCrosshairPrimitives(-10, 720).empty()) return 1;
  bool ok = true;
  ok &= checkViewport(640, 480, 32);
  ok &= checkViewport(1280, 720, 48);
  ok &= checkViewport(1920, 1080, 72);
  ok &= checkViewport(320, 100, 16);
  std::printf("SELFTEST=%s\n", ok ? "PASS" : "FAIL");
  return ok ? 0 : 1;
}
EOF
  (
    export TF2_TOOLCHAIN_QUIET=1
    . "$ROOT/tools/tf2-toolchain.sh" || exit 2
    MSYS2_ARG_CONV_EXCL="*" cl.exe /nologo /EHsc /std:c++17 /W4 /WX /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN \
      -I"$(cygpath -m "$ROOT/native/include")" \
      -I"$(cygpath -m "$ROOT/native/third_party/lzma")" \
      "$(cygpath -m "$probe_cpp")" \
      "$(cygpath -m "$ROOT/native/src/crosshair_overlay.cpp")" \
      "/Fe:$(cygpath -m "$probe_exe")" \
      "/Fo:$(cygpath -m "$SCRATCH/")"
  ) > "$probe_log" 2>&1
  local build_rc=$?
  if [ "$build_rc" -ne 0 ] || [ ! -x "$probe_exe" ]; then
    cat "$probe_log"
    say_fail "geometry selftest build failed (rc=$build_rc)"
    return 1
  fi
  local run_out
  run_out=$("$probe_exe" 2>&1)
  local run_rc=$?
  printf '%s\n' "$run_out"
  if [ "$run_rc" -eq 0 ] && printf '%s\n' "$run_out" | grep -q 'SELFTEST=PASS'; then
    say_ok "geometry self-test passed (480p=32, 720p=48, 1080p=72, clamp=16)"
    return 0
  fi
  say_fail "geometry self-test failed (rc=$run_rc)"
  return 1
}

run_geometry_selftest || exit 1
if [ "$SELFTEST_GEOMETRY" -eq 1 ]; then
  echo "CROSSHAIR-SELFTEST=PASS"
  exit 0
fi

for path in "$EXE" "$TF" "$DEMO"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done
EXE_ABS="$(cygpath -m "$EXE")"

capture_at_tick() { # capture_at_tick <name> <target_tick> [extra_args...]
  local name="$1" target="$2"; shift 2
  local bmp="$SCRATCH/$name.bmp"
  local trace="$SCRATCH/$name.trace"
  local log="$SCRATCH/$name.log"
  local attempt rc ftick
  # CLAUDE rule: every arm names --window-size 1280x720 and --quality. The
  # 1080p arm supplies its own --window-size, so do not duplicate that flag.
  # The pre-scan takes the last --window-size; the fixture already writes the
  # standard preset, and --quality standard names it explicitly.
  local extra=(--quality standard) have_size=0 arg
  for arg in "$@"; do
    [ "$arg" = "--window-size" ] && have_size=1
  done
  [ "$have_size" -eq 1 ] || extra=(--window-size 1280x720 "${extra[@]}")
  for attempt in 1 2 3 4 5 6; do
    rm -f "$bmp" "$trace"
    TF2_NATIVE_TRACE="$(cygpath -m "$trace")" timeout -k 5 "$RUN_TIMEOUT" "$EXE_ABS" \
      --tf-root "$TF" --demo "$DEMO" \
      --hidden-window --audio-disabled \
      --settings-file "$ISO_SETTINGS" --ui-settings-file "$ISO_UI" \
      --playback-speed 8 --capture-tick "$target" \
      --capture-frame "$(cygpath -m "$bmp")" \
      "$@" "${extra[@]}" > "$log" 2>&1
    rc=$?
    ftick=$(grep -oE 'capture: wrote tick=[0-9]+' "$trace" 2>/dev/null | tail -1 | cut -d= -f2 || true)
    if [ "$rc" -eq 0 ] && [ "$ftick" = "$TICK" ] && [ -s "$bmp" ]; then
      echo "  captured $name (attempt=$attempt tick=$ftick)"
      return 0
    fi
    case "$ftick" in
      ''|*[!0-9]*) ;;
      *) target=$((target + TICK - ftick)); [ "$target" -lt 0 ] && target=0 ;;
    esac
  done
  echo "  capture failed for $name (last rc=$rc tick=${ftick:-none})"
  return 1
}

echo "=== 2. product captures (720p + suppression controls + 1080p) ==="
capture_at_tick fp_on "$TICK" || say_fail "capture fp_on"
capture_at_tick fp_hudoff "$TICK" --hud-off || say_fail "capture fp_hudoff"
capture_at_tick fp_live "$TICK" --hud-live || say_fail "capture fp_live"
capture_at_tick fp_off "$TICK" --first-person off || say_fail "capture fp_off"
capture_at_tick fp_off_hudoff "$TICK" --first-person off --hud-off || say_fail "capture fp_off_hudoff"
capture_at_tick debug_cam "$TICK" --debug-camera -3498.225 1021.852 1327.843 70.529329 134.999352 || say_fail "capture debug_cam"
capture_at_tick debug_cam_hudoff "$TICK" --debug-camera -3498.225 1021.852 1327.843 70.529329 134.999352 --hud-off || say_fail "capture debug_cam_hudoff"
capture_at_tick chase_cam "$TICK" --chase-camera || say_fail "capture chase_cam"
capture_at_tick chase_cam_hudoff "$TICK" --chase-camera --hud-off || say_fail "capture chase_cam_hudoff"
capture_at_tick res_1080 "$TICK" --window-size 1920x1080 || say_fail "capture res_1080"
capture_at_tick res_1080_hudoff "$TICK" --window-size 1920x1080 --hud-off || say_fail "capture res_1080_hudoff"

if [ "$fail" -ne 0 ]; then
  echo "CROSSHAIR-CHECK=FAIL (capture failure)"
  exit 1
fi

echo "=== 3. trace and pixel verification ==="
verify_captures() {
"$PY" - "$SCRATCH" <<'PYEOF'
import math
import os
import re
import struct
import sys

scratch = sys.argv[1]

def read_bmp(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:2] != b"BM":
        raise RuntimeError(f"not BMP: {path}")
    bf_off = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    if bpp not in (24, 32):
        raise RuntimeError(f"unsupported bpp={bpp} in {path}")
    top_down = h < 0
    h_abs = abs(h)
    comp = bpp // 8
    stride = (w * comp + 3) & ~3
    rows = []
    for y in range(h_abs):
        src_y = y if top_down else (h_abs - 1 - y)
        off = bf_off + src_y * stride
        rows.append(data[off:off + w * comp])
    return w, h_abs, comp, rows

def rgb(img, x, y):
    _, _, comp, rows = img
    row = rows[y]
    i = x * comp
    return (row[i + 2], row[i + 1], row[i])

def diff_counts(a, b, box):
    w, h, comp, rows_a = a
    wb, hb, comp_b, rows_b = b
    assert (w, h, comp) == (wb, hb, comp_b), f"dim mismatch {(w,h)} vs {(wb,hb)}"
    bx, by, bw, bh = box
    inside = 0
    outside = 0
    for y in range(h):
        ra = rows_a[y]
        rb = rows_b[y]
        if ra == rb:
            continue
        in_y = by <= y < by + bh
        for x in range(w):
            i = x * comp
            if ra[i:i + 3] != rb[i:i + 3]:
                if in_y and bx <= x < bx + bw:
                    inside += 1
                else:
                    outside += 1
    return inside, outside

def read_trace(name):
    with open(os.path.join(scratch, f"{name}.trace"), "r", encoding="utf-8", errors="replace") as f:
        return f.read()

failures = []
def check(cond, msg):
    if cond:
        print(f"  OK   {msg}")
    else:
        print(f"  FAIL {msg}")
        failures.append(msg)

# Trace checks
tr_on = read_trace("fp_on")
tr_off = read_trace("fp_hudoff")
tr_live = read_trace("fp_live")
tr_fpoff = read_trace("fp_off")
tr_dbg = read_trace("debug_cam")
tr_chase = read_trace("chase_cam")
tr_1080 = read_trace("res_1080")

def cround(value):
    # C++ std::round is half away from zero; Python's round() is half to even,
    # which would disagree at a 0.5 pixel such as client height 681 / 2.
    return int(math.floor(value + 0.5))

def window_rect(trace):
    m = re.search(r"window: created outer=(\d+)x(\d+) client=(\d+)x(\d+)", trace)
    return tuple(int(x) for x in m.groups()) if m else None

def expected_size(client_height):
    return max(16, cround(client_height * 32.0 / 480.0))

m_on = re.search(r"hud: crosshair active=1 primitives=(\d+) size=(\d+) center=(\d+),(\d+) box=(\d+),(\d+),(\d+),(\d+) client=(\d+)x(\d+)", tr_on)
check(m_on is not None, "fp_on trace has hud: crosshair active=1 (without --hud-live)")
box_720 = (615, 327, 35, 28)
cx_720, cy_720, size_720, cw_720, ch_720 = 632, 341, 45, 1264, 681
if m_on:
    prims, size_720, cx_720, cy_720, bx, by, bw, bh, cw_720, ch_720 = [int(x) for x in m_on.groups()]
    box_720 = (bx, by, bw, bh)
    win = window_rect(tr_on)
    want_size = expected_size(ch_720)
    # 2026-12-07 (T120 §17.3): the pin is the OUTER size; the CLIENT is no longer
    # the creation-time value. Since 68a74300 the D2D shell adds a 20px chrome band
    # after `window: created` is traced, so this run's created line says
    # client=1264x681 while the HUD pass -- and the captured frame -- are 681-20.
    # Comparing the created client against the HUD client therefore asserts a value
    # the product no longer keeps; it failed the same way on the base commit with the
    # §17.3 change stashed, so the drift is pre-existing and not the readout's.
    # What the gate needs is the pinned OUTER size plus a coherent frame: the bitmap
    # must be exactly the client rect the HUD published (asserted after read_bmp).
    check(win is not None and win[0] == 1280 and win[1] == 720
          and cw_720 <= win[2] and ch_720 <= win[3],
          f"fp_on window outer=1280x720 client={cw_720}x{ch_720} (trace says {win})")
    check(size_720 == want_size and cx_720 == cround(cw_720 * 0.5)
          and cy_720 == cround(ch_720 * 0.5),
          f"fp_on metrics size={size_720} (expect {want_size}) center={cx_720},{cy_720} client={cw_720}x{ch_720}")

check("hud: crosshair active=1" not in tr_off, "--hud-off has no crosshair active=1")
check("hud: crosshair active=1" in tr_live and "hud: live " in tr_live and "enabled=1" in tr_live,
      "--hud-live draws both crosshair and live HUD readout")
check("hud: crosshair active=1" not in tr_fpoff, "--first-person off has no crosshair active=1")
check("hud: crosshair active=1" not in tr_dbg, "--debug-camera has no crosshair active=1")
check("hud: crosshair active=1" not in tr_chase, "--chase-camera has no crosshair active=1")

m_1080 = re.search(r"hud: crosshair active=1 primitives=\d+ size=(\d+) center=(\d+),(\d+) box=(\d+),(\d+),(\d+),(\d+) client=(\d+)x(\d+)", tr_1080)
box_1080 = (925, 499, 54, 44)
cx1080, cy1080, s1080, cw_1080, ch_1080 = 952, 521, 69, 1904, 1041
if m_1080:
    s1080, cx1080, cy1080, bx, by, bw, bh, cw_1080, ch_1080 = [int(x) for x in m_1080.groups()]
    box_1080 = (bx, by, bw, bh)
    win = window_rect(tr_1080)
    want_size = expected_size(ch_1080)
    # Same pre-existing created-vs-drawn client delta as the 720p arm above.
    check(win is not None and win[0] == 1920 and win[1] == 1080
          and cw_1080 <= win[2] and ch_1080 <= win[3],
          f"1080p window outer=1920x1080 client={cw_1080}x{ch_1080} (trace says {win})")
    check(s1080 == want_size and cx1080 == cround(cw_1080 * 0.5)
          and cy1080 == cround(ch_1080 * 0.5),
          f"1080p metrics size={s1080} (expect {want_size}) center={cx1080},{cy1080} client={cw_1080}x{ch_1080}")
    check(s1080 > size_720,
          f"crosshair scales with resolution ({s1080}px at client height {ch_1080} > {size_720}px at {ch_720})")
else:
    check(False, "1080p trace has hud: crosshair active=1")

# Pixel checks
img_on = read_bmp(os.path.join(scratch, "fp_on.bmp"))
img_off = read_bmp(os.path.join(scratch, "fp_hudoff.bmp"))
img_live = read_bmp(os.path.join(scratch, "fp_live.bmp"))
check(img_on[0:2] == (cw_720, ch_720),
      f"fp_on frame is the HUD client rect {cw_720}x{ch_720} (bitmap {img_on[0]}x{img_on[1]})")

ins, out = diff_counts(img_on, img_off, box_720)
check(ins >= 80 and out == 0, f"fp_on vs fp_hudoff: insideDiff={ins} outsideDiff={out}")

is_white = lambda p: p[0] >= 250 and p[1] >= 250 and p[2] >= 250
is_black = lambda p: p[0] <= 10 and p[1] <= 10 and p[2] <= 10

# Probe offsets follow the measured sizePx (the client-derived size), not the
# requested outer window. [DA] arc radius ratio 0.34, half-angle 55 degrees,
# stroke = 2/32 of size, outline = floor(size/32), dot = 2/32 of size.
dot_w = max(2, cround(size_720 * 2.0 / 32.0))
outline_px = max(1, int(math.floor(size_720 / 32.0)))
arc_radius = cround(size_720 * 0.34)
dot_black_off = (dot_w - 1) // 2 + outline_px
arc_black_off = arc_radius + outline_px + 1
tip_dy = cround(arc_radius * math.sin(math.radians(55.0)))
tip_dx = cround(arc_radius * math.cos(math.radians(55.0)))

check(is_white(rgb(img_on, cx_720, cy_720)), f"center dot ({cx_720},{cy_720}) is white {rgb(img_on, cx_720, cy_720)}")
check(is_black(rgb(img_on, cx_720 - dot_black_off, cy_720))
      and is_black(rgb(img_on, cx_720 + dot_black_off, cy_720)),
      f"center dot has black outline horizontally (cx+-{dot_black_off})")
check(is_black(rgb(img_on, cx_720, cy_720 - dot_black_off))
      and is_black(rgb(img_on, cx_720, cy_720 + dot_black_off)),
      f"center dot has black outline vertically (cy+-{dot_black_off})")

# Arcs at midline (radius = size * 0.34 rounded)
check(is_white(rgb(img_on, cx_720 - arc_radius, cy_720))
      and is_white(rgb(img_on, cx_720 + arc_radius, cy_720)),
      f"left '(' and right ')' arc midlines are white at cx+-{arc_radius}")
check(is_black(rgb(img_on, cx_720 - arc_black_off, cy_720))
      and is_black(rgb(img_on, cx_720 + arc_black_off, cy_720)),
      f"left '(' and right ')' arc midlines have black outer outline (cx+-{arc_black_off})")

# Inward curvature: the top tip sits at cy - radius*sin(55) and cx +- radius*cos(55),
# while the midline distance (cx +- radius) is untouched at that row.
tip_y = cy_720 - tip_dy
check(rgb(img_on, cx_720 - tip_dx, tip_y) != rgb(img_off, cx_720 - tip_dx, tip_y)
      and rgb(img_on, cx_720 + tip_dx, tip_y) != rgb(img_off, cx_720 + tip_dx, tip_y),
      f"arcs curve inward at top tips (cx+-{tip_dx}, cy-{tip_dy} lit)")
check(rgb(img_on, cx_720 - arc_radius, tip_y) == rgb(img_off, cx_720 - arc_radius, tip_y)
      and rgb(img_on, cx_720 + arc_radius, tip_y) == rgb(img_off, cx_720 + arc_radius, tip_y),
      f"arcs curve away from straight vertical (cx+-{arc_radius}, cy-{tip_dy} untouched)")

# Coexistence with --hud-live
check(is_white(rgb(img_live, cx_720, cy_720))
      and is_white(rgb(img_live, cx_720 - arc_radius, cy_720))
      and is_white(rgb(img_live, cx_720 + arc_radius, cy_720)),
      "--hud-live keeps center dot and arcs")
hdr_ins, _ = diff_counts(img_live, img_off, (0, 20, cw_720, 68))
check(hdr_ins > 20, f"--hud-live header text also rendered (headerDiff={hdr_ins})")

# Suppression controls
for label, a_name, b_name, box in [
    ("--first-person off", "fp_off", "fp_off_hudoff", box_720),
    ("--debug-camera", "debug_cam", "debug_cam_hudoff", box_720),
    ("--chase-camera", "chase_cam", "chase_cam_hudoff", box_720),
]:
    ia = read_bmp(os.path.join(scratch, f"{a_name}.bmp"))
    ib = read_bmp(os.path.join(scratch, f"{b_name}.bmp"))
    c_in, c_out = diff_counts(ia, ib, box)
    check(c_in == 0 and c_out == 0, f"{label} vs --hud-off identical (in={c_in} out={c_out})")

# 1080p scaling
img_1080 = read_bmp(os.path.join(scratch, "res_1080.bmp"))
img_1080_off = read_bmp(os.path.join(scratch, "res_1080_hudoff.bmp"))
check(img_1080[0:2] == (cw_1080, ch_1080),
      f"1080p frame is the HUD client rect {cw_1080}x{ch_1080} (bitmap {img_1080[0]}x{img_1080[1]})")
ins_1080, out_1080 = diff_counts(img_1080, img_1080_off, box_1080)
check(ins_1080 >= 150 and out_1080 == 0, f"1080p vs --hud-off: insideDiff={ins_1080} outsideDiff={out_1080}")
check(is_white(rgb(img_1080, cx1080, cy1080)),
      f"1080p center ({cx1080},{cy1080}) is white {rgb(img_1080, cx1080, cy1080)}")

if failures:
    sys.exit(1)
PYEOF
}

if ! verify_captures; then
  fail=1
fi

if [ "$MUTATION" -eq 1 ] && [ "$fail" -eq 0 ]; then
  echo "=== 4. --mutation negative control (drop center dot) ==="
  SRC="$ROOT/native/src/crosshair_overlay.cpp"
  BAK="$SCRATCH/crosshair_overlay.cpp.bak"
  gl_backup "$SRC" "$BAK" || { echo "FATAL: backup failed" >&2; exit 2; }
  restore_mut() { gl_restore "$SRC" "$BAK"; }
  trap restore_mut EXIT

  "$PY" - "$SRC" <<'PYMUT'
import sys
p = sys.argv[1]
txt = open(p, "r", encoding="utf-8").read()
needle = "  // Center dot.\n  fills.push_back(RectBox{"
assert needle in txt, "needle missing"
txt = txt.replace(needle, "  // MUTATION: center dot dropped\n  if (dotW < 0.0f) fills.push_back(RectBox{", 1)
open(p, "w", encoding="utf-8", newline="\n").write(txt)
PYMUT
  if ! bash "$ROOT/build-target.sh" tf2_demo_native > "$SCRATCH/mut-build.log" 2>&1; then
    say_fail "mutation build failed"
  else
    capture_at_tick fp_on "$TICK" || true
    if verify_captures > "$SCRATCH/mut-verify.log" 2>&1; then
      say_fail "mutation did NOT fail pixel verification"
    else
      say_ok "mutation caught by gate (dot drop went red)"
    fi
  fi
  gl_restore "$SRC" "$BAK" || say_fail "restore failed"
  trap - EXIT
  iso_chain_exit "$ISO_DIR"
  bash "$ROOT/build-target.sh" tf2_demo_native > "$SCRATCH/restore-build.log" 2>&1 || say_fail "restore rebuild failed"
fi

if [ "$fail" -eq 0 ]; then
  echo "CROSSHAIR-CHECK=PASS"
  exit 0
fi
echo "CROSSHAIR-CHECK=FAIL"
exit 1
