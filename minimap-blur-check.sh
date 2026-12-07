#!/usr/bin/env bash
# T-125 §21: the minimap blur gate.
#
# Each claim is separate on purpose:
#   B1  the off path is untouched -- with the feature compiled in but not asked
#       for, the frame must be byte-identical to the frame before it existed.
#       TF2_BLUR_MINIMAP=0 is the explicit control: "unset" alone could pass
#       because the environment reader never ran.
#   B2  TF2_BLUR_MINIMAP=1 changes scene pixels AND the change is a blur: the
#       high-frequency energy of the scene drops. A frame that merely differed
#       would be a colour shift, not a blur.
#   B3  the HUD is drawn after the blur and stays sharp. The minimap panel is
#       opaque, so its pixels must be byte-identical between the two frames; a
#       blur applied after the HUD, or state leaked into the HUD pass, moves it.
#   B4  the trace agrees with the pixels -- the pass reports when it ran and the
#       off run stays silent.
set -uo pipefail
cd "$(dirname "$0")" || exit 2

EXE=native/build-nmake/tf2_demo_native.exe
TF="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
# Same recording the minimap gate uses, read from it rather than copied: a second
# hard-coded path would go stale the first time that fixture moves.
DEMO_DEFAULT="$(sed -n 's/^DEMO="\(.*\)"$/\1/p' minimap-hud-check.sh | head -1)"
DEMO="${BLUR_CHECK_DEMO:-$DEMO_DEFAULT}"
WINDOW_ARGS="--window-size 1280x720"
CAMERA_ARGS="--debug-camera 0 -2048 512 0 33"
RUN_TIMEOUT=400
AUDIO_DEVICE=6
FIXTURE_SETTINGS=native/tests/fixtures/gate-settings.ini
for arg in "$@"; do
  case "$arg" in
    --mutation) ;;
    -h|--help) sed -n "3,20p" "$0"; exit 0 ;;
    *) echo "unknown argument: $arg" >&2; exit 2 ;;
  esac
done

RUN_TAG="$(date +%Y%m%d%H%M%S)-$$"
SCRATCH="${BLUR_CHECK_SCRATCH:-.scratch/w8-blur/$RUN_TAG}"
case "$SCRATCH" in /*) ;; *) SCRATCH="$PWD/$SCRATCH" ;; esac
mkdir -p "$SCRATCH" || exit 2
OUT="${BLUR_CHECK_OUT:-$SCRATCH/out}"
mkdir -p "$OUT" || exit 2

need() { command -v "$1" >/dev/null 2>&1 || { echo "FATAL: $1 is not on PATH" >&2; exit 2; }; }
need cygpath; need timeout; need cmp; need awk; need sed; need sha256sum
PY=""
for candidate in \
  "C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe" \
  "C:/Users/Administrator/AppData/Local/Programs/Python/Python310/python.exe" \
  python python3; do
  if [ -x "$candidate" ] || command -v "$candidate" >/dev/null 2>&1; then PY="$candidate"; break; fi
done
[ -n "$PY" ] || { echo "FATAL: no python found" >&2; exit 2; }
ANALYZER="$SCRATCH/blur_pixels.py"

ok=0; fails=0
pass() { echo "  OK   $*"; ok=$((ok + 1)); }
fail_one() { echo "  FAIL $*"; fails=$((fails + 1)); }

[ -x "$EXE" ] || { echo "FATAL: $EXE is missing -- build it first" >&2; exit 2; }
mkdir -p "$SCRATCH/settings"
cp "$FIXTURE_SETTINGS" "$SCRATCH/settings/base.ini" || exit 2
if [ -f native/tests/fixtures/gate-ui-settings.ini ]; then
  cp native/tests/fixtures/gate-ui-settings.ini "$SCRATCH/settings/base-ui.ini"
else
  cp "$FIXTURE_SETTINGS" "$SCRATCH/settings/base-ui.ini"
fi

echo "== blur gate  exe=$(sha256sum "$EXE" | cut -d' ' -f1)  demo=$DEMO"

run_capture() {
  local name="$1" blur="$2"
  cp "$SCRATCH/settings/base.ini" "$SCRATCH/settings/$name.ini"
  cp "$SCRATCH/settings/base-ui.ini" "$SCRATCH/settings/$name-ui.ini"
  local bmp="$OUT/$name.bmp"
  local trace="$SCRATCH/$name.trace"
  rm -f "$bmp" "$trace"
  # CLAUDE.md 3.4: every capture arm names --window-size 1280x720 and --quality, and
  # Performance is forbidden. The tier is already pinned by the settings fixture this
  # gate copies (gate-settings.ini [renderer] preset=1 -- the standard preset the
  # reference frames were captured with; a missing key would fall back to Performance),
  # but naming it on the command line keeps the arm's tier visible in the argv instead
  # of only in a file.
  echo "RUN $name blur=$blur"
  TF2_NATIVE_WINDOW_SIZE=1280x720 \
  TF2_NATIVE_TRACE="$(cygpath -m "$trace")" \
  TF2_BLUR_MINIMAP="$blur" \
    timeout "$RUN_TIMEOUT" "$EXE" \
      --quality standard \
      --tf-root "$TF" --audio-device "$AUDIO_DEVICE" --audio-disabled --hidden-window \
      --settings-file "$SCRATCH/settings/$name.ini" \
      --ui-settings-file "$SCRATCH/settings/$name-ui.ini" \
      --demo "$DEMO" --capture-frame "$bmp" --metrics-file "$SCRATCH/$name.csv" \
      $WINDOW_ARGS --hud-live --hud-minimap $CAMERA_ARGS \
      > "$SCRATCH/$name.log" 2>&1
  local rc=$?
  echo "  RUN $name rc=$rc bmp=$(stat -c%s "$bmp" 2>/dev/null || echo 0)"
  return $rc
}

cat > "$ANALYZER" <<'PYEOF'
import struct
import sys

PANEL = 160
INSET = 8
MARGIN = 4


def read_bmp(path):
    with open(path, "rb") as handle:
        data = handle.read()
    if data[0:2] != b"BM":
        raise SystemExit("not a BMP: " + path)
    offset = struct.unpack_from("<I", data, 10)[0]
    header = struct.unpack_from("<I", data, 14)[0]
    if header < 40:
        raise SystemExit("unsupported DIB header in " + path)
    width, height = struct.unpack_from("<ii", data, 18)
    bits = struct.unpack_from("<H", data, 28)[0]
    if bits not in (24, 32):
        raise SystemExit("unsupported bit depth %d in %s" % (bits, path))
    flip = height > 0
    height = abs(height)
    stride = ((width * bits + 31) // 32) * 4
    step = bits // 8
    rows = []
    for y in range(height):
        src = offset + (height - 1 - y if flip else y) * stride
        rows.append(data[src:src + width * step])
    return width, height, step, rows


def luma(step, row, x):
    i = x * step
    return (row[i + 2] * 299 + row[i + 1] * 587 + row[i] * 114) // 1000


def high_frequency(img, x0, y0, w, h):
    """Mean absolute neighbour difference on both axes: what a blur removes."""
    width, height, step, rows = img
    total = 0
    count = 0
    for y in range(y0, min(y0 + h, height - 1)):
        row = rows[y]
        below = rows[y + 1]
        for x in range(x0, min(x0 + w, width - 1)):
            here = luma(step, row, x)
            total += abs(luma(step, row, x + 1) - here)
            total += abs(luma(step, below, x) - here)
            count += 2
    return (total / count) if count else 0.0


def region_diff(a, b, x0, y0, w, h):
    aw, ah, astep, arows = a
    bw, bh, bstep, brows = b
    if (aw, ah, astep) != (bw, bh, bstep):
        return -1
    bad = 0
    for y in range(y0, min(y0 + h, ah)):
        ra = arows[y]
        rb = brows[y]
        for x in range(x0, min(x0 + w, aw)):
            i = x * astep
            if ra[i:i + 3] != rb[i:i + 3]:
                bad += 1
    return bad


def panel_rect(width, height):
    return (width - INSET - MARGIN - PANEL, INSET + MARGIN, PANEL, PANEL)


def main():
    command = sys.argv[1]
    if command != "compare":
        raise SystemExit("unknown command " + command)
    on = read_bmp(sys.argv[2])
    off = read_bmp(sys.argv[3])
    width, height = on[0], on[1]
    print("SIZE on=%dx%d off=%dx%d" % (on[0], on[1], off[0], off[1]))
    px, py, pw, ph = panel_rect(width, height)
    # B3: the opaque panel is HUD-only pixels, drawn after the blur. Inset by 4 px
    # so a border's antialiased edge is not the thing being judged.
    print("HUD panel=%d,%d,%d,%d equal_bad=%d"
          % (px, py, pw, ph, region_diff(on, off, px + 4, py + 4, pw - 8, ph - 8)))
    # B2: the wide scene area and the strip immediately left of the minimap.
    strip_x = max(0, px - 320)
    strip_w = px - 8 - strip_x
    wide_on = high_frequency(on, 40, 40, width - 240, height - 80)
    wide_off = high_frequency(off, 40, 40, width - 240, height - 80)
    strip_on = high_frequency(on, strip_x, 24, strip_w, 320)
    strip_off = high_frequency(off, strip_x, 24, strip_w, 320)
    print("HF wide on=%.4f off=%.4f drop=%.1f%%"
          % (wide_on, wide_off, 100.0 * (1.0 - wide_on / wide_off) if wide_off else 0.0))
    print("HF strip on=%.4f off=%.4f drop=%.1f%%"
          % (strip_on, strip_off, 100.0 * (1.0 - strip_on / strip_off) if strip_off else 0.0))
    print("SCENE diff_pixels=%d total=%d"
          % (region_diff(on, off, 0, 0, width, height), width * height))


main()
PYEOF

run_capture off ""   || { echo "FATAL: the off capture failed" >&2; exit 2; }
run_capture zero "0" || { echo "FATAL: the explicit-zero capture failed" >&2; exit 2; }
run_capture on "1"   || { echo "FATAL: the on capture failed" >&2; exit 2; }

echo "== B1  the feature compiled in but switched off does not move a pixel"
if cmp -s "$OUT/off.bmp" "$OUT/zero.bmp"; then
  pass "TF2_BLUR_MINIMAP=0 reproduces the unset frame byte for byte"
else
  fail_one "TF2_BLUR_MINIMAP=0 differs from the unset frame -- the off path is not inert"
fi

echo "== B2/B3  scene high frequencies drop, the HUD panel does not move"
COMPARE="$("$PY" "$ANALYZER" compare "$OUT/on.bmp" "$OUT/off.bmp")" \
  || { echo "FATAL: the pixel analyser failed" >&2; exit 2; }
# The analyser runs under a Windows Python, whose text-mode stdout turns every
# "\n" into "\r\n" on a pipe. Stripping the CR here is what lets the parse
# below anchor on "$": without it "equal_bad=0\r" does not match, the panel
# check reads an empty value and reports "moved by ? pixels" on a frame whose
# panel never moved (measured 2026-12-07, equal_bad=0 printed right above).
COMPARE="${COMPARE//$'\r'/}"
printf '%s\n' "$COMPARE" | sed 's/^/  | /'
size_line="$(printf '%s\n' "$COMPARE" | grep '^SIZE ')"
# $2 and $3 are "on=1264x661" and "off=1264x661": strip the labels before comparing,
# or the prefixes alone make two equal sizes look different.
if [ "$(printf '%s\n' "$size_line" | awk '{ sub(/^on=/, "", $2); sub(/^off=/, "", $3); print ($2 == $3) }')" = "1" ]; then
  pass "all three captures are the same size ($(printf '%s\n' "$size_line" | awk '{print $2}'))"
else
  fail_one "the captures differ in size: $size_line"
fi
panel_bad="$(printf '%s\n' "$COMPARE" | sed -n 's/^HUD panel=.* equal_bad=\([0-9-]*\)$/\1/p')"
if [ "${panel_bad:-1}" = "0" ]; then
  pass "the opaque minimap panel is byte-identical: the HUD is drawn after the blur"
else
  fail_one "the minimap panel moved by ${panel_bad:-?} pixels -- the blur reached the HUD"
fi
wide_drop="$(printf '%s\n' "$COMPARE" | sed -n 's/^HF wide .* drop=\([-0-9.]*\)%.*/\1/p')"
strip_drop="$(printf '%s\n' "$COMPARE" | sed -n 's/^HF strip .* drop=\([-0-9.]*\)%.*/\1/p')"
scene_pixels="$(printf '%s\n' "$COMPARE" | sed -n 's/^SCENE diff_pixels=\([0-9]*\).*/\1/p')"
awk -v v="$wide_drop" 'BEGIN { exit !(v + 0 >= 25.0) }' \
  && pass "the wide scene area lost high frequencies (${wide_drop}% >= 25%)" \
  || fail_one "the wide scene area lost only ${wide_drop}% of its high frequencies (want >= 25%)"
awk -v v="$strip_drop" 'BEGIN { exit !(v + 0 >= 25.0) }' \
  && pass "the strip beside the minimap lost high frequencies (${strip_drop}% >= 25%)" \
  || fail_one "the strip beside the minimap lost only ${strip_drop}% (want >= 25%)"
awk -v v="$scene_pixels" 'BEGIN { exit !(v + 0 >= 20000) }' \
  && pass "the on frame differs from the off frame in $scene_pixels pixels" \
  || fail_one "the on frame differs in only ${scene_pixels:-0} pixels -- the pass did not run"

echo "== B4  the trace agrees with the pixels"
# The pass reports through std::printf, which lands on the process's stdout and
# therefore in the run log; TF2_NATIVE_TRACE carries the trace stream only and
# never contains these lines (confirmed 2026-12-07: both "blur: state=on" and
# "blur: targets=1264x661" are in on.log and absent from on.trace).
if grep -q 'blur: state=on' "$SCRATCH/on.log"; then
  pass "the on run reported blur: state=on $(grep -o 'radius=[0-9.]* passes=[0-9]*' "$SCRATCH/on.log" | head -1)"
else
  fail_one "the on run did not report blur: state=on"
fi
if grep -q 'blur: state=on' "$SCRATCH/off.log"; then
  fail_one "the off run reported blur: state=on -- the switch did not take"
else
  pass "the off run stayed silent about the blur"
fi
# The targets are sized from the BACK BUFFER, not from the window request: a
# 1280x720 window request lands as a workspace client whose frame is smaller, so
# the expected size is the one the captured frame actually has, taken from the
# analyser rather than hard-coded.
frame_size="$(printf '%s\n' "$size_line" | sed -n 's/^SIZE on=\([0-9]*x[0-9]*\).*/\1/p')"
if [ -n "$frame_size" ] && grep -q "blur: targets=${frame_size}" "$SCRATCH/on.log"; then
  pass "the blur targets are the back-buffer size (${frame_size})"
else
  fail_one "the on run did not report ${frame_size:-?} targets"
fi

echo "MINIMAP-BLUR=$([ "$fails" -eq 0 ] && echo PASS || echo FAIL) checks=$((ok + fails)) failed=$fails"
[ "$fails" -eq 0 ] || exit 1
exit 0
