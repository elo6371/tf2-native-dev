#!/usr/bin/env bash
# r1b-ray-parity-check.sh -- R1-b acceptance: 1000 (+/-6 hull) rays against [DA],
# and the bevel-off mutation that has to go red.
#
# WHY THIS EXISTS
#   R1-b shipped the collision world (native/src/collision_world.cpp, a port of
#   [S] engine/cmodel.cpp:1211-1375 CM_ClipBoxToBrush and
#   [S] engine/cmodel.cpp:1925-2029 CM_RecursiveHullCheckImpl), a probe, unit tests
#   and native/tools/r1b_parity_verify.py. The acceptance claim was produced by
#   .scratch/a1d/r1b-product/run-final.sh -- a scratch script that is not on the
#   branch and that copies its harness out of the t117-merge worktree. This gate is
#   the branch-reproducible form: it regenerates the corpus, drives the committed
#   verifier over it, and reads the numbers back as assertions.
#
# WHAT IT PINS (readings, not vibes)
#   corpus   1000 rays, half extent 6 (a 13x13x13 box -- the +/-6 the HLTV chase
#            camera sweeps at [S] game/client/hltvcamera.cpp:221), MASK_SOLID
#            0x0200400B. Deterministic LCG seed 0x5EED1234; the ray file sha256 is
#            the first assertion, because a drifted corpus makes every number below
#            meaningless.
#   hits     class_mismatch=0. A ray that hits in ours and misses in [DA] (or the
#            reverse) is a different ANSWER, not a rounding difference, and the
#            1e-3 tolerance must not be allowed to hide it.
#   values   |fraction_ours - fraction_da| <= 1e-3 against [DA] bsp_hull_dump, which
#            pins [DA] src/util/bsp/trace.rs:353 BspCollisionData::trace_hull
#            (contents/mask test at :385). Two tiers, because the two
#            implementations disagree BY DESIGN on 5 startsolid=1 snakewater rows
#            (native/docs/R1B-PRODUCT-VERIFICATION-20261127.md 4.4):
#              sunshine     strict 1000/1000
#              snakewater   ss=0 (905 rows) strict; ss=1 (95 rows) flags exact
#            The gate asserts THAT shape. It does not claim snakewater is strictly
#            identical -- that claim was never true and the doc says so.
#   mutation --ignore-bevels must move the detector to verdict=FAIL / rc=1 on
#            snakewater (1000 rays) AND on the sunshine control ray
#            (-2532.0 8376.0 105.0 -> -2532.0 8376.0 134.0, brush 757 / bevel side 4).
#            A mutation that stays green means the comparison is blind, so it FAILS
#            this gate -- it is not "no change, PASS".
#   red paths  three more ways the same detector has to go red, all on the same 1000
#            rays and in the same assertion set (no second script, no second corpus):
#              (a) tolerance  one row fraction moved +5e-3 must be FAIL at tol=1e-3
#                  and PASS at tol=1e-2 -- so the 1e-3 reading is provably the
#                  boundary, not an artefact of whatever happened to be compared;
#              (b) one line     exactly one row (ray=999) rewritten must give
#                  over_tol=1 with common=1000/1000: a single wrong value cannot
#                  hide behind the corpus;
#              (c) corpus swapped  the SAME 1000-ray sweep is re-run through the
#                  probe with every ray translated +16384 in x, and MUST diverge on
#                  >=100 rows. That is what a drifted corpus looks like from the
#                  detector side -- it is the corpus assertion of section 1 seen
#                  from the other end instead of trusted.
#   D-42     any frame this gate writes: client geometry 1264x681 asserted from the
#            product trace AND from the bmp itself, and colors=1 / top_frac>0.95 is
#            INVALID -- never PASS, never FAIL, never pinned.
#
# DISCIPLINE THIS FILE OBEYS
#   D-60  every input is made absolute before use. Run it through lockrun with THIS
#         file absolute path:
#             bash /d/TF2_Native_Worktrees/t108-anim/r1b-ray-parity-check.sh
#         because proven/tools/lockrun.sh:6 cd to its own parent, and a relative
#         gate name then resolves in the wrong tree (FATAL: missing input).
#   D-61  MSYS converts argv paths but NOT env paths. TF2_NATIVE_TRACE goes through
#         cygpath -m here, or the product opens D:\d\... and silently writes nothing.
#   D-42/D-83  the pixel guard is FAIL-CLOSED: no Pillow is INVALID, not skipped
#         (the D-83 lesson: a guard that quietly continued is worse than no guard).
#
# Usage: bash <abs-path>/r1b-ray-parity-check.sh [--no-frame-arm]
#   --no-frame-arm   skips section 3 only: no product launch, no frame, no pixel
#        reading. The ray/mutation/red-path readings are unchanged, so this is the
#        short form for a tight lock window. Budget: ~120 s estimated of the ~10 min
#        full run (3 x 1000-ray probe sweeps + 2 [DA] dumps + 1 swapped-corpus
#        sweep + 4 detector runs; the frame arm is what costs minutes). The gate
#        prints elapsed=<n>s at the end, so the next run replaces the estimate with
#        a measurement instead of inheriting a guess.
#   env overrides (all optional; paths absolute or relative to this tree):
#     R1B_PROBE    collision_world_probe.exe   (default: the in-tree build output
#                  native/build-final/, then native/build-nmake/, then the 2026-11-27
#                  tree-external capture .scratch/a1d/r1b-product/). A probe that
#                  resolves outside native/ prints "WARN: ... (非树内产物)" and the
#                  run then speaks for that artifact, not for this tree.
#     R1B_DA       [DA] bsp_hull_dump.exe      (default /d/tmp-analyser/.../release/)
#     R1B_VERIFY   native/tools/r1b_parity_verify.py
#     R1B_PRODUCT  native/build-nmake/tf2_demo_native.exe   (frame arm only)
#     R1B_DEMO     the pinned snakewater STV   (frame arm only)
#     R1B_TF_ROOT  Team Fortress 2/tf          (frame arm only)
#     R1B_OUT      output dir (default .scratch/r1b-ray-parity, gitignored)
#     R1B_FRAME_ARM=0 skips the D-42 frame arm (same as --no-frame-arm)
#     R1B_PRODUCT_HARNESS  optional product_harness.exe (exact 1000/1000 vs probe)
# Exit:  0 PASS, 1 FAIL, 2 BLOCKED (required input missing), 3 INVALID (a frame this
#        gate wrote could not be judged).
set -uo pipefail
# W1/D-42: the geometry every pixel reading was taken at. An explicit --window-size
# still wins inside the product, and this gate passes it explicitly as well.
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
cd "$HERE" || exit 2
export LC_ALL=C

CLIENT_W=1264
CLIENT_H=681
OUTER_W=1280
OUTER_H=720
FRAME_BYTES_MIN=1000000
FRAME_TICK=1200
# Wall clock of this run, printed at the verdict so the budget stops being a guess.
START_SEC=$SECONDS
FRAME_TIMEOUT=420
VERIFY_TIMEOUT=900
EXPECTED_RAYS_SHA256=7fa14840fbe0a52a85ceeafa0d3fb6a71098947581d693708d8c590e6d2a8590
EXPECTED_SNAKEWATER_SS0=905
EXPECTED_SNAKEWATER_SS1=95

fail=0
invalid=0
D42_STATE="not-exercised"
D42_SUMMARY="d42=none"
FRAME_ARM="auto"
[ "${1:-}" = "--no-frame-arm" ] && FRAME_ARM=0
[ "${R1B_FRAME_ARM:-}" = "0" ] && FRAME_ARM=0

# abs <path> -> absolute posix path for the shell (relative to this tree).
abs() {
  case "$1" in
    /*) printf "%s\n" "$1" ;;
    [A-Za-z]:*) cygpath -u -- "$1" 2>/dev/null || printf "%s\n" "$1" ;;
    *) printf "%s/%s\n" "$HERE" "$1" ;;
  esac
}
# win <path> -> absolute Windows/mixed path (D:/...) for anything that is not the
# shell: argv of a Win32 exe, an env var value, a python argument (D-61).
win() {
  case "$1" in
    /*|[A-Za-z]:*) cygpath -m -- "$1" ;;
    *) cygpath -m -- "$HERE/$1" ;;
  esac
}

# The probe is a tree target now (native/cmake/tf2-probes-collision.cmake, and the
# exe_count pin in verify-all.sh moves 58 -> 60 with it), so the default is the build
# output this tree just produced. There is deliberately NO fallback to a capture
# directory: a PASS produced by an artifact nothing in this tree built does not say the
# tree is green, and a gate that quietly accepts one teaches the next reader to trust
# it. If such an artifact is what you want spoken for, say so out loud with R1B_PROBE
# and the run states, before any verdict, that it speaks for that file.
if [ -n "${R1B_PROBE:-}" ]; then
  PROBE="$(abs "$R1B_PROBE")"
  if [ ! -e "$PROBE" ]; then
    echo "FATAL: R1B_PROBE=$PROBE does not exist."
    exit 2
  fi
else
  PROBE=""
  for candidate in native/build-final/collision_world_probe.exe \
                   native/build-nmake/collision_world_probe.exe; do
    if [ -e "$(abs "$candidate")" ]; then PROBE="$(abs "$candidate")"; break; fi
  done
  if [ -z "$PROBE" ]; then
    echo "FATAL: no collision_world_probe.exe (tried native/build-final, native/build-nmake)."
    echo "       build it first: cmake --build native/build-final --target collision_world_probe"
    echo "       or pass an existing exe as R1B_PROBE=<path> (that file, not this tree, is then what the run speaks for)."
    exit 2
  fi
fi

TREE_NATIVE="$(abs native)"
case "$PROBE" in
  "$TREE_NATIVE"/*) echo "probe: in-tree $PROBE" ;;
  *)
    echo "probe: EXPLICIT (R1B_PROBE), not an in-tree build output: $PROBE"
    echo "       this run speaks for that artifact, not for native/."
    ;;
esac

DA_DUMP="$(abs "${R1B_DA:-D:/tmp-analyser/bsp-trace-harness/target/release/bsp_hull_dump.exe}")"
VERIFY="$(abs "${R1B_VERIFY:-native/tools/r1b_parity_verify.py}")"
PRODUCT="$(abs "${R1B_PRODUCT:-native/build-nmake/tf2_demo_native.exe}")"
TF_ROOT="$(abs "${R1B_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}")"
SNAKEWATER="$TF_ROOT/maps/cp_snakewater_final1.bsp"
SUNSHINE="$TF_ROOT/maps/cp_sunshine.bsp"
DEMO="$(abs "${R1B_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}")"
OUT="$(abs "${R1B_OUT:-.scratch/r1b-ray-parity}")"

ok() { echo "  OK   $*"; }
bad() { echo "  FAIL $*"; fail=1; }
note() { echo "  ..   $*"; }

assert_count() { # <label> <file> <grep-pattern> <expected>
  local got
  got=$(grep -c -- "$3" "$2" 2>/dev/null || true)
  got=${got:-0}
  if [ "$got" = "$4" ]; then ok "$1 = $4"; else bad "$1 = $got, expected $4"; fi
}
assert_line() { # <label> <file> <grep-pattern>
  if grep -q -- "$3" "$2" 2>/dev/null; then ok "$1"; else bad "$1 (no line matching: $3)"; fi
}
assert_eq() { # <label> <actual> <expected>
  if [ "${2:-<none>}" = "$3" ]; then ok "$1 = $3"; else bad "$1 = ${2:-<none>}, expected $3"; fi
}
field() { # <line> <key> -> value (key may be first token or mid-line)
  printf "%s\n" "$1" | sed -n -e "s/^$2=\([^ ]*\).*/\1/p" -e "s/.*[ ]$2=\([^ ]*\).*/\1/p" | head -1
}
line_with() { # <file> <pattern> -> first matching line
  grep -m 1 -- "$2" "$1" 2>/dev/null || true
}
assert_ge() { # <label> <actual> <min>
  if [ -n "${2:-}" ] && [ "$2" -ge "$3" ] 2>/dev/null; then
    ok "$1 = $2 (>= $3)"
  else
    bad "$1 = ${2:-<none>}, expected >= $3"
  fi
}
# detect_case <label> <baseline> <candidate> <tol>
# Runs the committed verifier in --detect mode and leaves its readings in
# DETECT_RC, DETECT_HEAD (the rows=... line) and DETECT_TAIL (the verdict line).
# --tol is always passed explicitly: a fixture that inherited a default tolerance
# would make the tolerance red path prove nothing (D-83 fail-closed).
detect_case() {
  DETECT_LOG="$OUT/detect-$1.log"
  timeout -k 5 300 "$PY" "$(win "$VERIFY")" --detect "$(win "$2")" "$(win "$3")" --tol "$4" > "$DETECT_LOG" 2>&1
  DETECT_RC=$?
  if [ -s "$DETECT_LOG" ]; then tr -d "
" < "$DETECT_LOG" > "$DETECT_LOG.lf" && mv "$DETECT_LOG.lf" "$DETECT_LOG"; fi
  DETECT_HEAD="$(grep -m 1 "^rows " "$DETECT_LOG" 2>/dev/null || true)"
  DETECT_TAIL="$(tail -n 1 "$DETECT_LOG" 2>/dev/null || true)"
  note "detect $1 rc=$DETECT_RC :: ${DETECT_TAIL:-<no output>}"
}

echo "=== 0/4 preflight (D-60: every path absolute) ==="
echo "  here      = $HERE"
echo "  probe     = $PROBE"
echo "  da dump   = $DA_DUMP"
echo "  verifier  = $VERIFY"
echo "  maps      = $SNAKEWATER ; $SUNSHINE"
echo "  out       = $OUT"
for path in "$PROBE" "$DA_DUMP" "$VERIFY" "$SNAKEWATER" "$SUNSHINE"; do
  if [ -e "$path" ]; then ok "input $path"; else echo "FATAL: missing input: $path"; exit 2; fi
done
PY="$(command -v python || command -v python3 || true)"
if [ -z "$PY" ]; then echo "FATAL: no python on PATH"; exit 2; fi
note "python = $PY"
mkdir -p "$OUT" || { echo "FATAL: cannot create $OUT"; exit 2; }
# The corpus must be the one the numbers were measured on. r1b_parity_verify.py
# regenerates it and prints the sha; if it ever differs, the assertions below are
# meaningless, so the sha is asserted as a reading of its own.
echo "  pinned corpus sha256 = $EXPECTED_RAYS_SHA256"

# R1-c: the HLTV chase-camera unit probes are tree targets (native/cmake/
# tf2-probes-camera.cmake). This gate RUNS both: an exit code and a SELFTEST=PASS n/n
# line are the evidence, and "compiled" is not on the list. A tree with no probes on
# disk is BLOCKED (exit 2) with the target names to build, never a silent PASS.
echo "=== 1b/4 R1-c HLTV chase-camera unit probes ==="
R1C_DIR=""
for candidate in native/build-final native/build-nmake; do
  if [ -e "$(abs "$candidate/hltv_camera_probe.exe")" ] &&
     [ -e "$(abs "$candidate/hltv_camera_d48_probe.exe")" ]; then
    R1C_DIR="$(abs "$candidate")"; break
  fi
done
if [ -z "$R1C_DIR" ] && [ -n "${R1B_HLTV_PROBE_DIR:-}" ]; then
  R1C_DIR="$(abs "$R1B_HLTV_PROBE_DIR")"
fi
if [ -z "$R1C_DIR" ]; then
  echo "  FATAL: need hltv_camera_probe.exe and hltv_camera_d48_probe.exe together in"
  echo "         native/build-final or native/build-nmake (set R1B_HLTV_PROBE_DIR to override)."
  echo "         build them: cmake --build native/build-final --target hltv_camera_probe hltv_camera_d48_probe"
  exit 2
fi
# Same provenance rule as the ray probe above: a run names what it speaks for before
# any verdict. An override is not shameful, it is just not this tree's build, and the
# log has to say which of the two it was.
case "$R1C_DIR" in
  "$TREE_NATIVE"/*) echo "  probe dir: in-tree $R1C_DIR" ;;
  *)
    echo "  probe dir: EXPLICIT (R1B_HLTV_PROBE_DIR), not an in-tree build output: $R1C_DIR"
    echo "             this run speaks for those two binaries, not for native/."
    ;;
esac
R1C_SUMMARY=""
# floor = the number of ASSERT_ sites written in that file, counted statically; the
# runtime count must be at least that, or the probe is silently running fewer checks
# than its source contains.
for spec in "hltv_camera_probe:176" "hltv_camera_d48_probe:70"; do
  R1C_NAME="${spec%%:*}"
  R1C_FLOOR="${spec##*:}"
  R1C_LOG="$OUT/$R1C_NAME.log"
  "$R1C_DIR/$R1C_NAME.exe" > "$R1C_LOG" 2>&1
  R1C_RC=$?
  R1C_LINE="$(grep -oE 'SELFTEST=(PASS|FAIL) [0-9]+/[0-9]+' "$R1C_LOG" | tail -1)"
  R1C_NUM="$(printf '%s' "$R1C_LINE" | sed -n 's/.* \([0-9]*\)\/.*/\1/p')"
  if [ "$R1C_RC" -ne 0 ]; then
    bad "$R1C_NAME exit=$R1C_RC (see $R1C_LOG)"
  fi
  case "$R1C_LINE" in
    SELFTEST=PASS*) ok "$R1C_NAME $R1C_LINE" ;;
    *) bad "$R1C_NAME printed no SELFTEST=PASS line (got '${R1C_LINE:-<none>}'; see $R1C_LOG)" ;;
  esac
  case "$R1C_LINE" in
    SELFTEST=PASS*)
      R1C_DEN="${R1C_LINE##*/}"
      if [ "$R1C_NUM" != "$R1C_DEN" ]; then
        bad "$R1C_NAME SELFTEST line is not n/n: $R1C_LINE"
      fi
      ;;
  esac
  if [ -z "$R1C_NUM" ] || [ "$R1C_NUM" -lt "$R1C_FLOOR" ]; then
    bad "$R1C_NAME ran ${R1C_NUM:-0} checks, floor is $R1C_FLOOR (static ASSERT_ sites in its source)"
  else
    ok "$R1C_NAME checks=$R1C_NUM floor=$R1C_FLOOR"
  fi
  R1C_SUMMARY="$R1C_SUMMARY $R1C_NAME=$R1C_NUM"
done
note "hltv_probe_checks=$R1C_SUMMARY"


echo "=== 1/4 1000-ray +/-6 parity: probe / probe(compressed) / [DA] ==="
# One verifier run produces: self-test, corpus, three probe sweeps, the compressed
# vs decompressed cross-check, the two-tier [DA] comparison and both bevel-off
# negative controls. Every one of those is read back below as its own assertion, so
# a stage that silently did nothing shows up as a missing line, not as a skip.
VERIFY_LOG="$OUT/verify.log"
rm -f "$VERIFY_LOG"
PRODUCT_HARNESS=""
if [ -n "${R1B_PRODUCT_HARNESS:-}" ]; then
  PRODUCT_HARNESS="$(abs "$R1B_PRODUCT_HARNESS")"
  [ -e "$PRODUCT_HARNESS" ] || { echo "FATAL: missing input: $PRODUCT_HARNESS"; exit 2; }
fi
verify_args=(--probe "$(win "$PROBE")" --da "$(win "$DA_DUMP")"
             --snakewater "$(win "$SNAKEWATER")" --sunshine "$(win "$SUNSHINE")"
             --out-dir "$(win "$OUT")")
if [ -n "$PRODUCT_HARNESS" ]; then verify_args+=(--product "$(win "$PRODUCT_HARNESS")"); fi
timeout -k 5 "$VERIFY_TIMEOUT" "$PY" "$(win "$VERIFY")" "${verify_args[@]}" > "$VERIFY_LOG" 2>&1
VERIFY_RC=$?
# python-on-Windows writes CRLF in one branch; normalise before any reading so a CR
# cannot break a grep that would otherwise look like a missing stage.
if [ -s "$VERIFY_LOG" ]; then tr -d "\r" < "$VERIFY_LOG" > "$VERIFY_LOG.lf" && mv "$VERIFY_LOG.lf" "$VERIFY_LOG"; fi
assert_eq "verifier rc" "$VERIFY_RC" "0"
assert_line "self-test is green"            "$VERIFY_LOG" "SELFTEST=PASS"
assert_line "corpus sha256 matches pinned"  "$VERIFY_LOG" "rays_hull sha256=$EXPECTED_RAYS_SHA256"
assert_line "compressed vs decompressed 1000/1000" "$VERIFY_LOG" "sunshine compressed vs decompressed: exact=1000/1000"
# 1000 is the number the claim was measured on, so it is asserted by count as well
# as through the corpus sha: a pipeline that quietly drops rows must not pass by
# comparing whatever rows it still has.
assert_line  "corpus header declares 1000 rays" "$OUT/rays-hull.txt" "count=1000"
assert_count "probe sunshine rows"              "$OUT/probe-sunshine.txt" "ray=" 1000
assert_count "probe snakewater rows"            "$OUT/probe-snakewater.txt" "ray=" 1000
assert_count "probe sunshine-decompressed rows" "$OUT/probe-sunshine-decompressed.txt" "ray=" 1000
if [ -n "$PRODUCT_HARNESS" ]; then
  assert_count "product-vs-probe exact rows (2 maps)" "$VERIFY_LOG" "exact=1000 " 2
fi

da_sun="$(line_with "$VERIFY_LOG" "DA_PARITY_sunshine:")"
if [ -z "$da_sun" ]; then
  bad "no DA_PARITY_sunshine line (the DA dump produced nothing?)"
else
  note "$da_sun"
  assert_eq "sunshine rows"              "$(field "$da_sun" rows)" "1000"
  assert_eq "sunshine verdict"           "$(field "$da_sun" verdict)" "PASS"
  assert_eq "sunshine over_tol (1e-3)"   "$(field "$da_sun" over_tol)" "0"
  assert_eq "sunshine startsolid flags"  "$(field "$da_sun" ss_mismatch)" "0"
fi

da_t1="$(line_with "$VERIFY_LOG" "DA_PARITY_snakewater_tier1(ss=0):")"
if [ -z "$da_t1" ]; then
  bad "no DA_PARITY_snakewater_tier1 line"
else
  note "$da_t1"
  assert_eq "snakewater ss=0 rows"      "$(field "$da_t1" rows)" "$EXPECTED_SNAKEWATER_SS0"
  assert_eq "snakewater ss=0 verdict"   "$(field "$da_t1" verdict)" "PASS"
  assert_eq "snakewater ss=0 over_tol"  "$(field "$da_t1" over_tol)" "0"
fi

da_t2="$(line_with "$VERIFY_LOG" "DA_PARITY_snakewater_tier2(ss=1):")"
if [ -z "$da_t2" ]; then
  bad "no DA_PARITY_snakewater_tier2 line"
else
  note "$da_t2"
  assert_eq "snakewater ss=1 rows"             "$(field "$da_t2" rows)" "$EXPECTED_SNAKEWATER_SS1"
  assert_eq "snakewater ss=1 startsolid flags" "$(field "$da_t2" ss_mismatch)" "0"
  assert_eq "snakewater ss=1 allsolid flags"   "$(field "$da_t2" allsolid_mismatch)" "0"
  # Reading only: the strict over-tolerance count is the documented R1-b residual
  # (R1B-PRODUCT-VERIFICATION-20261127.md 4.4). If it ever reaches 0 the residual is
  # gone -- good news, and the doc must be updated rather than the reading kept.
  strict_all="$(printf "%s\n" "$da_t2" | sed -n "s/.*strict all over_tol=\([0-9]*\).*/\1/p")"
  case "${strict_all:-}" in
    5)  note "known residual: strict all over_tol=5 (ss=1 rows, doc 4.4)" ;;
    0)  note "IMPROVED: snakewater is now strictly identical -- update doc 4.4" ;;
    "") note "strict over_tol not reported by the verifier" ;;
    *)  note "strict all over_tol=$strict_all (was 5 at R1-b) -- the reading moved" ;;
  esac
fi

echo "=== 2/4 the mutation must be red: bevel-off (both maps) + 3 detector red paths ==="
assert_count "bevel-off detectors ran"       "$VERIFY_LOG" "bevel-off mutation detector:" 2
assert_count "mutation verdicts are FAIL"    "$VERIFY_LOG" "verdict=FAIL" 2
assert_count "mutation verdicts at tol=1e-3" "$VERIFY_LOG" "tol=0.001 verdict=FAIL" 2
assert_line  "full verification token"       "$VERIFY_LOG" "R1B_FULL_VERIFICATION=PASS"
# The two detector headlines are echoed so a red gate is diagnosable from the lock
# log alone, without opening verify.log.
grep -E "max_dfraction=|startsolid_mismatch=" "$VERIFY_LOG" 2>/dev/null | sed -e "s/^/  ..   /" || true
# --- 2b: three red paths on the same 1000-ray dumps -------------------------------
# Nothing new is fetched: these are the dumps the [DA] block above just judged. Each
# case moves exactly one thing and the detector MUST say FAIL. A detector that stays
# green on a moved corpus certifies nothing, however green section 1 looks.
NEG_BASE="$OUT/probe-sunshine.txt"
if [ ! -s "$NEG_BASE" ]; then
  bad "no probe dump to mutate ($NEG_BASE): the three red paths cannot run"
else
  assert_count "baseline dump holds 1000 rays" "$NEG_BASE" "ray=" 1000
  "$PY" - "$(win "$NEG_BASE")" "$(win "$OUT/neg-tol.txt")" "$(win "$OUT/neg-one-line.txt")" <<'PYEOF'
import sys
src, tol_dst, one_dst = sys.argv[1], sys.argv[2], sys.argv[3]
lines = open(src, encoding="utf-8", errors="replace").read().splitlines()
# Pick the first genuine hit whose fraction sits well inside (0.05, 0.95) and whose
# normal is a real unit normal: +5e-3 on such a row cannot change the hit/miss class,
# so the only thing that moves is the distance -- which is exactly what the 1e-3
# tolerance is supposed to be measuring. Mutating a miss (fraction=1) or a grazing
# row would let a class flip carry the verdict instead.
def pick_row(ln):
    if not ln.startswith("ray="):
        return None
    frac, rest = ln.split("fraction=", 1)[1].split(" ", 1)
    frac = float(frac)
    normal = rest.split("normal=", 1)[1].split(" ", 1)[0]
    nx, ny, nz = (float(v) for v in normal.split(","))
    if 0.05 < frac < 0.95 and abs((nx * nx + ny * ny + nz * nz) ** 0.5 - 1.0) < 0.02:
        return frac
    return None

tol_out, done = [], False
for ln in lines:
    if not done and pick_row(ln) is not None:
        head, rest = ln.split("fraction=", 1)
        frac, tail = rest.split(" ", 1)
        tol_out.append("%sfraction=%.9f %s" % (head, float(frac) + 0.005, tail))
        done = True
    else:
        tol_out.append(ln)
one_out, hit = [], 0
for ln in lines:
    if ln.startswith("ray=999 "):
        ln = "ray=999 fraction=0.123456789 normal=0.111111111,0.222222222,0.333333333 startsolid=0 allsolid=0"
        hit += 1
    one_out.append(ln)
open(tol_dst, "w", encoding="utf-8", newline="\n").write("\n".join(tol_out) + "\n")
open(one_dst, "w", encoding="utf-8", newline="\n").write("\n".join(one_out) + "\n")
print("MUTANTS tol=%s one_line=%d" % ("applied" if done else "NOT-APPLIED", hit))
sys.exit(0 if done and hit == 1 else 9)
PYEOF
  MUTATE_RC=$?
  assert_eq "mutant fixtures generated" "$MUTATE_RC" "0"

  # (a) tolerance: one fraction moved by +5e-3, evaluated twice.
  detect_case tol-red     "$NEG_BASE" "$OUT/neg-tol.txt" 0.001
  assert_eq "tol=1e-3 mutant rc"       "$DETECT_RC" "1"
  assert_eq "tol=1e-3 mutant verdict"  "$(field "$DETECT_TAIL" verdict)" "FAIL"
  assert_eq "tol=1e-3 mutant over_tol" "$(field "$DETECT_TAIL" over_tol)" "1"
  detect_case tol-control "$NEG_BASE" "$OUT/neg-tol.txt" 0.01
  assert_eq "tol=1e-2 control rc"      "$DETECT_RC" "0"
  assert_eq "tol=1e-2 control verdict" "$(field "$DETECT_TAIL" verdict)" "PASS"
  note "same 5e-3 move: FAIL at 1e-3, PASS at 1e-2 -- the 1e-3 reading is the boundary"

  # (b) exactly one wrong line. over_tol=1 with common=1000/1000 is the point: the
  # mutated row is isolated, so no other row can be carrying the verdict.
  detect_case one-line-red "$NEG_BASE" "$OUT/neg-one-line.txt" 0.001
  assert_eq "one-line mutant rc"            "$DETECT_RC" "1"
  assert_eq "one-line mutant verdict"       "$(field "$DETECT_TAIL" verdict)" "FAIL"
  assert_eq "one-line mutant over_tol"      "$(field "$DETECT_TAIL" over_tol)" "1"
  assert_eq "one-line mutant rows compared" "$(field "$DETECT_HEAD" common)" "1000"

  # (c) corpus swapped: the same sweep re-run with every ray translated +16384 in x.
  if [ ! -s "$OUT/rays-hull.txt" ]; then
    bad "no corpus to swap ($OUT/rays-hull.txt)"
  else
    SWAP_CORPUS="$OUT/rays-hull-swapped.txt"
    SWAP_DUMP="$OUT/probe-sunshine-corpus-swapped.txt"
    "$PY" - "$(win "$OUT/rays-hull.txt")" "$(win "$SWAP_CORPUS")" <<'PYEOF'
import sys
src, dst = sys.argv[1], sys.argv[2]
lines = open(src, encoding="ascii", errors="replace").read().splitlines()
out = []
for ln in lines:
    if ln == "" or ln.startswith("#"):
        out.append(ln)
        continue
    f = ln.split()
    f[0] = "%.4f" % (float(f[0]) + 16384.0)
    f[3] = "%.4f" % (float(f[3]) + 16384.0)
    out.append(" ".join(f))
open(dst, "w", encoding="ascii", newline="\n").write("\n".join(out) + "\n")
print("CORPUS_SWAP=written rows=%d" % (len(out) - 2))
PYEOF
    SWAP_GEN_RC=$?
    assert_eq "swapped corpus written" "$SWAP_GEN_RC" "0"
    timeout -k 5 "$VERIFY_TIMEOUT" "$PROBE" "$(win "$SUNSHINE")" --rays "$(win "$SWAP_CORPUS")" \
      --half-extent 6 --mask 0x0200400B > "$SWAP_DUMP" 2>&1
    SWAP_RC=$?
    if [ -s "$SWAP_DUMP" ]; then tr -d "\r" < "$SWAP_DUMP" > "$SWAP_DUMP.lf" && mv "$SWAP_DUMP.lf" "$SWAP_DUMP"; fi
    assert_eq "swapped-corpus probe rc" "$SWAP_RC" "0"
    assert_count "swapped dump holds 1000 rays" "$SWAP_DUMP" "ray=" 1000
    detect_case corpus-swap "$NEG_BASE" "$SWAP_DUMP" 0.001
    assert_eq "corpus-swap mutant rc"          "$DETECT_RC" "1"
    assert_eq "corpus-swap mutant verdict"     "$(field "$DETECT_TAIL" verdict)" "FAIL"
    assert_eq "corpus-swap rows compared"      "$(field "$DETECT_HEAD" common)" "1000"
    assert_ge "corpus-swap rows over tol"      "$(field "$DETECT_TAIL" over_tol)" 100
  fi
fi

echo "=== 3/4 D-42 geometry + blank-frame guard (frame arm) ==="
if [ "$FRAME_ARM" = "0" ]; then
  D42_STATE="skipped-by-request"
  note "frame arm disabled (--no-frame-arm / R1B_FRAME_ARM=0): the ray readings above"
  note "do not depend on it, but no frame was judged, so D-42 is NOT-EXERCISED and"
  note "this PASS does not cover any product frame."
elif [ ! -e "$PRODUCT" ] || [ ! -e "$DEMO" ] || [ ! -d "$TF_ROOT" ]; then
  D42_STATE="not-exercised"
  note "frame arm inputs missing (product=$PRODUCT demo=$DEMO tf_root=$TF_ROOT)"
  note "no frame was written, so no frame was judged: D-42 NOT-EXERCISED. The"
  note "product-side hook is not wired yet (R1-d, and main.cpp is frozen for F), so"
  note "this gate cannot judge a product frame for R1-b today."
else
  # D-84 (t117-merge/.scratch/f/p0-1-20261127/p0-1b-diag/D84-ROOTCAUSE.md:45-49):
  # a one-shot --capture-frame can write the NEIGHBOUR tick frame while the trace
  # still reports the requested tick (tick 64161 wrote the 64162 frame; the 3
  # differing pixels are exactly the 64161<->64162 delta, so the GPU is exonerated).
  # This arm therefore pins no pixel content: window/capture geometry, bmp size and
  # the blank/low-entropy guard are all insensitive to being one tick off. If a later
  # revision ever pins frame CONTENT, it must move to --capture-sequence
  # (state-pinned, D84-ROOTCAUSE.md:64-65) instead of relaxing a threshold: D-84
  # forbids passing a one-tick offset off as tolerance.
  note "D-84: this arm uses one-shot --capture-frame; a one-tick offset does not turn"
  note "it red because it pins geometry/size/blankness, never pixel content."
  : > "$OUT/settings.ini"
  : > "$OUT/ui.ini"
  FRAME_TRACE="$OUT/frame.trace"
  FRAME_BMP="$OUT/frame.bmp"
  rm -f "$FRAME_TRACE" "$FRAME_BMP"
  TF2_NATIVE_TRACE="$(win "$FRAME_TRACE")" timeout -k 5 "$FRAME_TIMEOUT" "$PRODUCT" \
    --tf-root "$(win "$TF_ROOT")" --demo "$(win "$DEMO")" \
    --window-size "${OUTER_W}x${OUTER_H}" --hidden-window --audio-disabled \
    --playback-speed 8 --capture-tick "$FRAME_TICK" \
    --capture-frame "$(win "$FRAME_BMP")" \
    --settings-file "$(win "$OUT/settings.ini")" \
    --ui-settings-file "$(win "$OUT/ui.ini")" > "$OUT/frame.log" 2>&1
  FRAME_RC=$?
  if [ -s "$FRAME_TRACE" ]; then tr -d "\r" < "$FRAME_TRACE" > "$FRAME_TRACE.lf" && mv "$FRAME_TRACE.lf" "$FRAME_TRACE"; fi
  assert_eq "frame arm rc" "$FRAME_RC" "0"
  # Geometry source 1: the product own window/capture lines (D-42 口径
  # tools/window-pin-check.sh:9 -- an 1280x720 outer window is a 1264x681 client).
  assert_count "window pinned outer=${OUTER_W}x${OUTER_H} client=${CLIENT_W}x${CLIENT_H}" \
    "$FRAME_TRACE" "outer=${OUTER_W}x${OUTER_H} client=${CLIENT_W}x${CLIENT_H}" 1
  assert_count "capture reports ${CLIENT_W}x${CLIENT_H}" \
    "$FRAME_TRACE" "capture: frame width=${CLIENT_W} height=${CLIENT_H}" 1
  if [ -s "$FRAME_BMP" ]; then
    FRAME_BYTES=$(wc -c < "$FRAME_BMP")
    if [ "$FRAME_BYTES" -gt "$FRAME_BYTES_MIN" ]; then
      ok "frame bytes = $FRAME_BYTES (> $FRAME_BYTES_MIN)"
    else
      bad "frame bytes = $FRAME_BYTES, expected > $FRAME_BYTES_MIN"
      invalid=1
    fi
    # Geometry source 2: the bitmap itself, not the trace. Fail-closed per D-83: a
    # guard that cannot run makes the frame INVALID; it never silently skips.
    guard_out=$("$PY" - "$(win "$FRAME_BMP")" 2>&1 <<PYEOF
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
)
    GUARD_RC=$?
    note "$guard_out"
    case "$guard_out" in
      GUARD=*)
        bad "D-42 pixel guard could not run ($guard_out) -> frame INVALID (D-83)"
        invalid=1
        D42_STATE="invalid-guard-unavailable"
        ;;
      *)
        BMP_W=$(field "$guard_out" width)
        BMP_H=$(field "$guard_out" height)
        BMP_COLORS=$(field "$guard_out" colors)
        BMP_TOPF=$(field "$guard_out" top_frac)
        assert_eq "bmp width"  "${BMP_W:-}" "$CLIENT_W"
        assert_eq "bmp height" "${BMP_H:-}" "$CLIENT_H"
        # D-42: colors=1 is a BLANK FRAME -> INVALID, never PASS and never FAIL.
        if [ "${BMP_COLORS:-0}" -gt 2 ] 2>/dev/null; then
          ok "colors = $BMP_COLORS (> 2)"
        else
          echo "  FAIL colors = ${BMP_COLORS:-none} (<= 2): BLANK FRAME -> INVALID (D-42)"
          invalid=1
        fi
        # L13 hardening: one colour covering more than 95% of the frame is a blank
        # block even when the distinct-colour count is above 2.
        if [ -n "${BMP_TOPF:-}" ] && awk "BEGIN{exit !(${BMP_TOPF} > 0.95)}"; then
          echo "  FAIL top_frac = $BMP_TOPF (> 0.95): blank block -> INVALID (D-42)"
          invalid=1
        else
          ok "top_frac = ${BMP_TOPF:-none} (<= 0.95)"
        fi
        D42_SUMMARY="d42=${BMP_W}x${BMP_H},colors=${BMP_COLORS:-?},top_frac=${BMP_TOPF:-?}"
        if [ "$invalid" -eq 0 ]; then D42_STATE="ok"; else D42_STATE="invalid-blank"; fi
        ;;
    esac
    if [ "$GUARD_RC" -ne 0 ] && [ "$invalid" -eq 0 ]; then
      bad "pixel guard exited rc=$GUARD_RC without a verdict -> INVALID"
      invalid=1
      D42_STATE="invalid-guard-rc"
    fi
  else
    echo "  FAIL no frame written: $FRAME_BMP -> INVALID (D-42)"
    invalid=1
    D42_STATE="invalid-no-frame"
  fi
fi

echo "=== 4/4 verdict ==="
note "corpus_sha=$EXPECTED_RAYS_SHA256"
note "elapsed=$((SECONDS-START_SEC))s frame_arm=$FRAME_ARM"
note "d42_state=$D42_STATE $D42_SUMMARY"
if [ "$invalid" -ne 0 ]; then
  echo "R1B-RAY-PARITY=INVALID d42=$D42_STATE (a frame this gate wrote was unusable:"
  echo "  INVALID is neither PASS nor FAIL -- fix the arm, do not re-run for a nicer number)"
  exit 3
fi
if [ "$fail" -ne 0 ]; then
  echo "R1B-RAY-PARITY=FAIL d42=$D42_STATE (see $VERIFY_LOG)"
  exit 1
fi
echo "R1B-RAY-PARITY=PASS d42=$D42_STATE rays=1000 half_extent=6 mask=0x0200400B"
exit 0
