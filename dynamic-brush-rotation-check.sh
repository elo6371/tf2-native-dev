#!/usr/bin/env bash
# dynamic-brush-rotation-check.sh -- the lock-free proof for MASTER-TASKLIST 19.7.
#
# WHAT IT PROVES, AND WHAT IT DELIBERATELY DOES NOT DO
#   The dynamic-brush pose writes a rotation block into a row-major 3x4 that the
#   world pass applies as out = M*v to raw Z-up BSP vertices. This check scores
#   THAT FUNCTION and nothing else: no demo, no game, no GPU, no product run, no
#   rebuild of tf2_demo_native.exe. It needs no verify lock, because it only
#   compiles one throwaway translation unit and runs it.
#
# THE CODE IT SCORES IS THE PRODUCT BYTES, NOT A COPY
#   dynamicBrushRotationRows has internal linkage inside main.cpp, so a probe
#   target cannot link it. Rather than copy it (a check that scores a copy is
#   worth nothing), this script EXTRACTS the function verbatim out of
#   native/src/main.cpp by brace matching, splices the extracted text into
#   native/tools/dynamic_brush_rotation_selftest.cpp in place of its marker, and
#   compiles the result. The extracted text is written to the evidence directory
#   next to the readings, so a reviewer can diff it against main.cpp without
#   trusting this script.
#
# WHAT IT ASSERTS
#   The reference is algebraic, not a rewrite of the product formulas: Source
#   AngleMatrix is (YAW * PITCH) * ROLL, so the expected block is the product of
#   three explicit axis matrices (pitch about Y, yaw about Z, roll about X).
#     A  the block equals that matrix for 12 angle triples (all three axes)
#     B  determinant is +1 for every case (a mirror reports -1)
#     C  pure yaw leaves rows[2]=0 rows[6]=0 rows[10]=1
#     D  at yaw 90 model +Z maps to world +Z (a door is 128 units tall in Z;
#        swapping Z and Y lays it down)
#     E  the function leaves the translation slots to its caller
#
# WHY THIS IS THE MISSING READING
#   dynamic-brush-check.sh (DB-4) compares only the WORLD ORIGIN
#   (rows[3]/rows[7]/rows[11]) against demo_open_probe --parent-rows, and the
#   probe prints translation only. Nothing in any gate reads the 3x3 block, so a
#   permuted rotation passes every DB-4 assertion, including the mutation one.
#
# Usage: bash dynamic-brush-rotation-check.sh [--source PATH] [--out DIR] [--keep]
#   --source  product source to extract from (default native/src/main.cpp)
#   --out     evidence directory (default evidence/dynamic-brush)
#   --keep    keep the generated translation unit after the run
# Exit:  0 = the product function PASSED every assertion
#        1 = it FAILED at least one (this is the expected reading on the
#            unfixed code: it is the proof the defect is real)
#        2 = the check itself could not run (function missing, extraction
#            inconsistent, compiler or toolchain unavailable)
# Last line: DYNAMIC-BRUSH-ROTATION=PASS|FAIL
set -uo pipefail
cd "$(dirname "$0")"

SOURCE="native/src/main.cpp"
OUT="evidence/dynamic-brush"
KEEP=0
# Pinned, for the same reason verify-fast.sh pins its assertion count: a harness
# whose check list quietly shrinks is not a gate. Bumping this is a deliberate
# act that a reviewer sees in the diff.
EXPECTED_CHECKS=40
while [ "$#" -gt 0 ]; do
  case "$1" in
    --source) SOURCE="${2:-}"; shift 2 ;;
    --out) OUT="${2:-}"; shift 2 ;;
    --keep) KEEP=1; shift ;;
    -h|--help) sed -n "2,40p" "$0"; exit 2 ;;
    *) echo "dynamic-brush-rotation-check: unknown argument $1" >&2; exit 2 ;;
  esac
done

origin="$PWD"
# --out may be absolute or relative to this script's directory. Both are accepted
# because callers differ: verify-fast.sh runs from the worktree root with a
# relative path, while a hand run points straight at an evidence directory.
case "$OUT" in
  /*) OUTABS="$OUT" ;;
  *)  OUTABS="$origin/$OUT" ;;
esac
mkdir -p "$OUTABS" || { echo "dynamic-brush-rotation-check: cannot create $OUTABS" >&2; exit 2; }
echo "=== dynamic-brush rotation rows: lock-free proof (MASTER-TASKLIST 19.7) ==="
echo "source: $SOURCE"
echo "out:    $OUTABS"

# ---------------------------------------------------------------- 1. extract
echo "--- 1: extract the product function verbatim"
GENSRC="$OUT/product-body.cpp"
awk '/dynamicBrushRotationRows\(const float angles/ {inside=1}
     inside {
       print
       opens=gsub(/\{/,"{");
       closes=gsub(/\}/,"}");
       balance += opens - closes
       if (balance==0) exit
     }' "$SOURCE" > "$GENSRC"
if ! grep -q 'dynamicBrushRotationRows' "$GENSRC"; then
  echo "  FAIL: the function was not found in $SOURCE (renamed, moved or removed?)"
  echo "DYNAMIC-BRUSH-ROTATION=FAIL"
  exit 2
fi
body_lines=$(wc -l < "$GENSRC" | tr -d " ")
assign=$(grep -oE 'rows\[[0-9]+\][[:space:]]*=[[:space:]]*m[0-9][0-9]' "$GENSRC" | wc -l | tr -d ' ')
echo "  extracted $body_lines lines, $assign rows[] assignments"
echo "  ---8<--- extracted from $SOURCE"
sed "s/^/  /" "$GENSRC"
echo "  --->8---"
if [ "$assign" -ne 9 ]; then
  echo "  FAIL: expected 9 rows[] assignments (3 rows x 3 columns), found $assign"
  echo "DYNAMIC-BRUSH-ROTATION=FAIL"
  exit 2
fi
gen_sha=$(sha256sum "$GENSRC" | cut -d" " -f1)
echo "  extracted-text sha256=$gen_sha"

# Label the product state so a green reading cannot be explained away later.
if grep -q 'rows\[0\] = m00; rows\[1\] = m02; rows\[2\] = m01;' "$GENSRC"; then
  STATE=UNFIXED
elif grep -q 'rows\[0\] = m00; rows\[1\] = m01; rows\[2\] = m02;' "$GENSRC"; then
  STATE=FIXED
else
  STATE=UNRECOGNISED
fi
echo "  source-state=$STATE"
# Fail closed on an unrecognised shape: the assertions would still score whatever
# function was found, but a green reading on text nobody can identify is exactly
# how a gate turns into a file. UNRECOGNISED is a hard error, not a label.
if [ "$STATE" = "UNRECOGNISED" ]; then
  echo "  FAIL: the extracted function matches neither the known-fixed nor the known-broken write-back;"
  echo "        main.cpp changed shape, so this check no longer knows what it is scoring."
  echo "DYNAMIC-BRUSH-ROTATION=FAIL"
  exit 2
fi

# ------------------------------------------------- 2. splice + compile (cl.exe)
echo "--- 2: splice into the self-test and compile it"
TEMPLATE="native/tools/dynamic_brush_rotation_selftest.cpp"
if [ ! -f "$TEMPLATE" ]; then
  echo "  FAIL: template $TEMPLATE is missing" >&2
  echo "DYNAMIC-BRUSH-ROTATION=FAIL"
  exit 2
fi
GENUNIT="$OUTABS/generated_selftest.cpp"
awk -v body="$GENSRC" '/@@PRODUCT:dynamicBrushRotationRows@@/ {
     while ((getline line < body) > 0) print line
     close(body)
     next
   } { print }' "$TEMPLATE" > "$GENUNIT"
if grep -q '@@PRODUCT:' "$GENUNIT"; then
  echo "  FAIL: the marker survived the splice (template marker missing?)" >&2
  echo "DYNAMIC-BRUSH-ROTATION=FAIL"
  exit 2
fi
spliced=$(sha256sum "$GENUNIT" | cut -d" " -f1)
echo "  generated unit sha256=$spliced"

if ! source tools/tf2-toolchain.sh > "$OUT/toolchain.log" 2>&1; then
  echo "  FAIL: tools/tf2-toolchain.sh could not locate MSVC + the Windows SDK"
  sed "s/^/    /" "$OUT/toolchain.log" | tail -5
  echo "DYNAMIC-BRUSH-ROTATION=FAIL"
  exit 2
fi
echo "  toolchain: $(grep -m1 'status=OK' "$OUT/toolchain.log" || echo "see toolchain.log")"
# cl.exe takes relative paths here: a leading slash reads as an option. Git Bash
# rewrites "/nologo" into "C:/Program Files/Git/nologo" unless path conversion is
# disabled for this one command (same convention as the other *-check.sh scripts).
EXE="$OUTABS/rotation-selftest.exe"
rm -f "$EXE"
(
  cd "$OUTABS" || exit 1
  MSYS_NO_PATHCONV=1 cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /Fe:rotation-selftest.exe \
      /Fo:rotation-selftest.obj generated_selftest.cpp
) > "$OUT/compile.log" 2>&1
compile_rc=$?
if [ "$compile_rc" -ne 0 ] || [ ! -f "$EXE" ]; then
  echo "  FAIL: the generated unit did not compile (rc=$compile_rc)"
  sed "s/^/    /" "$OUT/compile.log" | head -25
  echo "DYNAMIC-BRUSH-ROTATION=FAIL"
  exit 2
fi
echo "  compiled: $EXE"

# ------------------------------------------------------------------- 3. run
echo "--- 3: score the extracted product function"
"$EXE" > "$OUT/run.log" 2>&1
run_rc=$?
sed "s/^/  /" "$OUT/run.log" | head -60
verdict=PASS
if [ "$run_rc" -ne 0 ]; then verdict=FAIL; fi
if ! grep -q 'DYNAMIC-BRUSH-ROTATION=PASS' "$OUT/run.log"; then verdict=FAIL; fi
summary=$(grep -m1 'checks=' "$OUT/run.log" || echo "checks=-")
echo "  $summary"
ran=$(printf '%s' "$summary" | sed -n 's/^checks=\([0-9][0-9]*\) .*/\1/p')
if [ "$ran" != "$EXPECTED_CHECKS" ]; then
  echo "  FAIL: the harness ran $ran checks, this gate pins $EXPECTED_CHECKS (a shrunken list is not a gate)"
  verdict=FAIL
fi

# ---- 4. readings, so the next round does not have to trust this transcript
{
  echo "gate=dynamic-brush-rotation-check"
  echo "source=$SOURCE"
  echo "source_state=$STATE"
  echo "extracted_sha256=$gen_sha"
  echo "generated_sha256=$spliced"
  echo "extracted_lines=$body_lines"
  echo "rows_assignments=$assign"
  echo "run_rc=$run_rc"
  echo "summary=$summary"
  echo "verdict=$verdict"
  echo "utc=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
} > "$OUT/readings.txt"

if [ "$KEEP" -eq 0 ]; then
  rm -f "$OUTABS/rotation-selftest.obj"
fi
if [ "$verdict" = "PASS" ]; then
  echo "DYNAMIC-BRUSH-ROTATION=PASS"
  exit 0
fi
echo "DYNAMIC-BRUSH-ROTATION=FAIL"
exit 1