#!/usr/bin/env bash
# task-39 phase A: one scan per demo. Answers two questions before the gate is
# asked anything: what server-tick domain does this recording run in (packet
# server-tick endpoints), and how much of it can the entity history answer.
set -uo pipefail
WT=/d/TF2_Native_Worktrees/t105-wear39
cd "$WT" || exit 1
EXE=native/build-nmake/demo_open_probe.exe
OUT=.scratch/wearable-phaseA.txt
: > "$OUT"

STV="E:/demo测试/cp_process_f12/STV/1338f5de79ea343682c17dd514c980d9_matcha-20260927-1312-cp_process_f12.dem"
POV="E:/demo测试/cp_process_f12/POV/autorecord_2026-09-03_21-05-39.dem"
BAGEL="D:/TF2_Demo_Player/testdata/demos/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem"

one() { # one <label> <demo>
  local label="$1" demo="$2"
  local raw=".scratch/pa-${label}.txt"
  "$EXE" --scan "$demo" > "$raw" 2>&1
  local rc=$?
  {
    printf 'DEMO\t%s\trc=%s\n' "$label" "$rc"
    grep -o 'recording=[A-Za-z]*' "$raw" | head -1
    grep -o ' map=[^ ]*' "$raw" | head -1
    grep -o ' packets=[0-9]*' "$raw" | head -1
    grep -o ' ticks=[0-9]*' "$raw" | head -1
    grep -o 'entity_history_[a-z_]*=[-0-9]*' "$raw" | sort -u
    grep -o 'packet_server_first5=[^ ]*' "$raw"
    grep -o 'packet_server_last5=[^ ]*' "$raw"
    grep -o 'server_tick_at_[0-9]*=[-0-9]*' "$raw"
  } >> "$OUT"
  printf '\n' >> "$OUT"
}

one stv "$STV"
one pov "$POV"
one bagel "$BAGEL"
echo PHASEA-DONE >> "$OUT"
