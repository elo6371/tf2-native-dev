#!/usr/bin/env bash
# tools/frame-validity-gate.sh -- the shared "is this frame worth judging" rule.
#
# WHY THIS EXISTS
#   D-42 says a frame with colors=1 is a BLANK FRAME: it is INVALID, never PASS
#   and never FAIL. r1b-ray-parity-check.sh:602-616 carries that rule inline for
#   its own frame arm. LT-3 (diffuse warp) writes two frames per run and every
#   later axis will write more, so the rule lives here once and each axis calls
#   it instead of re-deriving it -- the docs/GATE-FIXES lesson, where the same
#   defect was fixed in one gate and never in its siblings.
#
# WHAT IT PINS (readings, not vibes)
#   colors     distinct RGB triples in the bitmap. <= 2 is INVALID (D-42).
#   top_frac   share of the frame covered by its single most common RGB triple.
#              > 0.95 is INVALID: one colour over almost everything is a blank
#              block even when the distinct count is above 2 (L13 hardening).
#   geometry   the bitmap's own width/height, printed, and asserted against
#              --expect when it is given, so "1280x720 was asked for" is checked
#              in the pixels and not only in the trace.
#   FAIL-CLOSED (D-83)
#              no Pillow, unreadable file, missing file: INVALID. A guard that
#              cannot run must not look like a pass.
#
# Usage: bash tools/frame-validity-gate.sh [options] <frame.bmp> [more.bmp ...]
#   --expect WxH        assert this geometry on every frame
#   --label NAME        print NAME as the frame's name (default: basename)
#   --json              emit one JSON object summarising the verdicts
#   --selftest          prove the gate can go red: synthesise a one-colour BMP
#                       (must be INVALID) and a two-colour gradient (must be
#                       VALID), then exit 0 only if both came out that way
#   PYTHON=...          interpreter (default: python, then py -3)
#
# Exit:  0 VALID, 1 INVALID (at least one frame unjudgeable), 2 BLOCKED (no
#        frames named, or a frame named does not exist), 4 the gate's own
#        selftest did not reproduce.
#
# DISCIPLINE
#   D-60 every input is made absolute before use, so the gate can be run from
#        any cwd (lockrun.sh cds to its own parent).
#   D-61 MSYS converts argv paths but not env paths: cygpath -m on the way in.
set -uo pipefail
export LC_ALL=C

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"

EXPECT=""
LABEL=""
JSON=0
SELFTEST=0
FRAMES=()

while [ "$#" -gt 0 ]; do
  case "$1" in
    --expect)   EXPECT="${2:-}"; shift 2 ;;
    --label)    LABEL="${2:-}"; shift 2 ;;
    --json)     JSON=1; shift ;;
    --selftest) SELFTEST=1; shift ;;
    -h|--help)  sed -n '2,45p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
    --)         shift; while [ "$#" -gt 0 ]; do FRAMES+=("$1"); shift; done ;;
    -*)         echo "frame-validity-gate: unknown option $1" >&2; exit 2 ;;
    *)          FRAMES+=("$1"); shift ;;
  esac
done

win() {
  case "$1" in
    [A-Za-z]:/*) printf '%s\n' "$1" ;;
    /*)          cygpath -m "$1" 2>/dev/null || printf '%s\n' "$1" ;;
    *)           cygpath -m "$(cd -- "$(dirname -- "$1")" && pwd -P)/$(basename -- "$1")" 2>/dev/null \
                   || printf '%s\n' "$1" ;;
  esac
}

PY="${PYTHON:-}"
if [ -z "$PY" ]; then
  if command -v python >/dev/null 2>&1; then PY=python
  elif command -v py >/dev/null 2>&1; then PY="py -3"
  else PY=""; fi
fi

# The measurement, in one place, used by both the real run and the selftest.
measure() {
  "$PY" - "$(win "$1")" <<'PYEOF'
import sys
try:
    from PIL import Image
except Exception as exc:
    print("GUARD=PIL-UNAVAILABLE %s" % exc)
    sys.exit(4)
try:
    im = Image.open(sys.argv[1]).convert("RGB")
except Exception as exc:
    print("GUARD=UNREADABLE %s" % exc)
    sys.exit(5)
w, h = im.size
hist = im.getcolors(maxcolors=1 << 24)
if hist is None:
    print("width=%d height=%d colors=%d mean=0.00 top_frac=1.0000" % (w, h, 1 << 24))
    sys.exit(0)
colors = len(hist)
total = sum(count for count, _ in hist)
biggest = max(count for count, _ in hist)
mean = sum(count * (px[0] + px[1] + px[2]) / 3.0 for count, px in hist) / total if total else 0.0
print("width=%d height=%d colors=%d mean=%.2f top_frac=%.4f"
      % (w, h, colors, mean, (biggest / total) if total else 0.0))
PYEOF
}

field() {
  local out="$1" key="$2"
  printf '%s\n' "$out" | tr ' ' '\n' | sed -n "s/^${key}=//p" | head -n 1
}

# judge <path> <label> -> 0 VALID, 1 INVALID. Prints the reading and the verdict.
judge() {
  local path="$1" label="$2" out rc colors topf w h
  if [ ! -f "$path" ]; then
    echo "FRAME label=$label path=$path VERDICT=INVALID reason=no-frame"
    echo "  FAIL no frame at $path -> INVALID (D-42)"
    JUDGE_NOTES+="${JUDGE_NOTES:+;}$label:no-frame"
    return 1
  fi
  if [ -z "$PY" ]; then
    echo "FRAME label=$label path=$path VERDICT=INVALID reason=no-interpreter"
    echo "  FAIL no python found, the pixel guard cannot run -> INVALID (D-83)"
    JUDGE_NOTES+="${JUDGE_NOTES:+;}$label:no-interpreter"
    return 1
  fi
  out="$(measure "$path" 2>&1)"
  rc=$?
  case "$out" in
    GUARD=*)
      echo "FRAME label=$label path=$path VERDICT=INVALID reason=guard"
      echo "  FAIL pixel guard could not run ($out) -> INVALID (D-83)"
      JUDGE_NOTES+="${JUDGE_NOTES:+;}$label:guard"
      return 1
      ;;
  esac
  w="$(field "$out" width)"
  h="$(field "$out" height)"
  colors="$(field "$out" colors)"
  topf="$(field "$out" top_frac)"
  echo "FRAME label=$label path=$path width=${w:-?} height=${h:-?} colors=${colors:-?} mean=$(field "$out" mean) top_frac=${topf:-?}"
  local local_bad=0
  if [ -n "$EXPECT" ] && [ "${w}x${h}" != "$EXPECT" ]; then
    echo "  FAIL geometry ${w}x${h} != $EXPECT -> INVALID"
    local_bad=1
  fi
  if [ "${colors:-0}" -gt 2 ] 2>/dev/null; then
    :
  else
    echo "  FAIL colors = ${colors:-none} (<= 2): BLANK FRAME -> INVALID (D-42)"
    local_bad=1
  fi
  if [ -n "${topf:-}" ] && awk "BEGIN{exit !(${topf} > 0.95)}"; then
    echo "  FAIL top_frac = $topf (> 0.95): blank block -> INVALID (D-42)"
    local_bad=1
  fi
  if [ "$local_bad" -eq 0 ]; then
    echo "  ok colors = ${colors} (> 2), top_frac = ${topf} (<= 0.95)"
    echo "FRAME label=$label path=$path VERDICT=VALID colors=$colors top_frac=$topf"
    JUDGE_NOTES+="${JUDGE_NOTES:+;}$label:valid:colors=$colors"
    return 0
  fi
  echo "FRAME label=$label path=$path VERDICT=INVALID reason=blank"
  JUDGE_NOTES+="${JUDGE_NOTES:+;}$label:invalid:colors=${colors:-?}"
  return 1
}

JUDGE_NOTES=""

if [ "$SELFTEST" -eq 1 ]; then
  # Three synthetic frames. The gate's claim is "colors<=2 is INVALID", so a gate
  # that cannot call a one-colour bitmap INVALID is not a gate. But a one-colour
  # frame has top_frac=1.0 and is therefore ALREADY INVALID by the blank-block
  # rule, so it cannot tell the two rules apart: measured 2026-11-30, lowering
  # the colors threshold from 2 to 0 left the selftest green. The two-tone frame
  # (colors=2, each half at top_frac=0.5) is what isolates the colors rule, and
  # it is the fixture the LT-4 M4 mutation needs in order to be killable.
  # All shapes are written here rather than checked in, so the selftest never
  # depends on an artifact that could drift.
  if [ -z "$PY" ]; then
    echo "SELFTEST=BLOCKED no python" >&2
    exit 4
  fi
  TMPD="$(mktemp -d)" || exit 4
  trap 'rm -rf "$TMPD"' EXIT
  "$PY" - "$(win "$TMPD")" <<'PYEOF'
import os, sys
def write_bmp(path, rows):
    h = len(rows); w = len(rows[0])
    stride = (w * 3 + 3) & ~3
    pixels = bytearray()
    for y in range(h - 1, -1, -1):
        row = bytearray()
        for r, g, b in rows[y]:
            row += bytes((b, g, r))
        row += b"\x00" * (stride - len(row))
        pixels += row
    size = 54 + len(pixels)
    hdr = bytearray(b"BM")
    hdr += size.to_bytes(4, "little") + (0).to_bytes(4, "little") + (54).to_bytes(4, "little")
    hdr += (40).to_bytes(4, "little") + w.to_bytes(4, "little") + h.to_bytes(4, "little")
    hdr += (1).to_bytes(2, "little") + (24).to_bytes(2, "little")
    hdr += (0).to_bytes(4, "little") + len(pixels).to_bytes(4, "little")
    hdr += (2835).to_bytes(4, "little") + (2835).to_bytes(4, "little")
    hdr += (0).to_bytes(4, "little") + (0).to_bytes(4, "little")
    with open(path, "wb") as fh:
        fh.write(bytes(hdr) + bytes(pixels))

d = sys.argv[1]
flat = [[(24, 24, 24)] * 32 for _ in range(16)]
write_bmp(os.path.join(d, "blank.bmp"), flat)
grad = [[(x * 8 % 256, (x * 5 + y * 3) % 256, 200) for x in range(32)] for y in range(16)]
write_bmp(os.path.join(d, "gradient.bmp"), grad)
twotone = [[((24, 24, 24) if x < 16 else (200, 60, 40)) for x in range(32)] for y in range(16)]
write_bmp(os.path.join(d, "twotone.bmp"), twotone)
PYEOF
  if [ $? -ne 0 ]; then echo "SELFTEST=BLOCKED could not synthesise frames" >&2; exit 4; fi
  ST_FAIL=0
  out_blank="$(judge "$TMPD/blank.bmp" selftest-blank)"; rc_blank=$?
  echo "$out_blank"
  out_grad="$(judge "$TMPD/gradient.bmp" selftest-gradient)"; rc_grad=$?
  echo "$out_grad"
  out_two="$(judge "$TMPD/twotone.bmp" selftest-twotone)"; rc_two=$?
  echo "$out_two"
  [ "$rc_blank" -eq 1 ] || { echo "  SELFTEST-FAIL a one-colour frame came out VALID"; ST_FAIL=1; }
  [ "$rc_two" -eq 1 ] || { echo "  SELFTEST-FAIL a two-colour frame came out VALID (the colors rule is not doing the work)"; ST_FAIL=1; }
  [ "$rc_grad" -eq 0 ] || { echo "  SELFTEST-FAIL a gradient frame came out INVALID"; ST_FAIL=1; }
  JUDGE_NOTES=""
  if [ "$ST_FAIL" -eq 0 ]; then
    echo "SELFTEST=OK one-colour INVALID, two-colour INVALID, gradient VALID"
    exit 0
  fi
  echo "SELFTEST=FAIL"
  exit 4
fi

if [ "${#FRAMES[@]}" -eq 0 ]; then
  echo "frame-validity-gate: no frames named" >&2
  exit 2
fi

INVALID=0
VALID=0
for f in "${FRAMES[@]}"; do
  if [ -n "$LABEL" ]; then nm="$LABEL"; else nm="$(basename -- "$f")"; fi
  if judge "$f" "$nm"; then VALID=$((VALID + 1)); else INVALID=$((INVALID + 1)); fi
done

if [ "$JSON" -eq 1 ]; then
  echo "{\"valid\": $VALID, \"invalid\": $INVALID, \"frames\": \"${JUDGE_NOTES}\"}"
fi
echo "FRAMES_VALID=$VALID FRAMES_INVALID=$INVALID"
if [ "$INVALID" -ne 0 ]; then
  echo "GATE=INVALID frame-validity (D-42): a frame is not judgeable"
  exit 1
fi
echo "GATE=VALID all frames judgeable"
exit 0
