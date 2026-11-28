#!/usr/bin/env bash
# task-39: ONE run of the shipped binary's 19-column path (post move-parent fix).
# Bagel is the cheapest demo (~16 s) so the host lock is held as briefly as possible.
set -u
cd /d/TF2_Native_Worktrees/t105-wear39 || exit 1
BAGEL="D:/TF2_Demo_Player/testdata/demos/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem"
[ -f "$BAGEL" ] || { echo "PB19 missing demo"; exit 1; }
native/build-nmake/demo_open_probe.exe --scan --wearable-scan 100000 "$BAGEL" \
  > .scratch/pb19-bagel-100000.txt 2> .scratch/pb19-bagel-100000.err
rc=$?
echo "PB19 rc=$rc bytes=$(wc -c < .scratch/pb19-bagel-100000.txt) err_bytes=$(wc -c < .scratch/pb19-bagel-100000.err)"
exit "$rc"
