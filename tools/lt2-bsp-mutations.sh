#!/usr/bin/env bash
# lt2-bsp-mutations.sh -- LT-2's four mutations, each applied to a real build,
# gated, then reverted byte-for-byte.
#
# WHAT A MUTATION IS FOR
#   A feature that cannot be made to fail is not demonstrated, only asserted. Each
#   mutation below breaks exactly one mechanism of the arm; the gate set must go
#   RED. The gate set is deliberately two-sided:
#     * tools/lt2-structural-probe.sh -- file:line anchors and their order
#       (catches M1, M3, M4 by construction);
#     * tools/lt2-bsp-capture.sh pair -- the A-column reading plus a pixel
#       comparison of the ON frame against the OFF frame at the same tick
#       (catches M1, M2, M3 by reading, M4 by pixels).
#   M4 is the reason the pair exists: deleting the cbuffer upload leaves
#   selected=4 in the capture line, so a reading-only gate reports a healthy arm
#   while the screen never receives it.
#
# REVERT IS NOT "git checkout"
#   The feature is uncommitted, so the tree's own content is the thing to restore.
#   Every mutation is reverted by the exact inverse edit, and the exe's sha256 is
#   compared with the pre-mutation one at the end; a mismatch fails the script
#   rather than leaving a silently mutated product.
#
# Usage: bash tools/lt2-bsp-mutations.sh [M1 M2 M3 M4]
# Exit: 0 every requested mutation was caught; 1 a mutation survived (or the tree
#       failed to come back); 2 environment.
set -uo pipefail
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

FRAME=native/src/native_renderer_frame.cpp
BSPCPP=native/src/bsp_map.cpp
EXE=native/build-lt2/tf2_demo_native.exe
OUT=.scratch/lt2-mut
mkdir -p "$OUT" || exit 2
[ -e "$EXE" ] || { echo "FATAL: build first ($EXE missing)" >&2; exit 2; }

. ./tools/tf2-toolchain.sh >/dev/null 2>&1 || { echo "FATAL: toolchain not found" >&2; exit 2; }

START_EXE=$(sha256sum "$EXE" | cut -d' ' -f1)
fail=0

mutate() { # mutate <old> <new> <path> ; exactly one occurrence
  python - "$1" "$2" "$3" <<'PY'
import sys
old, new, path = sys.argv[1], sys.argv[2], sys.argv[3]
text = open(path, encoding='utf-8', newline='').read()
count = text.count(old)
if count != 1:
    print(f"ANCHOR-BAD count={count} path={path}")
    sys.exit(9)
open(path, 'w', encoding='utf-8', newline='').write(text.replace(old, new, 1))
PY
}

build() { # build <tag>
  cmake --build native/build-lt2 --config Release --parallel 2 > "$OUT/build-$1.log" 2>&1
  local rc=$?
  local errs warns
  errs=$(grep -c ": error " "$OUT/build-$1.log")
  warns=$(grep -c ": warning " "$OUT/build-$1.log")
  echo "  build tag=$1 rc=$rc errors=$errs warnings=$warns"
  return $rc
}

gate() { # gate <tag> ; returns 0 if BOTH gates stayed green
  local tag="$1" prc crc
  bash tools/lt2-structural-probe.sh > "$OUT/probe-$tag.log" 2>&1; prc=$?
  bash tools/lt2-bsp-capture.sh pair "$tag" > "$OUT/capture-$tag.log" 2>&1; crc=$?
  echo "  gate tag=$tag structural_rc=$prc capture_rc=$crc"
  [ "$prc" -eq 0 ] && [ "$crc" -eq 0 ]
}

run_mutation() { # run_mutation <id> <path> <old> <new> <what it breaks>
  local id="$1" path="$2" old="$3" new="$4" what="$5"
  echo "== $id: $what  [$path]"
  if ! mutate "$old" "$new" "$path"; then
    echo "  ANCHOR-MISS $id -- tree unchanged"; fail=1; return
  fi
  local brc=0; build "$id" || brc=$?
  if [ "$brc" -ne 0 ]; then
    echo "  $id BUILD-BROKEN rc=$brc -- restoring; a broken build proves nothing"
    mutate "$new" "$old" "$path" || fail=1
    fail=1
    return
  fi
  if gate "$id"; then
    echo "  $id SURVIVED -- gates stayed green; the mutation is not caught"
    fail=1
  else
    echo "  $id KILLED"
  fi
  mutate "$new" "$old" "$path" || { echo "  REVERT-FAILED $id"; fail=1; }
}

M1_OLD='  if (!decodeLumpBytes(bytes, kLumpWorldLights, decoded)) return false;'
M1_NEW='  // M1: the lump decode call is deleted; decoded stays empty.
  (void)bytes;'

M2_OLD='        if (!(peak * ratio >= kBspWorldLightMin)) continue;'
M2_NEW='        // M2: the r_worldlightmin cull is neutralised to a zero threshold (the
        // constant stays referenced, so /WX stays clean): every record survives.
        if (!(peak * ratio >= kBspWorldLightMin * 0.0f)) continue;'

M3_OLD='      constexpr std::size_t kBspWorldLightCap = 4;'
M3_NEW='      constexpr std::size_t kBspWorldLightCap = 8;'

M4_OLD='    context_->UpdateSubresource(worldConstants_.Get(), 0, nullptr, &constants, 0, 0);'
M4_NEW='    // M4: the post-select cbuffer upload is deleted; the constants struct is
    // referenced so the build stays warning-free and only the upload is missing.
    (void)constants;'

run_for() {
  case "$1" in
    M1) run_mutation M1 "$BSPCPP" "$M1_OLD" "$M1_NEW" "the lump decode call (parsed reads 0)" ;;
    M2) run_mutation M2 "$FRAME" "$M2_OLD" "$M2_NEW" "the r_worldlightmin cull (kept == record count)" ;;
    M3) run_mutation M3 "$FRAME" "$M3_OLD" "$M3_NEW" "the Top-4 cap changed to 8 (selected > 4)" ;;
    M4) run_mutation M4 "$FRAME" "$M4_OLD" "$M4_NEW" "the post-select cbuffer upload (pixels never receive the arm)" ;;
    *)  echo "unknown mutation $1" >&2; return 1 ;;
  esac
}

if [ "$#" -gt 0 ]; then
  for id in "$@"; do run_for "$id" || fail=1; done
else
  for id in M1 M2 M3 M4; do run_for "$id" || fail=1; done
fi

echo "== restore"
build restore >/dev/null 2>&1
END_EXE=$(sha256sum "$EXE" | cut -d' ' -f1)
if [ "$START_EXE" = "$END_EXE" ]; then
  echo "  ok exe sha256 identical to pre-mutation: $START_EXE"
else
  echo "  FAIL exe sha256 changed: before=$START_EXE after=$END_EXE"; fail=1
fi
if [ -n "$(git status --porcelain -- "$FRAME" "$BSPCPP")" ]; then
  echo "  note: working tree still differs from git (expected: the feature is uncommitted)"
  git status --porcelain -- "$FRAME" "$BSPCPP" | sed 's/^/    /'
fi
if [ "$fail" -eq 0 ]; then echo "LT2-MUTATIONS=PASS"; exit 0; fi
echo "LT2-MUTATIONS=FAIL"
exit 1
