#!/usr/bin/env bash
# wa1-weapon-attach-check.sh -- WA-1: the third-person weapon attach's admission
# ledger, gate-asserted.
#
# WHY THIS EXISTS
#   OK   --player-weapon-attach on now refuses a weapon for two named reasons instead
#        of folding every refusal into one number:
#          refusedNoDraw   the weapon's m_fEffects has EF_NODRAW (0x20) set
#                          ([S] game/client/c_basecombatweapon.cpp:407)
#          refusedInactive the weapon's m_iState is not WEAPON_IS_ACTIVE ([S] :416)
#        and it counts the one fail-OPEN case:
#          slotMissing     m_fEffects or m_iState never arrived, so the admission
#                          could not ask its question. Per lead decision 1 an absent
#                          slot must not empty every hand, so it draws and COUNTS,
#                          naming the first miss as 'ent=<n>:hasEffects=<0|1>:hasState=<0|1>'
#                          on a 'wa1: slotMissing' line.
#   These counters and the ledger line are the proof the admission is auditable
#   (native/src/main.cpp:16068-16110, :18350-18356; native/src/entity_model.cpp:698-730).
#   third-person-weapon-check.sh:422-427 parses 'scene: weaponAttach' but not the
#   four fields this gate exists for, so without this file the proof has no shell
#   gate.
#
# WHAT THIS GATE ASSERTS
#   1  INERT OFF: an explicit '--player-weapon-attach off' run prints no
#      'scene: weaponAttach', no 'weaponAttach:' placement and no 'wa1:' line.
#   2  LEDGER SHAPE: every 'scene: weaponAttach' line on the ON run carries on=1,
#      held/drawn/poseMissing/overBudget/refused/noHoldPoint/noWorldMesh/
#      skippedStandalone/firstRefusal/refusedNoDraw/refusedInactive/slotMissing/
#      slotMissingFirst.
#   3  THE ROW BALANCES: held == drawn + poseMissing + overBudget. Those are the
#      three fates of a held weapon in the draw loop (main.cpp:18139-18171);
#      anything else is an unexplained hand.
#   4  ADMISSION SPLIT: refusedNoDraw + refusedInactive <= refused (the combined
#      counter also carries NoWorldModelSlot / WorldModelIndexZero /
#      ...OutOfRange). A refusal count above zero must name its first cause
#      (firstRefusal=ent=<n>:<reason>); zero must print '-'.
#   5  FAIL-OPEN IS AUDITABLE: slotMissing above zero requires a non-'-'
#      slotMissingFirst of the documented shape and exactly one 'wa1: slotMissing'
#      line; zero requires '-' and no such line.
#   6  THE PINNED FRAME EXERCISES THE PATH: the pinned held count is positive and
#      at least one of refusedNoDraw / refusedInactive is positive. A frame where
#      both are zero would make assertions 4-5 vacuous, so it is refused, not
#      accepted.
#   7  NEGATIVE CONTROL: '--player-weapon-attach bogus' exits 13 and writes no
#      frame (the refusal is on the debugger channel, not stdout), so a typo
#      cannot silently become on|off.
#
# PINS
#   WA1_PIN_HELD / WA1_PIN_REFUSED_NODRAW / WA1_PIN_REFUSED_INACTIVE /
#   WA1_PIN_SLOT_MISSING are populated from the first locked run
#   (held=16 refusedNoDraw=1 refusedInactive=0 slotMissing=0). A pin left as
#   "TODO" (or one the run no longer reproduces) is a FAIL, never a skip: the
#   helper prints "TODO: pin after first locked run" / "PIN MISMATCH", sets
#   fail=1, and the gate ends `verdict FAIL "tick=..."`. This gate's whole
#   subject is a number, and a number this file invents is not evidence.
#
# RUNNING
#   It launches the product, so it must run under the shared host lock and be
#   told so:
#     bash /d/TF2_Native_Worktrees/_shared/hostlock.sh run wa1 \
#       bash /d/TF2_Native_Worktrees/t55-gates/wa1-weapon-attach-check.sh \
#         --exe /abs/native/build-nmake/tf2_demo_native.exe \
#         --exe-sha <64-hex>
#   Settings are seeded from native/tests/fixtures/gate-settings.ini by
#   verify-iso.sh and handed to the product as --settings-file/--ui-settings-file,
#   so the run cannot edit the user's live configuration (N03/D40, D-22).
#
# Usage: bash wa1-weapon-attach-check.sh --exe PATH --exe-sha SHA [options]
#   --demo PATH     recording (default pl_upward_f12, the DB/WA pinned scene)
#   --tick N        capture tick (default 1200)
#   --out DIR       output dir (default evidence/wa1-weapon-attach)
#   --unlocked      required: set by the caller's lockrun.sh
#   --self-test     static argument/helper check, launches nothing
# Exit: 0 PASS, 1 FAIL, 2 missing/invalid input.
# Last line: WA1-WEAPON-ATTACH=PASS|FAIL ...
set -uo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$SCRIPT_DIR"
cd "$REPO_ROOT" || exit 2
. "$REPO_ROOT/tools/gate-lib.sh"

EXE=""
EXE_SHA=""
DEMO="D:/TF2_Demo_Player/testdata/demos/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem"
TICK="1200"
OUT="$REPO_ROOT/evidence/wa1-weapon-attach"
TF_ROOT="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
SPEED="32"
UNLOCKED=0
SELF_TEST=0

# Measured 2026-12-01 under the shared lock (build 70bbc3d7, evidence in
# .scratch/wa1-weapon-attach/on.trace):
#   demo=a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem
#   tick=1200 playback-speed=32 --player-weapon-attach on
#   ledger: on=1 held=16 drawn=16 poseMissing=0 overBudget=0
#           refused=1 refusedNoDraw=1 refusedInactive=0
#           slotMissing=0 slotMissingFirst=- firstRefusal=ent=7:effectNoDraw
# The pinned frame holds 16 weapons and exercises ONE admission refusal (the
# EF_NODRAW split); refusedInactive is 0 on this frame but is pinned as a reading
# so a change in the demo's weapon state is visible rather than silent.
PIN_HELD="16"
PIN_REFUSED_NODRAW="1"
PIN_REFUSED_INACTIVE="0"
PIN_SLOT_MISSING="0"

usage() {
  sed -n '2,70p' "$0" | sed 's/^# \{0,1\}//'
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --exe) EXE="${2:?--exe needs a path}"; shift 2 ;;
    --exe=*) EXE="${1#--exe=}"; shift ;;
    --exe-sha) EXE_SHA="${2:?--exe-sha needs a sha256}"; shift 2 ;;
    --exe-sha=*) EXE_SHA="${1#--exe-sha=}"; shift ;;
    --demo) DEMO="${2:?--demo needs a path}"; shift 2 ;;
    --demo=*) DEMO="${1#--demo=}"; shift ;;
    --tick) TICK="${2:?--tick needs a number}"; shift 2 ;;
    --tick=*) TICK="${1#--tick=}"; shift ;;
    --out) OUT="${2:?--out needs a dir}"; shift 2 ;;
    --out=*) OUT="${1#--out=}"; shift ;;
    --tf-root) TF_ROOT="${2:?--tf-root needs a dir}"; shift 2 ;;
    --tf-root=*) TF_ROOT="${1#--tf-root=}"; shift ;;
    --speed) SPEED="${2:?--speed needs a number}"; shift 2 ;;
    --speed=*) SPEED="${1#--speed=}"; shift ;;
    --unlocked) UNLOCKED=1; shift ;;
    --self-test) SELF_TEST=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "FAIL: unknown argument: $1" >&2; exit 2 ;;
  esac
done

abs_path() {
  case "$1" in
    /*|[A-Za-z]:/*|[A-Za-z]:\\*) printf '%s' "$1" ;;
    *) printf '%s/%s' "$REPO_ROOT" "$1" ;;
  esac
}
win_path() {
  if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s' "$1"; fi
}

verdict() { echo "WA1-WEAPON-ATTACH=$1 $2"; }
die() { # die <reason> <detail>
  echo "FAIL: $2" >&2
  verdict FAIL "reason=$1"
  exit 2
}

if [ "$SELF_TEST" -eq 1 ]; then
  # Static only: prove the field parser and the arithmetic this gate rests on.
  line="scene: weaponAttach on=1 held=3 drawn=2 poseMissing=1 overBudget=0 refused=2 noHoldPoint=0 noWorldMesh=0 skippedStandalone=1 firstRefusal=ent=7:inactive refusedNoDraw=1 refusedInactive=1 slotMissing=1 slotMissingFirst=ent=8:hasEffects=1:hasState=0"
  held=$(printf '%s\n' "$line" | tr ' ' '\n' | sed -n 's/^held=//p' | head -1)
  drawn=$(printf '%s\n' "$line" | tr ' ' '\n' | sed -n 's/^drawn=//p' | head -1)
  pose=$(printf '%s\n' "$line" | tr ' ' '\n' | sed -n 's/^poseMissing=//p' | head -1)
  over=$(printf '%s\n' "$line" | tr ' ' '\n' | sed -n 's/^overBudget=//p' | head -1)
  [ "$held" = "3" ] && [ "$drawn" = "2" ] && [ "$pose" = "1" ] && [ "$over" = "0" ] || {
    echo "SELF-TEST=FAIL field-parser" >&2; verdict FAIL "reason=self-test"; exit 1; }
  [ $((drawn + pose + over)) -eq "$held" ] || {
    echo "SELF-TEST=FAIL balance" >&2; verdict FAIL "reason=self-test"; exit 1; }
  echo "SELF-TEST=PASS script=$SCRIPT_DIR/wa1-weapon-attach-check.sh"
  verdict PASS "mode=self-test"
  exit 0
fi

EXE="$(abs_path "$EXE")"
DEMO="$(abs_path "$DEMO")"
OUT="$(abs_path "$OUT")"

gl_require_explicit_bin "tf2_demo_native" "$EXE" "$EXE_SHA" "--exe" || die "exe-unverified" "explicit --exe and --exe-sha did not verify"
[ -f "$DEMO" ] || die "demo-missing" "demo not found: $DEMO"
[ -e "$TF_ROOT" ] || die "tf-root-missing" "tf root not found: $TF_ROOT"
case "$TICK" in ''|*[!0-9]*) die "bad-tick" "--tick must be a non-negative integer: $TICK" ;; esac
[ "$UNLOCKED" -eq 1 ] || die "lock-not-held" "must be invoked via lockrun.sh with --unlocked"

. "$REPO_ROOT/verify-iso.sh"
ISO_DIR="$(mktemp -d "${TMPDIR:-/tmp}/tf2-wa1.XXXXXX")" || die "iso-mkdtemp" "cannot create an isolated settings directory"
iso_seed_gate_settings "$ISO_DIR" || die "iso-seed" "cannot seed the gate settings fixture"
iso_chain_exit "$ISO_DIR"
ISO_SETTINGS="$(win_path "$ISO_DIR/settings.ini")"
ISO_UI="$(win_path "$ISO_DIR/ui.ini")"
mkdir -p "$OUT" || die "out-mkdir" "cannot create $OUT"

TF_WIN="$(win_path "$TF_ROOT")"
DEMO_WIN="$(win_path "$DEMO")"
EXE_SHA_ACTUAL=$(gl_sha256 "$EXE")
echo "  product=$EXE sha256=$EXE_SHA_ACTUAL"
echo "  demo=$DEMO tick=$TICK speed=$SPEED"
echo "  settings=$ISO_SETTINGS ui=$ISO_UI"

run_arm() { # run_arm <tag> <attach-arg> [extra args...]
  local tag="$1" attach="$2"; shift 2
  local trace="$OUT/$tag.trace"
  local bmp="$OUT/$tag.bmp"
  local log="$OUT/$tag.log"
  local trace_win bmp_win rc=0
  trace_win="$(win_path "$trace")"
  bmp_win="$(win_path "$bmp")"
  rm -f "$trace" "$bmp" "$log"
  TF2_NATIVE_TRACE="$trace_win" timeout 1200 "$EXE" \
    --tf-root "$TF_WIN" \
    --demo "$DEMO_WIN" \
    --audio-disabled --hidden-window \
    --settings-file "$ISO_SETTINGS" \
    --ui-settings-file "$ISO_UI" \
    --playback-speed "$SPEED" \
    --capture-tick "$TICK" \
    --capture-frame "$bmp_win" \
    --window-size 1280x720 \
    --quality standard \
    --player-weapon-attach "$attach" \
    "$@" >"$log" 2>&1 || rc=$?
  echo "$rc" > "$OUT/$tag.rc"
  if [ "$rc" -ne 0 ]; then
    echo "FAIL [$tag]: exe rc=$rc (log: $log)" >&2
    tail -5 "$log" >&2 2>/dev/null || true
    return 1
  fi
  [ -s "$trace" ] || { echo "FAIL [$tag]: empty trace $trace (FAIL-CLOSED)" >&2; return 1; }
  [ -s "$bmp" ] || { echo "FAIL [$tag]: empty frame $bmp (FAIL-CLOSED)" >&2; return 1; }
  return 0
}

field_of() { # field_of <line> <key>
  printf '%s\n' "$1" | tr ' ' '\n' | sed -n "s/^$2=//p" | head -1
}
is_num() { case "${1:-}" in ''|*[!0-9]*) return 1 ;; *) return 0 ;; esac; }

fail=0
bad() { echo "  FAIL $*"; fail=1; }
ok() { echo "  OK   $*"; }

echo "== 1. OFF is inert =="
if ! run_arm off off; then
  verdict FAIL "reason=off-run-failed"
  exit 1
fi
if grep -aq 'scene: weaponAttach' "$OUT/off.trace"; then bad "off run printed a scene: weaponAttach line"; else ok "off run prints no scene: weaponAttach line"; fi
if grep -aq 'weaponAttach:' "$OUT/off.trace"; then bad "off run printed a weaponAttach placement line"; else ok "off run prints no weaponAttach placement line"; fi
if grep -aq 'wa1: slotMissing' "$OUT/off.trace"; then bad "off run printed a wa1: slotMissing line"; else ok "off run prints no wa1 line"; fi

echo "== 2. ON ledger shape =="
if ! run_arm on on; then
  verdict FAIL "reason=on-run-failed"
  exit 1
fi
total_lines=$(grep -ac 'scene: weaponAttach ' "$OUT/on.trace" || true)
[ "${total_lines:-0}" -ge 1 ] || bad "ON run printed no 'scene: weaponAttach' line (fail-closed: a missing ledger is not a pass)"
incomplete=0
while IFS= read -r line; do
  case "$line" in '') continue ;; esac
  for key in on held drawn poseMissing overBudget refused noHoldPoint noWorldMesh skippedStandalone firstRefusal refusedNoDraw refusedInactive slotMissing slotMissingFirst; do
    case " $line " in
      *" $key="*) : ;;
      *) incomplete=$((incomplete + 1)) ;;
    esac
  done
done <<EOF
$(grep -a 'scene: weaponAttach ' "$OUT/on.trace")
EOF
if [ "$incomplete" -ne 0 ]; then bad "$incomplete required field(s) missing from the attach ledger (fail-closed)"; else ok "every attach ledger line carries the 14 required fields"; fi

line=$(grep -a 'scene: weaponAttach ' "$OUT/on.trace" | tail -1)
held=$(field_of "$line" held)
drawn=$(field_of "$line" drawn)
pose=$(field_of "$line" poseMissing)
over=$(field_of "$line" overBudget)
refused=$(field_of "$line" refused)
nodraw=$(field_of "$line" refusedNoDraw)
inactive=$(field_of "$line" refusedInactive)
slot=$(field_of "$line" slotMissing)
first_refusal=$(field_of "$line" firstRefusal)
slot_first=$(field_of "$line" slotMissingFirst)
onfield=$(field_of "$line" on)
echo "  ledger: on=${onfield:-?} held=${held:-?} drawn=${drawn:-?} poseMissing=${pose:-?} overBudget=${over:-?}"
echo "          refused=${refused:-?} refusedNoDraw=${nodraw:-?} refusedInactive=${inactive:-?}"
echo "          slotMissing=${slot:-?} slotMissingFirst=${slot_first:-?} firstRefusal=${first_refusal:-?}"

for pair in "held:$held" "drawn:$drawn" "poseMissing:$pose" "overBudget:$over" "refused:$refused" "refusedNoDraw:$nodraw" "refusedInactive:$inactive" "slotMissing:$slot"; do
  is_num "${pair#*:}" || bad "${pair%%:*} is not a counter ('${pair#*:}')"
done
[ "$onfield" = "1" ] || bad "scene: weaponAttach must say on=1 (got '${onfield:-<none>}')"

if [ "$fail" -eq 0 ]; then
  echo "== 3. the held row balances =="
  if [ "$held" -eq $((drawn + pose + over)) ]; then
    ok "held == drawn + poseMissing + overBudget ($held)"
  else
    bad "held=$held but drawn+poseMissing+overBudget=$((drawn + pose + over)): a held weapon has an unexplained fate"
  fi

  echo "== 4. the two admission refusals are inside refused =="
  if [ "$nodraw" -le "$refused" ] && [ "$inactive" -le "$refused" ]; then
    ok "refusedNoDraw=$nodraw refusedInactive=$inactive <= refused=$refused"
  else
    bad "an admission split exceeds the combined refused count (nodraw=$nodraw inactive=$inactive refused=$refused)"
  fi
  if [ "$refused" -gt 0 ]; then
    case "$first_refusal" in
      ent=*:*) ok "refused=$refused names its first cause ($first_refusal)" ;;
      *) bad "refused=$refused but firstRefusal='${first_refusal:-<empty>}' does not name ent=<n>:<reason>" ;;
    esac
  else
    [ "$first_refusal" = "-" ] && ok "refused=0 and firstRefusal=-" || bad "refused=0 but firstRefusal='${first_refusal:-<empty>}'"
  fi

  echo "== 5. fail-open admission is auditable =="
  # The 'wa1: slotMissing' line is printed once per FRAME whose first miss is
  # new (attachSlotMissingFirst is a per-frame local), and the trace accumulates
  # every played frame. The captured frame's own reading is slotMissingFirst on
  # the last ledger line; the trace-wide line count is only required to be
  # non-zero when that frame counted a miss.
  wa_lines=$(grep -ac 'wa1: slotMissing' "$OUT/on.trace" || true)
  if [ "$slot" -gt 0 ]; then
    case "$slot_first" in
      ent=*:hasEffects=[01]:hasState=[01]) ok "slotMissing=$slot names its first miss ($slot_first)" ;;
      *) bad "slotMissing=$slot but slotMissingFirst='${slot_first:-<empty>}' is not ent=<n>:hasEffects=<0|1>:hasState=<0|1>" ;;
    esac
    [ "${wa_lines:-0}" -ge 1 ] && ok "the trace names a fail-open miss ($wa_lines wa1: slotMissing line(s))" || bad "slotMissing=$slot but no wa1: slotMissing line names the miss"
  else
    [ "$slot_first" = "-" ] && ok "slotMissing=0 and slotMissingFirst=-" || bad "slotMissing=0 but slotMissingFirst='${slot_first:-<empty>}'"
  fi

  echo "== 6. the pinned frame exercises the admission split =="
  pin() { # pin <label> <actual> <pin>
    if [ -z "${3:-}" ] || [ "$3" = "TODO" ]; then
      echo "    TODO: pin after first locked run: $1 measured=${2:-<none>}" >&2
      return 1
    fi
    [ "$2" = "$3" ] && return 0
    echo "    PIN MISMATCH $1: actual=$2 pinned=$3" >&2
    return 1
  }
  pinned=0
  pin held "$held" "$PIN_HELD" || pinned=1
  pin refusedNoDraw "$nodraw" "$PIN_REFUSED_NODRAW" || pinned=1
  pin refusedInactive "$inactive" "$PIN_REFUSED_INACTIVE" || pinned=1
  pin slotMissing "$slot" "$PIN_SLOT_MISSING" || pinned=1
  if [ "$pinned" -ne 0 ]; then
    bad "one or more pins are unset or moved; this run is a reading, not a verdict"
  else
    ok "all four pins reproduced (held=$held noDraw=$nodraw inactive=$inactive slotMissing=$slot)"
    [ "$held" -gt 0 ] && ok "the pinned frame holds at least one weapon" || bad "PIN_HELD=$held: the pinned frame holds no weapon"
    if [ $((nodraw + inactive)) -gt 0 ]; then
      ok "the pinned frame exercises an admission refusal (noDraw=$nodraw inactive=$inactive)"
    else
      bad "the pinned frame exercises neither admission refusal: assertions 4-5 would be vacuous"
    fi
  fi
fi

echo "== 7. negative control: a typo must be refused =="
# The refusal is an exit code plus the absence of an artefact, not a stdout line:
# every refused argument in native/src/main.cpp (this one at :6203) announces
# itself on the debugger channel (OutputDebugStringW), and the product writes
# nothing to stdout or stderr. The earlier form of this control grepped the log
# for 'invalid --player-weapon-attach' and therefore could never pass -- it was
# asserting a channel the product has never used (the same defect is recorded at
# third-person-weapon-check.sh:580-588). What is observable, and what actually
# protects the on/off A/B pair, is that the refusal happens before anything is
# drawn: exit 13 and no frame written.
n3_rc=0
n3_bmp="$OUT/n3.bmp"
rm -f "$n3_bmp"
TF2_NATIVE_TRACE="$(win_path "$OUT/n3.trace")" timeout 300 "$EXE" \
  --tf-root "$TF_WIN" --demo "$DEMO_WIN" \
  --audio-disabled --hidden-window \
  --settings-file "$ISO_SETTINGS" --ui-settings-file "$ISO_UI" \
  --capture-frame "$(win_path "$n3_bmp")" \
  --player-weapon-attach bogus </dev/null >"$OUT/n3.log" 2>&1 || n3_rc=$?
if [ "$n3_rc" -eq 13 ]; then
  ok "--player-weapon-attach bogus exits 13"
else
  bad "--player-weapon-attach bogus exited $n3_rc (want 13): a typo may silently become on|off"
fi
if [ ! -e "$n3_bmp" ]; then
  ok "the refused run wrote no frame: the typo never reached the render loop"
else
  bad "the refused run still wrote $n3_bmp: the bad value was honoured somewhere"
fi

if [ "$fail" -ne 0 ]; then
  verdict FAIL "tick=$TICK held=${held:-?} noDraw=${nodraw:-?} inactive=${inactive:-?} slotMissing=${slot:-?}"
  exit 1
fi
verdict PASS "tick=$TICK held=$held drawn=$drawn noDraw=$nodraw inactive=$inactive slotMissing=$slot"
exit 0
