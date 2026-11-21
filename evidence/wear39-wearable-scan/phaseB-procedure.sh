#!/usr/bin/env bash
# task-39 phase B: the wearable gate itself.
# Two tick domains are asked, on purpose:
#   * the card's literal 600/3000/6000 -- these are DEMO ticks, and the entity
#     history is keyed by SERVER ticks, so they are expected to answer NOTHING;
#   * the same three positions mapped into the recording's own server-tick domain
#     (first packet server tick + demo tick), which is where the answer lives.
# Reporting only the second would hide that the card's numbers are off by the
# recording's clock offset; reporting only the first would answer nothing.
set -uo pipefail
WT=/d/TF2_Native_Worktrees/t105-wear39
cd "$WT" || exit 1
EXE=native/build-nmake/demo_open_probe.exe
OUT=.scratch/wearable-phaseB.txt
: > "$OUT"

STV="E:/demo测试/cp_process_f12/STV/1338f5de79ea343682c17dd514c980d9_matcha-20260927-1312-cp_process_f12.dem"
POV="E:/demo测试/cp_process_f12/POV/autorecord_2026-09-03_21-05-39.dem"
BAGEL="D:/TF2_Demo_Player/testdata/demos/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem"

one() { # one <label> <demo> <tick> <note>
  local label="$1" demo="$2" tick="$3" note="$4"
  local raw=".scratch/pb-${label}-${tick}.txt"
  local t0 t1
  t0=$(date +%s)
  "$EXE" --scan --wearable-scan "$tick" "$demo" > "$raw" 2>&1
  local rc=$?
  t1=$(date +%s)
  {
    printf 'ROW\t%s\t%s\t%s\trc=%s\tsecs=%s\n' "$label" "$tick" "$note" "$rc" "$((t1 - t0))"
    grep -o 'wearable_[a-z_]*=[^ ]*' "$raw" | tr '\n' ' '
    printf '\n'
    grep -c '^wearable' "$raw" | sed 's/^/rows=/'
  } >> "$OUT"
}

# --- STV (SourceTV, cp_process_f12): packets span server ticks 48845..169780 ---
one stv "$STV" 600  card-demo-tick
one stv "$STV" 3000 card-demo-tick
one stv "$STV" 6000 card-demo-tick
one stv "$STV" 49444 card-tick-mapped
one stv "$STV" 51844 card-tick-mapped
one stv "$STV" 54844 card-tick-mapped
one stv "$STV" 90000 mid
one stv "$STV" 169500 live-window

# --- POV (third-person, cp_process_f12): packets span 59563..336367 ---
one pov "$POV" 600  card-demo-tick
one pov "$POV" 3000 card-demo-tick
one pov "$POV" 6000 card-demo-tick
one pov "$POV" 60162 card-tick-mapped
one pov "$POV" 62562 card-tick-mapped
one pov "$POV" 65562 card-tick-mapped
one pov "$POV" 200000 mid

# --- bagel (SourceTV, koth_bagel_rc13): packets span 56148..129277 ---
one bagel "$BAGEL" 600  card-demo-tick
one bagel "$BAGEL" 3000 card-demo-tick
one bagel "$BAGEL" 6000 card-demo-tick
one bagel "$BAGEL" 56747 card-tick-mapped
one bagel "$BAGEL" 100000 mid

echo PHASEB-DONE >> "$OUT"
