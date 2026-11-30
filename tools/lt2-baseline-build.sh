#!/usr/bin/env bash
# lt2-baseline-build.sh -- build the PRE-LT-2 exe, i.e. the product the OFF column
# must be byte-identical to.
#
# WHY A SECOND BUILD AND NOT A SECOND WORKTREE
#   The acceptance column for OFF is "identical to the pre-implementation build",
#   so the comparison needs an exe without the feature. The feature is uncommitted
#   in this worktree, so this script stashes exactly the six touched files, builds
#   pristine HEAD into native/build-base, and pops the stash again. No second
#   worktree: this host's D: is the only large volume and the other agents' trees
#   live there too.
#
# SAFETY
#   The stash is popped by a trap on the way out, whether the build succeeded,
#   failed or was interrupted, and the sha256 of all six files is compared
#   afterwards. A pop failure is a hard error, never a silent skip.
#
# Usage: bash tools/lt2-baseline-build.sh
# Exit: 0 baseline exe built and the working tree restored; 1 otherwise.
set -uo pipefail
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

FILES='native/src/main_cli.h native/include/native_renderer.h native/include/bsp_map.h native/src/bsp_map.cpp native/src/main.cpp native/src/native_renderer_frame.cpp'
BASE=native/build-base
EXE="$BASE/tf2_demo_native.exe"
OUT=.scratch/lt2-baseline
mkdir -p "$OUT" || exit 2

. ./tools/tf2-toolchain.sh >/dev/null 2>&1 || { echo "FATAL: toolchain not found" >&2; exit 2; }

sha_now() { sha256sum $FILES | sort; }
sha_now > "$OUT/before.txt"

STASHED=0
POPPED=0
restore() {
  if [ "$STASHED" -eq 1 ] && [ "$POPPED" -eq 0 ]; then
    echo "== restoring the feature (git stash pop)"
    if git stash pop > "$OUT/stash-pop.log" 2>&1; then
      POPPED=1
      echo "  ok stash popped"
    else
      echo "  FATAL: git stash pop failed; the feature is still in the stash list"
      sed 's/^/    /' "$OUT/stash-pop.log"
      return 1
    fi
    sha_now > "$OUT/after.txt"
    if cmp -s "$OUT/before.txt" "$OUT/after.txt"; then
      echo "  ok all six files byte-identical to before the stash"
    else
      echo "  FAIL file shas changed across the stash round trip"
      diff "$OUT/before.txt" "$OUT/after.txt" | sed 's/^/    /'
      return 1
    fi
  fi
  return 0
}
trap 'restore || exit 1' EXIT

echo "== stash the feature ($(git rev-parse --short HEAD))"
if ! git stash push -m lt2-baseline -- $FILES > "$OUT/stash-push.log" 2>&1; then
  echo "  FATAL: git stash push failed"; sed 's/^/    /' "$OUT/stash-push.log"; exit 1
fi
STASHED=1
# -uno: build directories (native/build-lt2, native/build-base) are untracked by
# design and are not part of "is the source tree pristine".
DIRTY=$(git status --porcelain -uno -- native)
if [ -n "$DIRTY" ]; then
  echo "  FAIL native/ is not pristine after the stash:"; printf '%s\n' "$DIRTY" | sed 's/^/    /'; exit 1
fi
echo "  ok native/ pristine -- this is the pre-LT-2 tree"

echo "== configure $BASE"
cmake -S native -B "$BASE" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl > "$OUT/cmake.log" 2>&1
CMAKE_RC=$?
echo "  CMAKE_RC=$CMAKE_RC"

echo "== build $BASE"
cmake --build "$BASE" --config Release --parallel 2 > "$OUT/build.log" 2>&1
BUILD_RC=$?
ERRS=$(grep -c ": error " "$OUT/build.log")
WARNS=$(grep -c ": warning " "$OUT/build.log")
EXES=0
[ -d "$BASE" ] && EXES=$(ls -1 "$BASE"/*.exe 2>/dev/null | wc -l)
echo "  BUILD_RC=$BUILD_RC errors=$ERRS warnings=$WARNS exes=$EXES"
if [ "$ERRS" -ne 0 ]; then grep -m5 ": error " "$OUT/build.log" | sed 's/^/    /'; fi

restore || exit 1
trap - EXIT

if [ ! -e "$EXE" ]; then echo "LT2-BASELINE=FAIL (no exe at $EXE)"; exit 1; fi
BASESHA=$(sha256sum "$EXE" | cut -d' ' -f1)
echo "  baseline exe sha256=$BASESHA"
if [ "$BUILD_RC" -ne 0 ] || [ "$ERRS" -ne 0 ] || [ "$WARNS" -ne 0 ] || [ "$EXES" -ne 63 ]; then
  echo "LT2-BASELINE=FAIL rc=$BUILD_RC errors=$ERRS warnings=$WARNS exes=$EXES"; exit 1
fi
echo "LT2-BASELINE=PASS exe=$EXE sha256=$BASESHA"
exit 0
