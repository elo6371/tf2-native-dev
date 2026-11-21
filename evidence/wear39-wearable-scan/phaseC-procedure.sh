#!/usr/bin/env bash
# task-39 phase C: drill into a few of the wearable entities phase B found, plus the
# player that owns them. Two questions the summary counters cannot answer:
#   1. is m_nModelIndex really absent, or present-and-zero? A wearable whose index
#      slot never arrives and one whose index is the 0 sentinel are different
#      data-quality stories for task-40.
#   2. what else does the entity carry that a bone merge would need?
set -uo pipefail
WT=/d/TF2_Native_Worktrees/t105-wear39
cd "$WT" || exit 1
EXE=native/build-nmake/demo_open_probe.exe
OUT=.scratch/wearable-phaseC.txt
: > "$OUT"

STV="E:/demo测试/cp_process_f12/STV/1338f5de79ea343682c17dd514c980d9_matcha-20260927-1312-cp_process_f12.dem"

dump() { # dump <label> <entity> <tick> <demo>
  local label="$1" entity="$2" tick="$3" demo="$4"
  local raw=".scratch/pc-${label}.txt"
  "$EXE" --scan --props "$entity" --snapshot "$tick" "$demo" > "$raw" 2>&1
  printf 'DUMP\t%s\tentity=%s\ttick=%s\trc=%s\n' "$label" "$entity" "$tick" "$?" >> "$OUT"
  grep -E '^props' "$raw" >> "$OUT"
  grep -iE '^prop.*(modelindex|itemdef|owner|moveparent|parentattach|vecorigin|angrotation|sequence|cycle|classname|collision|effect|skin|bodygroup)' "$raw" >> "$OUT"
  printf '\n' >> "$OUT"
}

# 373 = CTFWearable with no path, 429 = CTFWearableVM with a path, 431 = CTFWearable with a path.
dump wear-373 373 169500 "$STV"
dump wear-429 429 169500 "$STV"
dump wear-431 431 169500 "$STV"
# The owner of 373/431 is entity 2; read the player too, because the bone merge in
# task-41 needs the owner's per-tick bone matrices to exist at the same tick.
dump owner-2 2 169500 "$STV"
echo PHASEC-DONE >> "$OUT"
