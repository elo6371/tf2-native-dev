#!/usr/bin/env bash
# task-39: reconfirm the four A/B comparisons on the COMMITTED binary.
# The A/B dumps in this directory were produced at 20:02-20:05 by the pre-parent-fix
# build; the committed source carries one later fix (:1570-1578) that lives INSIDE
# the "if (wearableTick >= 0)" block. Re-running the committed exe proves the four
# §2.6 byte counts still hold for the binary that actually ships.
set -u
cd /d/TF2_Native_Worktrees/t105-wear39 || exit 1
OUT=.scratch/wear-committed-ab.txt
: > "$OUT"
EXE=native/build-nmake/demo_open_probe.exe
STV="E:/demo测试/cp_process_f12/STV/1338f5de79ea343682c17dd514c980d9_matcha-20260927-1312-cp_process_f12.dem"
BAGEL="D:/TF2_Demo_Player/testdata/demos/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem"
echo "exe=$(pwd)/$EXE" | tee -a "$OUT"
sha256sum "$EXE" | tee -a "$OUT"
for demo in stv bagel; do
  case "$demo" in stv) D="$STV";; bagel) D="$BAGEL";; esac
  "$EXE" --scan "$D" > ".scratch/ab-committed-$demo-scan.txt" 2>".scratch/ab-committed-$demo-scan.err"
  echo "  committed $demo scan rc=$?" | tee -a "$OUT"
  "$EXE" --scan --camera-track "$D" > ".scratch/ab-committed-$demo-cam.txt" 2>".scratch/ab-committed-$demo-cam.err"
  echo "  committed $demo cam rc=$?" | tee -a "$OUT"
done
FAIL=0
for demo in stv bagel; do
  for sw in scan cam; do
    A=".scratch/ab-new-$demo-$sw.txt"; B=".scratch/ab-committed-$demo-$sw.txt"
    AB=$(wc -c < "$A"); BB=$(wc -c < "$B")
    if cmp -s "$A" "$B"; then
      echo "IDENTICAL $demo $sw bytes=$BB" | tee -a "$OUT"
    else
      echo "DIFF $demo $sw ab-new=$AB committed=$BB" | tee -a "$OUT"; FAIL=1
    fi
    echo "  md5 ab-new=$(md5sum < "$A" | cut -d' ' -f1) committed=$(md5sum < "$B" | cut -d' ' -f1)" | tee -a "$OUT"
    echo "  wearable_key_hits committed=$(grep -c wearable "$B")" | tee -a "$OUT"
  done
done
echo "COMMITTED_AB_RESULT=$([ "$FAIL" -eq 0 ] && echo IDENTICAL || echo DIFFERENT)" | tee -a "$OUT"
exit "$FAIL"
