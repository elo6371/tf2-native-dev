#!/usr/bin/env bash
# gate: audio-falloff-check
#
# WHAT IT PINS
#   The shipped (default) distance attenuation of the demo audio scheduler at
#   fixed distances, plus the --audio-spatial reference switch beside it. The
#   numbers are the upstream Source curve documented at
#   docs/REF-ADOPTION-2026-11-20.md:51,60-63 (REFERENCE_DB 60 / REFERENCE_DISTANCE
#   36, gain = min(1/relative, 1), never silent), not values read back from this
#   implementation.
#
# WHY THE GATE COMPILES INSTEAD OF REUSING A CMAKE PROBE
#   The 52 probe targets live in native/cmake/tf2-probes-*.cmake, which is
#   outside this task's write scope, and no existing target asserts the shipped
#   curve through the scheduler (audio_effects_probe pins the two pure helpers
#   only). This script therefore compiles its own harness against the product
#   translation units; the linker stubs it needs are documented in
#   tools/audio_falloff_probe.cpp.
#
# LOCK
#   Takes no lock, exactly like build-target.sh: the verify driver owns the
#   single build lock and calls gates under it.
#
# EXIT
#   0 only when every case passes and the level column is carried; a tree that
#   still cuts at maxDistance (gain 0 at 2048 u / 4096 u) exits 1.
set -u
cd "$(dirname "$0")/.." || exit 1
OUT=.scratch/audio-falloff
mkdir -p "$OUT"
# cl drops .obj next to its working directory by default; keep them in OUT so a
# gate run cannot litter the repo root with untracked build leftovers.
OBJ="$OUT/obj"
mkdir -p "$OBJ"

. tools/tf2-toolchain.sh >/dev/null 2>&1
if [ $? -ne 0 ]; then
  echo "AUDIO-FALLOFF-CHECK=FAIL toolchain (tools/tf2-toolchain.sh)"
  exit 1
fi

DEFS="/DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS"
# The scheduled-sound level column only exists once the decoder's 9-bit
# soundlevel reaches the scheduler. The harness compiles either way and says
# AF_LEVEL=SKIP when it is absent; this gate counts SKIP as a FAILURE, so a
# tree that loses the column again cannot pass by silently skipping half the
# assertions.
if grep -q "soundLevel" native/include/audio_timeline.h; then
  DEFS="$DEFS /DAF_HAS_LEVEL=1"
fi

# Word splitting is the point: each define is a separate cl argument.
cl /nologo /std:c++17 /EHsc /W4 $DEFS /Fo"$(cygpath -m "$PWD/$OBJ/")" /I "$(cygpath -m "$PWD/native/include")" \
  "$(cygpath -m "$PWD/tools/audio_falloff_probe.cpp")" \
  "$(cygpath -m "$PWD/native/src/audio_timeline.cpp")" \
  "$(cygpath -m "$PWD/native/src/audio_player.cpp")" \
  /link winmm.lib /out:"$OUT/audio_falloff_probe.exe" > "$OUT/build.txt" 2>&1
BUILD_RC=$?
if [ "$BUILD_RC" -ne 0 ]; then
  echo "AUDIO-FALLOFF-CHECK=FAIL build rc=$BUILD_RC (see $OUT/build.txt)"
  tail -20 "$OUT/build.txt"
  exit 1
fi

"$OUT/audio_falloff_probe.exe" > "$OUT/probe.txt" 2>&1
PROBE_RC=$?
cat "$OUT/probe.txt"

CASES=$(grep -c "^AF_CASE " "$OUT/probe.txt")
FAILED=$(grep -c "result=FAIL" "$OUT/probe.txt")
CURVE=$(grep -c "^AF_CURVE=PASS" "$OUT/probe.txt")
LEVEL=$(grep -c "^AF_LEVEL=PASS" "$OUT/probe.txt")
SWITCH=$(awk '/switch-3600u/ && /result=PASS/ { n++ } END { print n + 0 }' "$OUT/probe.txt")

REASONS=""
if [ "$PROBE_RC" -ne 0 ]; then REASONS="$REASONS probe-exit=$PROBE_RC"; fi
if [ "$FAILED" -ne 0 ]; then REASONS="$REASONS cases-failed=$FAILED"; fi
if [ "$CURVE" -ne 1 ]; then REASONS="$REASONS curve-line-missing"; fi
if [ "$LEVEL" -ne 1 ]; then REASONS="$REASONS level-column-absent"; fi
if [ "$SWITCH" -ne 1 ]; then REASONS="$REASONS reference-switch-drifted"; fi
if [ "$CASES" -lt 13 ]; then REASONS="$REASONS cases=$CASES(want>=13)"; fi

if [ -z "$REASONS" ]; then
  echo "AUDIO-FALLOFF-CHECK=PASS cases=$CASES (shipped curve = Source 60dB/36u inverse-distance, reference switch intact)"
  exit 0
fi
echo "AUDIO-FALLOFF-CHECK=FAIL$REASONS"
grep "result=FAIL" "$OUT/probe.txt" | head -6
exit 1
