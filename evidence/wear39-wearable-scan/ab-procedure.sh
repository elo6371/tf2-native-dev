#!/usr/bin/env bash
# task-39 regression A/B: prove --scan bytes did not move because of the new switch.
# Builds the pre-change exe (HEAD content of the one edited file), then the current
# one, and compares both on the same demos. Runs INSIDE the host lock.
set -u
cd /d/TF2_Native_Worktrees/t105-wear39 || exit 1
OUT=.scratch/wearable-ab.txt
: > "$OUT"

STV="E:/demo测试/cp_process_f12/STV/1338f5de79ea343682c17dd514c980d9_matcha-20260927-1312-cp_process_f12.dem"
BAGEL="D:/TF2_Demo_Player/testdata/demos/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem"

echo "[1/4] save my version and restore HEAD version" | tee -a "$OUT"
cp native/tools/demo_open_probe.cpp .scratch/demo_open_probe.cpp.mine || exit 1
git checkout -- native/tools/demo_open_probe.cpp || exit 1
touch native/tools/demo_open_probe.cpp
bash build-target.sh demo_open_probe >> "$OUT" 2>&1
BASE_RC=$?
echo "base build rc=$BASE_RC" | tee -a "$OUT"
if [ "$BASE_RC" -ne 0 ]; then
  cp .scratch/demo_open_probe.cpp.mine native/tools/demo_open_probe.cpp
  exit 1
fi
cp native/build-nmake/demo_open_probe.exe .scratch/demo_open_probe.base.exe || exit 1

echo "[2/4] restore my version and rebuild" | tee -a "$OUT"
cp .scratch/demo_open_probe.cpp.mine native/tools/demo_open_probe.cpp || exit 1
touch native/tools/demo_open_probe.cpp
bash build-target.sh demo_open_probe >> "$OUT" 2>&1
NEW_RC=$?
echo "new build rc=$NEW_RC" | tee -a "$OUT"
[ "$NEW_RC" -ne 0 ] && exit 1

echo "[3/4] capture both exes on both demos" | tee -a "$OUT"
for tag in base new; do
  if [ "$tag" = base ]; then EXE=.scratch/demo_open_probe.base.exe; else EXE=native/build-nmake/demo_open_probe.exe; fi
  for demo in stv bagel; do
    case "$demo" in stv) D="$STV";; bagel) D="$BAGEL";; esac
    "$EXE" --scan "$D" > ".scratch/ab-$tag-$demo-scan.txt" 2>".scratch/ab-$tag-$demo-scan.err"
    echo "  $tag $demo scan rc=$?" | tee -a "$OUT"
    "$EXE" --scan --camera-track "$D" > ".scratch/ab-$tag-$demo-cam.txt" 2>".scratch/ab-$tag-$demo-cam.err"
    echo "  $tag $demo cam rc=$?" | tee -a "$OUT"
  done
done

echo "[4/4] compare" | tee -a "$OUT"
FAIL=0
for demo in stv bagel; do
  for sw in scan cam; do
    A=".scratch/ab-base-$demo-$sw.txt"; B=".scratch/ab-new-$demo-$sw.txt"
    AB=$(wc -c < "$A"); BB=$(wc -c < "$B")
    if cmp -s "$A" "$B"; then
      echo "IDENTICAL $demo $sw bytes=$AB" | tee -a "$OUT"
    else
      echo "DIFF $demo $sw base=$AB new=$BB" | tee -a "$OUT"
      FAIL=1
    fi
    echo "  md5 base=$(md5sum < "$A" | cut -d' ' -f1) new=$(md5sum < "$B" | cut -d' ' -f1)" | tee -a "$OUT"
    # a 'wearable' key must appear zero times without the new switch
    echo "  wearable_key_hits base=$(grep -c wearable "$A") new=$(grep -c wearable "$B")" | tee -a "$OUT"
  done
done
echo "AB_RESULT=$([ "$FAIL" -eq 0 ] && echo IDENTICAL || echo DIFFERENT)" | tee -a "$OUT"
exit "$FAIL"
