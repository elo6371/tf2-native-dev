#!/usr/bin/env bash
# assertion-selftest.sh -- T31: exercise verify-audio-content.sh's 3/5 and 5/5
# assertion functions against synthetic traces, without the product or a demo.
#
# WHY THIS EXISTS
#   T26 changed the default falloff to a level-aware inverse-distance model that
#   never hard-silences a resolved event. That turns the pinned cp_well MP3 event
#   at tick 4650 from "inaudible" into "skipped" (null sink) / "played" (device).
#   verify-audio-content.sh's pins and mutation flips were updated to match, but
#   the pinned recording autorecord_2026-07-16_12-41-25.dem is absent from this
#   machine, so the gate itself cannot run here (NOT RUN, see the T31 report).
#
#   What CAN be proven without the recording is the assertion layer: feed the
#   gate's own functions (extracted from the live script, not copied) traces that
#   encode (a) the new model's expected output and (b) the old model's output,
#   and require green in case (a) and red in case (b), plus red for every flip in
#   the gate's mutation list. This is a self-test of the gate, not of the product:
#   it says the updated checks discriminate, and does not claim the product was
#   observed producing them (that stays NOT RUN).
#
# Usage: bash evidence/t31-audio-content/assertion-selftest.sh
# Exit:  0 = every case behaved, 1 = at least one did not.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2
SCRIPT=verify-audio-content.sh
MAP=evidence/t31-audio-content/content-well.tsv
[ -s "$SCRIPT" ] || { echo "SELFTEST=FAIL (missing $SCRIPT)"; exit 2; }
[ -s "$MAP" ] || { echo "SELFTEST=FAIL (missing $MAP)"; exit 2; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# ---------------------------------------------------------------- extract the gate
# The functions are copied out of the live script by name so this self-test can
# never drift from it: if the gate stops defining one of them, extraction is empty
# and every case below fails loudly.
extract_fn() { # extract_fn <name> <out-file>
  awk -v name="$1" '
    index($0, name "() {") == 1 { printing = 1 }
    printing { print }
    printing && $0 == "}" { exit }
  ' "$SCRIPT" >> "$2"
}
LIB="$WORK/lib.sh"
: > "$LIB"
for fn in fld jval mp3_core_rows mp3_segments trace_window_hidden null_checks device_checks; do
  extract_fn "$fn" "$LIB"
done
# say_ok/say_bad live in the gate but are one-liners; the counters are redefined
# here because the gate resets them around each mutation.
ok=0
bad=0
say_ok() { ok=$((ok + 1)); }
say_bad() { bad=$((bad + 1)); echo "    red: $1"; }
. "$LIB"

# The pins are read out of the gate, not restated: a self-test with its own copy
# of the pins would pass while the gate's pins were wrong. sed's range form prints
# one line when the pin is single-line and two when it is wrapped.
eval "$(sed -n "/^EXPECTED_NULL_SEGMENTS='/,/'$/p" "$SCRIPT")"
eval "$(sed -n "/^EXPECTED_DEVICE_SEGMENTS='/,/'$/p" "$SCRIPT")"
[ -n "$EXPECTED_NULL_SEGMENTS" ] && [ -n "$EXPECTED_DEVICE_SEGMENTS" ] \
  || { echo "SELFTEST=FAIL (cannot read the pins out of $SCRIPT)"; exit 2; }

# ---------------------------------------------------------------- fixtures
# Traces are trimmed to the lines the two checkers read: the window line, the
# mode/audio summaries, and the two per-event MP3 records. Field names and shapes
# are copied from the tracked captures in evidence/t31-audio-content/.
cat > "$WORK/null-new.txt" <<'EOF'
0.0 mode: window_created=1 window_visible=0 hidden=1 audio_mode=disabled
1.0 mode: summary window_created=1 window_visible=0 audio_mode=disabled audio_device_opened=0 audio_device_open_attempts=0 audio_device_opens_ok=0 events_seen=3501 events_played=0 events_skipped=3222 events_missing=279 drawn=4144 capture_written=1 metrics_written=0 exit=0
1.0 audio: summary soundEventsRead=5080 soundEventsScheduled=4989 soundEventsPlayed=0 soundEventsSkippedVoice=127 soundEventsMissingResource=279 firstPacketTick=77346 soundOriginTick=0 reverseRecoveries=0 duplicateTicks=2147 soundEventsMp3Seen=2 soundEventsMp3Played=0 soundEventsMp3Skipped=2 soundEventsMp3Failed=0 soundEventsMp3Inaudible=0 soundEventsInaudible=0
58759.3 audio: mp3 tick=4650 index=6615 name=ambient_mp3/water/water_splash1.mp3 pcmBytes=122112 rate=44100 channels=1 bits=16 seconds=1.384 outcome=skipped
92845.3 audio: mp3 tick=7675 index=6616 name=ambient_mp3/water/water_splash2.mp3 pcmBytes=140544 rate=44100 channels=1 bits=16 seconds=1.593 outcome=skipped
EOF
cat > "$WORK/device-new.txt" <<'EOF'
0.0 mode: window_created=1 window_visible=0 hidden=1 audio_mode=device
1.0 mode: summary window_created=1 window_visible=0 audio_mode=device audio_device_opened=3095 audio_device_open_attempts=3095 audio_device_opens_ok=3095 events_seen=3501 events_played=3095 events_skipped=127 events_missing=279 drawn=4208 capture_written=1 metrics_written=0 exit=0
1.0 audio: summary soundEventsRead=5080 soundEventsScheduled=4989 soundEventsPlayed=3095 soundEventsSkippedVoice=127 soundEventsMissingResource=279 firstPacketTick=77346 soundOriginTick=0 reverseRecoveries=0 duplicateTicks=1621 soundEventsMp3Seen=2 soundEventsMp3Played=2 soundEventsMp3Skipped=0 soundEventsMp3Failed=0 soundEventsMp3Inaudible=0 soundEventsInaudible=0
62502.5 audio: mp3 tick=4650 index=6615 name=ambient_mp3/water/water_splash1.mp3 pcmBytes=122112 rate=44100 channels=1 bits=16 seconds=1.384 outcome=played
99301.3 audio: mp3 tick=7675 index=6616 name=ambient_mp3/water/water_splash2.mp3 pcmBytes=140544 rate=44100 channels=1 bits=16 seconds=1.593 outcome=played
EOF
# The pre-T26 output, reproduced from the tracked captures: the far event was
# hard-silenced by the 2048-unit clamp. The updated gate must reject this.
cat > "$WORK/null-old.txt" <<'EOF'
0.0 mode: window_created=1 window_visible=0 hidden=1 audio_mode=disabled
1.0 mode: summary window_created=1 window_visible=0 audio_mode=disabled audio_device_opened=0 audio_device_open_attempts=0 audio_device_opens_ok=0 events_seen=3501 events_played=0 events_skipped=1955 events_missing=1546 drawn=4144 capture_written=1 metrics_written=0 exit=0
1.0 audio: summary soundEventsRead=5080 soundEventsScheduled=4989 soundEventsPlayed=0 soundEventsSkippedVoice=127 soundEventsMissingResource=1546 firstPacketTick=77346 soundOriginTick=0 reverseRecoveries=0 duplicateTicks=2147 soundEventsMp3Seen=2 soundEventsMp3Played=0 soundEventsMp3Skipped=1 soundEventsMp3Failed=0 soundEventsMp3Inaudible=1 soundEventsInaudible=1267
58759.3 audio: mp3 tick=4650 index=6615 name=ambient_mp3/water/water_splash1.mp3 pcmBytes=122112 rate=44100 channels=1 bits=16 seconds=1.384 outcome=inaudible
92845.3 audio: mp3 tick=7675 index=6616 name=ambient_mp3/water/water_splash2.mp3 pcmBytes=140544 rate=44100 channels=1 bits=16 seconds=1.593 outcome=skipped
EOF
cat > "$WORK/device-old.txt" <<'EOF'
0.0 mode: window_created=1 window_visible=0 hidden=1 audio_mode=device
1.0 mode: summary window_created=1 window_visible=0 audio_mode=device audio_device_opened=1828 audio_device_open_attempts=1828 audio_device_opens_ok=1828 events_seen=3501 events_played=1828 events_skipped=127 events_missing=1546 drawn=4208 capture_written=1 metrics_written=0 exit=0
1.0 audio: summary soundEventsRead=5080 soundEventsScheduled=4989 soundEventsPlayed=1828 soundEventsSkippedVoice=127 soundEventsMissingResource=1546 firstPacketTick=77346 soundOriginTick=0 reverseRecoveries=0 duplicateTicks=1621 soundEventsMp3Seen=2 soundEventsMp3Played=1 soundEventsMp3Skipped=0 soundEventsMp3Failed=0 soundEventsMp3Inaudible=1 soundEventsInaudible=1267
62502.5 audio: mp3 tick=4650 index=6615 name=ambient_mp3/water/water_splash1.mp3 pcmBytes=122112 rate=44100 channels=1 bits=16 seconds=1.384 outcome=inaudible
99301.3 audio: mp3 tick=7675 index=6616 name=ambient_mp3/water/water_splash2.mp3 pcmBytes=140544 rate=44100 channels=1 bits=16 seconds=1.593 outcome=played
EOF

# ---------------------------------------------------------------- cases
pass=0
fail=0
report() { # report <name> <expect green|red> <bad-count>
  local name="$1" want="$2" seen="$3"
  if [ "$want" = "green" ] && [ "$seen" -eq 0 ]; then
    pass=$((pass + 1)); printf '  CASE=PASS %-24s green as expected\n' "$name"
  elif [ "$want" = "red" ] && [ "$seen" -ge 1 ]; then
    pass=$((pass + 1)); printf '  CASE=PASS %-24s red as expected (%s assertions)\n' "$name" "$seen"
  else
    fail=$((fail + 1)); printf '  CASE=FAIL %-24s wanted %s, got bad=%s\n' "$name" "$want" "$seen"
  fi
}
run_null() { # run_null <trace> -> bad count on stdout
  ok=0; bad=0
  null_checks "selftest" "$1" "$MAP" >> "$WORK/last.log" 2>&1
  printf '%s' "$bad"
}
run_device() { # run_device <device-trace> <null-trace> -> bad count
  ok=0; bad=0
  device_checks "selftest" "$1" "$2" "$MAP" >> "$WORK/last.log" 2>&1
  printf '%s' "$bad"
}
run_mutation() { # run_mutation <name> <trace> <sed-expr> <null|device>
  local name="$1" src="$2" expr="$3" mode="$4" copy="$WORK/mut-$1.txt" seen
  cp "$src" "$copy"
  sed -i "$expr" "$copy"
  if cmp -s "$src" "$copy"; then
    fail=$((fail + 1)); printf '  CASE=FAIL %-24s the perturbation changed nothing\n' "$name"
    return
  fi
  if [ "$mode" = "null" ]; then seen=$(run_null "$copy"); else seen=$(run_device "$copy" "$WORK/null-new.txt"); fi
  report "$name" red "$seen"
}

echo "=== T31 assertion self-test: the gate's own 3/5 and 5/5 checks ==="
report "null-new-model" green "$(run_null "$WORK/null-new.txt")"
report "device-new-model" green "$(run_device "$WORK/device-new.txt" "$WORK/null-new.txt")"
report "null-old-model-rejected" red "$(run_null "$WORK/null-old.txt")"
report "device-old-model-rejected" red "$(run_device "$WORK/device-old.txt" "$WORK/null-old.txt")"

echo
echo "=== the gate's mutation list, applied to the new-model traces ==="
run_mutation null-outcome          "$WORK/null-new.txt" 's/outcome=skipped/outcome=played/' null
run_mutation null-far-silenced     "$WORK/null-new.txt" 's/seconds=1.384 outcome=skipped/seconds=1.384 outcome=inaudible/' null
run_mutation null-skips            "$WORK/null-new.txt" 's/soundEventsMp3Skipped=2/soundEventsMp3Skipped=1/' null
run_mutation null-inaudible-count  "$WORK/null-new.txt" 's/soundEventsMp3Inaudible=0/soundEventsMp3Inaudible=1/' null
run_mutation null-plays            "$WORK/null-new.txt" 's/soundEventsMp3Played=0/soundEventsMp3Played=1/' null
run_mutation null-bytes            "$WORK/null-new.txt" 's/pcmBytes=122112/pcmBytes=1/' null
run_mutation null-attempts         "$WORK/null-new.txt" 's/audio_device_open_attempts=0/audio_device_open_attempts=1/' null
run_mutation null-hidden           "$WORK/null-new.txt" 's/hidden=1/hidden=0/' null
run_mutation device-outcome        "$WORK/device-new.txt" 's/outcome=played/outcome=skipped/' device
run_mutation device-far-silenced   "$WORK/device-new.txt" 's/seconds=1.384 outcome=played/seconds=1.384 outcome=inaudible/' device
run_mutation device-mp3played      "$WORK/device-new.txt" 's/soundEventsMp3Played=2/soundEventsMp3Played=1/' device
run_mutation device-opens          "$WORK/device-new.txt" 's/audio_device_opens_ok=[0-9]*/audio_device_opens_ok=0/' device
run_mutation device-attempts       "$WORK/device-new.txt" 's/audio_device_open_attempts=[0-9]*/audio_device_open_attempts=0/' device

echo
echo "cases_ok=$pass cases_bad=$fail"
if [ "$fail" -eq 0 ]; then
  echo "ASSERTION-SELFTEST=PASS cases=$((pass + fail))"
  exit 0
fi
echo "ASSERTION-SELFTEST=FAIL cases=$((pass + fail))"
exit 1
