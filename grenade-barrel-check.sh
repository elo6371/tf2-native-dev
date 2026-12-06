#!/usr/bin/env bash
# grenade-barrel-check.sh -- the grenade launcher's procedural drum on the replay
# clock (Source tf_weapon_grenadelauncher.cpp:635-698).
#
# THE DEFECT THIS GATE PINS
#   Source rotates the grenade launcher's drum by a Hermite spline keyed on the
#   time since m_iGoalTube was written, applied to the barrel bone of the
#   sequence pose. A player that merges the weapon skeleton from the entity's own
#   model but never applies that rotation draws a drum frozen at whatever pose
#   the model file holds -- a launcher that fires six grenades and never turns.
#   The rotation is invisible in any single frame: it is a 0.2666 s (18 tick at
#   66.67 tps) window whose whole job is to move, so the gate asserts the curve,
#   the settled angle, and a picture pair, not just "a bone was touched".
#
# WHAT IT ASSERTS
#   A1 the module's own reading (probe --grenade-barrel-selftest, 27 checks):
#      spline endpoints/overshoot, base = 60 deg per tube, the blend closes on
#      the goal, a rewound clock clamps to the window start, and every refusal
#      leaves the matrices untouched.
#   A2 the demo's own tubes (probe --scan --tube-census): entity 289 is a
#      CTFGrenadeLauncher with 5 current / 5 goal writes, 4 unequal rows and 4
#      transitions; every transition's base is 60 * m_iCurrentTube, every peak is
#      63.407 deg (the 63.546 control point doing its job), every settle is at
#      step 18, and the 5->0 wrap climbs past 360 and lands on exactly 0.000 --
#      which is what proves the base is 60 * tube and not a running accumulator.
#   A3 the product, at play tick 10428 on koth_bagel_rc11 POV testdemo111: the
#      weapon body is the stock c_grenadelauncher (entity 289), the merge produces
#      7 bones, and the barrel read is
#      "vmBarrel entity=289 bone=3 tube=4 goal=4 angle=240.000 settled=1
#       applied=1 rotated=1 reason=settled" -- one bone rotated, the frame clean.
#   A4 the picture: two --viewmodel-barrel on runs are the same bytes at 1280x720
#      (determinism), and on against off differ (the drum really moved the
#      pixels). The off run emits the vmBarrel line zero times, so "off draws no
#      barrel reading" is a count, not an opinion.
#   A5 the sparse-checkpoint honesty: this demo resolves entity snapshots to
#      checkpoints thousands of ticks apart (measured: 12249 for a 10428 request
#      under the archived history), so a capture at 10428 shows frames BEFORE the
#      barrel props exist (reason=barrel-props-missing) and frames after. The gate
#      asserts both readings rather than pretending the blend window was caught:
#      the blend path is exercised by A1's selftest, not by this picture.
#
# MUTATIONS (--mutation), each rebuilt, run, and restored byte-for-byte:
#   m1 the spline's mid control point loses its overshoot (63.546 -> 60.0)
#      -> A1's curve-overshoot reds.
#   m2 60 degrees per tube becomes 30 -> A1's settled-base-180 reds.
#   m3 the blend term is dropped from the angle -> A1's blend-between-bases reds.
#   m4 the merge gate stops recognising procedural_chamber -> A3's merged-bone
#      reading disappears (the product's own capture reds).
#
# COST: three product launches (one lock acquisition each unless HOLD_LOCK=1,
# ~21 s apiece at --playback-speed 64), one 2 s census, four rebuilds.
#
# LOCK
#   This gate launches the product. Run it under the shared host lock:
#     bash /d/TF2_Native_Worktrees/_shared/hostlock.sh run t117-barrel \
#       bash /d/TF2_Native_Worktrees/t117-merge/grenade-barrel-check.sh
#   Already inside a held lock? pass HOLD_LOCK=1 and name the owner in
#   EXPECT_OWNER (default t117-barrel), and it will not re-acquire per capture.
#
# REGISTRY: named exclusion, class "segmented", in docs/GATES-UNREGISTERED.md --
# it needs three product launches under the host lock, which is what segmented
# means for every other viewmodel/weapon pixel gate here.
#
# Usage: bash grenade-barrel-check.sh [--mutation]
# Exit:  0 = every assertion held (and, with --mutation, every mutation red),
#        1 = an assertion failed, 2 = missing input / setup error.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")" || exit 2
export LC_ALL=C

MUTATION=0
for arg in "$@"; do
  case "$arg" in
    --mutation) MUTATION=1 ;;
    *) echo "usage: bash grenade-barrel-check.sh [--mutation]" >&2; exit 2 ;;
  esac
done

ROOT=$(cygpath -m "$(pwd)")
case "$ROOT" in
  /[a-z]/*) echo "FATAL: ROOT is still an MSYS path ($ROOT); native tools cannot use it" >&2; exit 2 ;;
esac

EXE="$ROOT/native/build-nmake/tf2_demo_native.exe"
PROBE="$ROOT/native/build-nmake/demo_open_probe.exe"
TF=${TF2_GATE_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${TF2_GATE_DEMO:-E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem}
DEMO_BYTES=5497243
DEMO_SHA=19554a89b8a0d1a7671a1e6fa79ed44c632a5477496e7225ded04dac7032360c

# The pins below were measured at 1280x720 (the window pin above) on the demo
# pinned above; the frame size is a function of that pin, so it is asserted too.
CAPTURE_TICK=10428
FRAME_BYTES=2506566
ON_SHA=c757f6138ff2722e1a9b7bc06e072bb4c34263dc103bc36c81309aac8920f603
OFF_SHA=6930f1b42f0de3922f268843723610f3a476d519f691c39bcb5939a095594f04
WEAPON_MODEL=models/weapons/c_models/c_grenadelauncher/c_grenadelauncher.mdl

OUT_DIR=.scratch/grenade-barrel
TRACE_DIR="$OUT_DIR/trace"
mkdir -p "$TRACE_DIR" || { echo "FATAL: cannot create $TRACE_DIR" >&2; exit 2; }

AUDIO_DEVICE=6
RUN_TIMEOUT=400
QUIET_FLAGS="--hidden-window --audio-disabled"

# ---------------------------------------------------------------------------
# Inputs: a missing pin is fatal, never a skip
# ---------------------------------------------------------------------------
fatal() { echo "FATAL: $1" >&2; exit 2; }
[ -f "$EXE" ] || fatal "the product is missing: $EXE (run: bash build-target.sh tf2_demo_native)"
[ -f "$PROBE" ] || fatal "the probe is missing: $PROBE (run: bash build-target.sh demo_open_probe)"
# NOTE (measured 2026-11-14, animation-drive-states-check.sh:164-169): on this host
# the bash builtin `[ -d "$TF" ]` is FALSE for the TF root while `[ -e "$TF" ]` is
# TRUE (the directory lists and cds normally; mechanism unknown). Testing -d here
# aborted a sibling gate with exit 2 before it produced a single reading, so the
# input checks use -e throughout.
[ -e "$TF" ] || fatal "the Team Fortress 2 tree is missing: $TF"
[ -f "$DEMO" ] || fatal "the demo is missing: $DEMO"

demo_bytes=$(stat -c %s "$DEMO" | tr -d '\r')
if [ "$demo_bytes" != "$DEMO_BYTES" ]; then
  fatal "the demo is $demo_bytes bytes, the gate pins $DEMO_BYTES ($DEMO)"
fi
demo_sha=$(sha256sum < "$DEMO" | cut -d' ' -f1 | tr -d '\r')
if [ "$demo_sha" != "$DEMO_SHA" ]; then
  fatal "the demo hashes $demo_sha, the gate pins $DEMO_SHA ($DEMO)"
fi

. "$ROOT/verify-iso.sh" || fatal "cannot read verify-iso.sh"
ISO_DIR=$(mktemp -d) || fatal "cannot create an isolated settings directory"
iso_seed_gate_settings "$ISO_DIR" || { rm -rf "$ISO_DIR"; fatal "the isolated settings copy is not the gate fixture"; }
ISO_DIR_WIN=$(cygpath -m "$ISO_DIR")

PY=""
for candidate in \
  "C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe" \
  "C:/Users/Administrator/.workbuddy/binaries/python/versions/3.13.12/python.exe" \
  python; do
  if command -v "$candidate" >/dev/null 2>&1 || [ -x "$candidate" ]; then PY="$candidate"; break; fi
done
[ -n "$PY" ] || { rm -rf "$ISO_DIR"; fatal "no python interpreter found for the mutation patcher"; }

# ---------------------------------------------------------------------------
# The lock: acquired per capture unless we are already inside a held one
# ---------------------------------------------------------------------------
LOCK=${HOSTLOCK:-/d/TF2_Native_Worktrees/_shared/hostlock.sh}
HOLD_LOCK=${HOLD_LOCK:-0}
EXPECT_OWNER=${EXPECT_OWNER:-t117-barrel}
HL_ROOT=$(dirname "$LOCK")
if [[ $HOLD_LOCK == 1 ]]; then
  held_owner=$(head -1 "$HL_ROOT/host.lock/owner" 2>/dev/null | tr -d '\r')
  if [[ ! -d $HL_ROOT/host.lock || $held_owner != "$EXPECT_OWNER" ]]; then
    rm -rf "$ISO_DIR"
    echo "HOLD_LOCK=1 but the shared lock is not held by $EXPECT_OWNER (owner=${held_owner:-none}); refusing to run captures unprotected" >&2
    exit 2
  fi
  echo "HOLD_LOCK=1: captures run inside the held host lock (owner=$EXPECT_OWNER)"
fi
locked() {
  if [[ $HOLD_LOCK == 1 ]]; then
    touch "$HL_ROOT/host.lock/start" 2>/dev/null || true
    bash -c "$1"
    return $?
  fi
  bash "$LOCK" run "$EXPECT_OWNER" bash -c "$1"
}

# Mutation plumbing is defined before the trap: a run that dies early still has to
# put the source bytes back, and a trap that names an undefined function is how a
# half-applied mutation gets left in the tree.
MUTATION_FILE=""
MUTATION_BAK="$ROOT/$OUT_DIR/mutation.bak"
MUTATION_ORIG_SHA=""
MUTATION_ACTIVE=0
restore_mutation() {
  if [ "$MUTATION_ACTIVE" -eq 1 ] && [ -n "$MUTATION_FILE" ] && [ -f "$MUTATION_BAK" ]; then
    cp "$MUTATION_BAK" "$MUTATION_FILE"
    MUTATION_ACTIVE=0
  fi
}

on_exit() {
  restore_mutation
  rm -rf "$ISO_DIR"
}
trap on_exit EXIT

# ---------------------------------------------------------------------------
# Assertions
# ---------------------------------------------------------------------------
fail=0
FAIL_LINES=()
assert_eq() { # assert_eq <label> <actual> <expected>
  if [ "$2" = "$3" ]; then
    echo "  OK   $1 = $2"
  else
    echo "  FAIL $1: got '$2', expected '$3'"
    fail=1; FAIL_LINES+=("$1: got '$2' want '$3'")
  fi
}
assert_ne() {
  if [ "$2" != "$3" ]; then
    echo "  OK   $1 = $2 (not $3)"
  else
    echo "  FAIL $1: '$2' should differ from '$3'"
    fail=1; FAIL_LINES+=("$1: '$2' equals '$3'")
  fi
}
assert_ge() {
  if [ "$2" -ge "$3" ] 2>/dev/null; then
    echo "  OK   $1 = $2 (>= $3)"
  else
    echo "  FAIL $1: $2 is below $3"
    fail=1; FAIL_LINES+=("$1: $2 < $3")
  fi
}
assert_contains() {
  case "$2" in
    *"$3"*) echo "  OK   $1 = $3" ;;
    *) echo "  FAIL $1: '$3' not in the reading"; fail=1; FAIL_LINES+=("$1: missing '$3'") ;;
  esac
}

field() { printf '%s\n' "$1" | tr ' ' '\n' | sed -n "s/^$2=//p" | head -1; }
byte_diff() {
  if [ ! -s "$1" ] || [ ! -s "$2" ]; then echo -1; return; fi
  cmp -l "$1" "$2" | wc -l | tr -d ' '
}
sha_of() { sha256sum < "$1" | cut -d' ' -f1 | tr -d '\r'; }

# ---------------------------------------------------------------------------
# A1 -- the module's own reading
# ---------------------------------------------------------------------------
run_module() {
  local text="$ROOT/$OUT_DIR/selftest.txt"
  "$PROBE" --grenade-barrel-selftest > "$text" 2>"$ROOT/$OUT_DIR/selftest.err"
  local rc=$?
  # The probe's stdout arrives CRLF-terminated on this host, so a plain
  # ' PASS$' anchor counts zero lines and the arm would red on a healthy tree.
  # Strip the CR before counting (the same reason every other reader here does).
  local passes
  passes=$(tr -d '\r' < "$text" | grep -c ' PASS$' || true)
  echo "  probe --grenade-barrel-selftest rc=$rc checks=$passes failed=$(sed -n 's/.*failed=\([0-9]*\).*/\1/p' "$ROOT/$OUT_DIR/selftest.err" | head -1)"
  return $rc
}
check_module() {
  local text="$ROOT/$OUT_DIR/selftest.txt"
  local err="$ROOT/$OUT_DIR/selftest.err"
  local passes
  passes=$(tr -d '\r' < "$text" 2>/dev/null | grep -c ' PASS$' || true)
  assert_eq "the module self-test ran every check" "$passes" "27"
  assert_contains "the module self-test reports no failure" \
    "$(cat "$err" 2>/dev/null | tr -d '\r')" "checks=27 failed=0"
  assert_contains "the spline overshoots its goal tube (the 63.546 control point)" \
    "$(cat "$text" 2>/dev/null | tr -d '\r')" "grenade_barrel_selftest curve-overshoot PASS"
  assert_contains "a settled tube reads 60 degrees per tube" \
    "$(cat "$text" 2>/dev/null | tr -d '\r')" "grenade_barrel_selftest settled-base-180 PASS"
  assert_contains "the blend passes through the curve instead of jumping" \
    "$(cat "$text" 2>/dev/null | tr -d '\r')" "grenade_barrel_selftest blend-between-bases PASS"
  assert_contains "a rewound clock clamps to the window start" \
    "$(cat "$text" 2>/dev/null | tr -d '\r')" "grenade_barrel_selftest blend-rewound-clamped PASS"
  assert_contains "only the barrel subtree rotates" \
    "$(cat "$text" 2>/dev/null | tr -d '\r')" "grenade_barrel_selftest rotate-child-counted PASS"
  assert_contains "a singular bind refuses instead of guessing" \
    "$(cat "$text" 2>/dev/null | tr -d '\r')" "grenade_barrel_selftest refuse-singular-bind PASS"
}

# ---------------------------------------------------------------------------
# A2 -- the demo's own tube transitions
# ---------------------------------------------------------------------------
run_census() {
  local text="$ROOT/$OUT_DIR/census.txt"
  "$PROBE" --scan --tube-census "$DEMO" > "$text" 2>"$ROOT/$OUT_DIR/census.err"
  echo "  probe --scan --tube-census rc=$? tube_rows=$(grep -cE '^tube-' "$text" || true)"
}
check_census() {
  local text="$ROOT/$OUT_DIR/census.txt"
  local body
  body=$(tr -d '\r' < "$text")
  assert_contains "the demo parsed (header and index)" "$body" "header=1"
  assert_eq "the demo carries two grenade launchers" \
    "$(field "$(grep '^tube-census ' "$text" | tail -1)" entities)" "2"

  local e289 e339
  e289=$(grep '^tube-entity index=289 ' "$text" | tr -d '\r' | tail -1)
  e339=$(grep '^tube-entity index=339 ' "$text" | tr -d '\r' | tail -1)
  assert_eq "entity 289 is a grenade launcher" "$(field "$e289" class)" "CTFGrenadeLauncher"
  assert_eq "entity 289 writes the current tube five times" "$(field "$e289" currentWrites)" "5"
  assert_eq "entity 289 writes the goal tube five times" "$(field "$e289" goalWrites)" "5"
  assert_eq "entity 289 has four transitions" "$(field "$e289" unequalRows)" "4"
  assert_eq "entity 289 drops no tube write" "$(field "$e289" dropped)" "0"
  assert_eq "entity 289 ends on tube 4" "$(field "$e289" lastCurrent)" "4"
  assert_eq "entity 339 is a grenade launcher too" "$(field "$e339" class)" "CTFGrenadeLauncher"

  local c289 c339
  c289=$(grep -c '^tube-curve index=289 ' "$text" || true)
  c339=$(grep -c '^tube-curve index=339 ' "$text" || true)
  assert_eq "entity 289 contributes four measured curves" "$c289" "4"
  # Seven, not six: entity 339 also re-fires (0->1 at 10836) after the 5->0
  # wrap, so its last transition is the second pass through the same tube pair.
  assert_eq "entity 339 contributes seven measured curves" "$c339" "7"

  local peaks settles bad_base=0
  peaks=$(grep '^tube-curve ' "$text" | sed -n 's/.* peak=\([0-9.]*\).*/\1/p' | sort -u | tr '\n' ' ')
  settles=$(grep '^tube-curve ' "$text" | sed -n 's/.* settledAt=\([0-9]*\).*/\1/p' | sort -u | tr '\n' ' ')
  assert_eq "every transition peaks at the same 63.407 degrees" "$(printf '%s' "$peaks" | tr -d ' ')" "63.407"
  assert_eq "every transition settles at step 18 (0.2666 s at 66.67 tps)" "$(printf '%s' "$settles" | tr -d ' ')" "18"

  # base == 60 * from on every row, checked here rather than eyeballed
  while IFS= read -r row; do
    local from base want
    from=$(field "$row" from)
    base=$(field "$row" base)
    want=$("$PY" -c "print('%.3f' % (60.0*$from))")
    if [ "$base" != "$want" ]; then bad_base=$((bad_base + 1)); fi
  done < <(grep '^tube-curve ' "$text")
  assert_eq "every base angle is 60 degrees times the current tube" "$bad_base" "0"

  local first289 wrap
  first289=$(grep '^tube-curve index=289 from=0 ' "$text" | tr -d '\r' | head -1)
  assert_eq "the first 289 transition begins on the goal write at 12106" "$(field "$first289" begin)" "12106"
  assert_contains "its curve starts at zero degrees" "$first289" "values=0.000;1.014;"
  assert_contains "and lands exactly on 60 degrees" "$first289" ";60.289;60.000"

  # The wrap row is why the base is a product and not an accumulator: 5 tubes
  # reads 300, six reads 360, and 360 is the same face as 0 -- so the curve
  # climbs past 360 and settles at exactly 0.000.
  wrap=$(grep '^tube-curve index=339 from=5 to=0 ' "$text" | tr -d '\r' | head -1)
  assert_eq "the five-to-zero wrap starts from 300 degrees" "$(field "$wrap" base)" "300.000"
  assert_contains "the wrap climbs past a full turn" "$wrap" "363.407"
  assert_contains "and settles on exactly zero" "$wrap" ";360.289;0.000"
}

# ---------------------------------------------------------------------------
# A3/A4/A5 -- the product
# ---------------------------------------------------------------------------
run_product() { # run_product <name> <viewmodel-barrel on|off>
  local name="$1" sw="$2"
  local trace="$ROOT/$TRACE_DIR/$name.trace"
  local bmp="$ROOT/$TRACE_DIR/$name.bmp"
  rm -f "$trace" "$bmp"
  local cmd
  cmd=$(printf '%q ' TF2_NATIVE_TRACE="$trace" timeout "$RUN_TIMEOUT" "$EXE" \
    --tf-root "$TF" --audio-device "$AUDIO_DEVICE" $QUIET_FLAGS \
    --demo "$DEMO" --settings-file "$ISO_DIR_WIN/settings.ini" \
    --ui-settings-file "$ISO_DIR_WIN/ui.ini" \
    --capture-frame "$bmp" --capture-tick "$CAPTURE_TICK" \
    --playback-speed 64 --viewmodel-barrel "$sw")
  locked "$cmd" > "$ROOT/$OUT_DIR/$name.log" 2>&1
  local rc=$?
  local landed=0
  if [ -s "$trace" ]; then
    landed=$(grep 'draw: begin tick=' "$trace" | tail -1 | sed -n 's/.*draw: begin tick=\([0-9]*\).*/\1/p')
  fi
  local bytes=0
  if [ -f "$bmp" ]; then bytes=$(stat -c %s "$bmp" | tr -d '\r'); fi
  printf '  product %-8s rc=%s landed=%s frame=%s bytes\n' "$name" "$rc" "${landed:-0}" "$bytes"
  return $rc
}
landed_tick() { grep 'draw: begin tick=' "$1" | tail -1 | sed -n 's/.*draw: begin tick=\([0-9]*\).*/\1/p'; }
barrel_lines() { grep 'scene: vmBarrel' "$1" 2>/dev/null || true; }

run_picture() {
  run_product on1 on || return 1
  run_product on2 on || return 1
  run_product off off || return 1
  return 0
}
check_picture() {
  local t1="$ROOT/$TRACE_DIR/on1.trace" t2="$ROOT/$TRACE_DIR/on2.trace" t3="$ROOT/$TRACE_DIR/off.trace"
  local b1="$ROOT/$TRACE_DIR/on1.bmp" b2="$ROOT/$TRACE_DIR/on2.bmp" b3="$ROOT/$TRACE_DIR/off.bmp"

  assert_eq "the on capture landed on the requested play tick" "$(landed_tick "$t1")" "$CAPTURE_TICK"
  assert_eq "the off capture landed on the requested play tick" "$(landed_tick "$t3")" "$CAPTURE_TICK"
  assert_eq "the frame is the pinned 1280x720 size" "$(stat -c %s "$b1" 2>/dev/null | tr -d '\r')" "$FRAME_BYTES"

  # A3: the weapon body and the merged skeleton it rotates
  assert_contains "the drawn weapon body is the stock grenade launcher" \
    "$(tr -d '\r' < "$t1")" "scene: weaponBody entity=289 class=CTFGrenadeLauncher worldModelIndex=342 path=$WEAPON_MODEL"
  assert_ge "the merged weapon skeleton was built" \
    "$(grep -c 'scene: vmWeaponPose merged=7 bones=7 bind=0 invalid=0 enabled=1' "$t1" || true)" "1"
  assert_eq "the off run merges the weapon skeleton too (the merge is not the switch)" \
    "$(grep -c 'scene: vmWeaponPose merged=7 bones=7 bind=0 invalid=0 enabled=1' "$t3" || true)" "4"
  assert_eq "the on run merges it as often" \
    "$(grep -c 'scene: vmWeaponPose merged=7 bones=7 bind=0 invalid=0 enabled=1' "$t1" || true)" "4"

  # A3: the settled reading, on the barrel bone, one bone rotated
  local settled
  settled=$(barrel_lines "$t1" | grep 'reason=settled' | tr -d '\r' | head -1)
  assert_eq "the tube pair reads tube 4 / goal 4" \
    "$(field "$settled" tube)/$(field "$settled" goal)" "4/4"
  assert_eq "the settled drum angle is 4 x 60 degrees" "$(field "$settled" angle)" "240.000"
  assert_eq "the barrel bone is procedural_chamber (index 3 in this model)" "$(field "$settled" bone)" "3"
  assert_eq "the rotation is applied" "$(field "$settled" applied)" "1"
  assert_eq "exactly one bone rotates" "$(field "$settled" rotated)" "1"
  assert_eq "the settled read says settled" "$(field "$settled" settled)" "1"

  # A5: the sparse-checkpoint honesty -- early frames predate the props
  assert_ge "frames before the props exist refuse honestly" \
    "$(barrel_lines "$t1" | grep -c 'reason=barrel-props-missing' || true)" "1"

  # A4: the switch removes the reading entirely
  assert_eq "the off run emits no barrel reading" "$(barrel_lines "$t3" | wc -l | tr -d ' ')" "0"

  # A4: the picture
  assert_eq "two on runs are the same bytes (determinism)" "$(sha_of "$b1")" "$(sha_of "$b2")"
  assert_eq "the on frame is the pinned frame" "$(sha_of "$b1")" "$ON_SHA"
  assert_eq "the off frame is the pinned frame" "$(sha_of "$b3")" "$OFF_SHA"
  assert_ne "on and off frames differ (the drum moved the pixels)" "$(sha_of "$b1")" "$(sha_of "$b3")"
  # The honest floor: a 240-degree drum turn on this viewmodel changes ~7.8k of
  # 2.5M bytes (0.31 % of the frame). 2000 is low enough not to red on an
  # unrelated pixel change and high enough that a missing rotation (0) reds.
  assert_ge "the differing bytes are the drum, not noise" "$(byte_diff "$b1" "$b3")" "2000"
}

echo "=== 1/2 the module, the demo, and the picture ==="
echo "-- A1 the module's own reading"
if run_module; then
  check_module
else
  echo "  FAIL the module self-test did not run clean"; fail=1; FAIL_LINES+=("module: rc")
fi
echo "-- A2 the demo's tube transitions"
if run_census; then
  check_census
else
  echo "  FAIL the tube census did not run clean"; fail=1; FAIL_LINES+=("census: rc")
fi
echo "-- A3/A4/A5 the product at play tick $CAPTURE_TICK"
if run_picture; then
  check_picture
else
  echo "  FAIL a product capture did not run clean"; fail=1; FAIL_LINES+=("picture: rc")
fi

# ---------------------------------------------------------------------------
# 2/2 the readings can go red
# ---------------------------------------------------------------------------
echo
echo "=== 2/2 the readings can go red ==="
if [ "$MUTATION" -eq 0 ]; then
  echo "  ..   skipped: the four source mutations run under --mutation"
fi

patch_source() { # patch_source <find> <replace> <label>
  "$PY" - "$MUTATION_FILE" "$1" "$2" "$3" <<'PYEOF' || { echo "  FAIL $3: the mutation did not land"; fail=1; FAIL_LINES+=("$3: patch"); return 1; }
import io, sys
path, find, repl, label = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
raw = io.open(path, 'rb').read()
crlf = b'\r\n' in raw
data = raw.decode('utf-8')
if crlf:
    find = find.replace('\n', '\r\n'); repl = repl.replace('\n', '\r\n')
hits = data.count(find)
if hits != 1:
    sys.exit('the %s anchor matched %d times, expected exactly 1' % (label, hits))
io.open(path, 'wb').write(data.replace(find, repl, 1).encode('utf-8'))
PYEOF
}

begin_mutation() { # begin_mutation <file>
  MUTATION_FILE="$1"
  cp "$MUTATION_FILE" "$MUTATION_BAK" || { echo "  FAIL cannot back up $1"; fail=1; return 1; }
  MUTATION_ORIG_SHA=$(git hash-object "$MUTATION_FILE")
  MUTATION_ACTIVE=1
}
end_mutation() { # end_mutation <label> <targets...>
  local label="$1"; shift
  cp "$MUTATION_BAK" "$MUTATION_FILE"
  MUTATION_ACTIVE=0
  local sha; sha=$(git hash-object "$MUTATION_FILE" 2>/dev/null || true)
  if [ "$sha" = "$MUTATION_ORIG_SHA" ]; then
    echo "  OK   $label: source restored byte-for-byte (${sha:0:12})"
  else
    echo "  FAIL $label: source was NOT restored byte-for-byte"
    fail=1; FAIL_LINES+=("$label: restore")
  fi
  if bash build-target.sh "$@" > "$ROOT/$OUT_DIR/restore-$label.log" 2>&1; then
    echo "  OK   $label: the restored tree rebuilt"
  else
    echo "  FAIL $label: the restored tree did not rebuild"
    fail=1; FAIL_LINES+=("$label: restore build")
  fi
}

if [ "$MUTATION" -eq 1 ]; then
  MUTATION_CATCHES=0
  MUTATION_TOTAL=0
  MUTATION_TOTAL_EXPECTED=4

  # Every arm is a plain block, never a subshell: the counters and FAIL_LINES
  # have to survive the arm, and a ( ) around them was silently discarding both
  # the catch count and the failed-assertion list the verdict prints.
  source_probe_arm() { # source_probe_arm <label> <file> <find> <replace> <detector> <expect-line>
    local label="$1" file="$2" find="$3" repl="$4" detector="$5" expect="$6"
    begin_mutation "$file" || { fail=1; FAIL_LINES+=("$label: backup"); return; }
    MUTATION_TOTAL=$((MUTATION_TOTAL + 1))
    if ! patch_source "$find" "$repl" "$label"; then
      restore_mutation
      return
    fi
    if ! bash build-target.sh demo_open_probe > "$ROOT/$OUT_DIR/$label-build.log" 2>&1; then
      echo "  FAIL $label: the mutated probe did not build"
      fail=1; FAIL_LINES+=("$label: build")
      restore_mutation
      bash build-target.sh demo_open_probe > "$ROOT/$OUT_DIR/$label-restore.log" 2>&1 || true
      return
    fi
    run_module >/dev/null 2>&1
    local text; text=$(tr -d '\r' < "$ROOT/$OUT_DIR/selftest.txt")
    local caught=0
    case "$text" in
      *"grenade_barrel_selftest $detector FAIL"*) caught=1 ;;
    esac
    if [ "$caught" -eq 1 ]; then
      echo "  OK   $label: $detector went red under the mutation"
      MUTATION_CATCHES=$((MUTATION_CATCHES + 1))
    else
      echo "  FAIL $label: $detector stayed green under the mutation"
      fail=1; FAIL_LINES+=("$label: not caught")
    fi
    end_mutation "$label" demo_open_probe
    run_module >/dev/null 2>&1
  }

  # ---- m1: the curve loses its overshoot ----------------------------------
  # Source's mid control point is 63.546 degrees, above the 60 the tube needs, so
  # the drum overshoots and comes back. Flattening it to the goal is the "just
  # interpolate to the next tube" shortcut, and it is invisible in the settled
  # frame -- only the curve reading reds.
  source_probe_arm m1 "$ROOT/native/include/grenade_barrel.h" \
    "    {{0.7519f, 63.546f, 0.0f}}," \
    "    {{0.7519f, 60.0f, 0.0f}}," \
    curve-overshoot ""

  # ---- m2: sixty degrees a tube becomes thirty ----------------------------
  # The settled angle is the whole point of the read: 4 tubes is 240 degrees,
  # and half that is a drum stopping between two real faces.
  source_probe_arm m2 "$ROOT/native/include/grenade_barrel.h" \
    "  static constexpr float kDegreesPerTube = 60.0f;" \
    "  static constexpr float kDegreesPerTube = 30.0f;" \
    settled-base-180 ""

  # ---- m3: the angle is the base only ------------------------------------
  # The shortcut that looks right in every settled frame: drop the in-flight
  # term, so the drum snaps to the new tube the moment the pair turns unequal.
  source_probe_arm m3 "$ROOT/native/src/grenade_barrel.cpp" \
    "  out.angleDegrees = out.baseDegrees + out.partialDegrees;" \
    "  out.angleDegrees = out.baseDegrees;" \
    blend-between-bases ""

  # ---- m4: the merge gate stops recognising the barrel bone ---------------
  # The product-side arm. Without the merge there is no weapon skeleton for the
  # rotation to live on, and the honest signature is that the merged-bone line
  # disappears from the product's own trace.
  begin_mutation "$ROOT/native/src/main.cpp"
  MUTATION_TOTAL=$((MUTATION_TOTAL + 1))
  if patch_source '                 return bone.name == "procedural_chamber";' \
                  '                 return bone.name == "procedural_chamber_disabled";' "m4"; then
    if bash build-target.sh tf2_demo_native > "$ROOT/$OUT_DIR/m4-build.log" 2>&1; then
      run_product m4 on > "$ROOT/$OUT_DIR/m4-run.log" 2>&1
      # No 'local' here: m4 is a plain top-level block, not a function, and bash
      # prints 'local: can only be used in a function' and leaves both vars unset.
      m4pose=$(grep -c 'scene: vmWeaponPose' "$ROOT/$TRACE_DIR/m4.trace" 2>/dev/null || true)
      m4barrel=$(barrel_lines "$ROOT/$TRACE_DIR/m4.trace" | wc -l | tr -d ' ')
      echo "  -- m4 rebuilt: vmWeaponPose=$m4pose vmBarrel=$m4barrel"
      if [ "$m4pose" = "0" ] && [ "$m4barrel" = "0" ]; then
        echo "  OK   m4: the merged weapon skeleton and the barrel read both went away"
        MUTATION_CATCHES=$((MUTATION_CATCHES + 1))
      else
        echo "  FAIL m4: the mutated product still merged (pose=$m4pose barrel=$m4barrel)"
        fail=1; FAIL_LINES+=("m4: not caught")
      fi
      end_mutation m4 tf2_demo_native
      run_product restored on > "$ROOT/$OUT_DIR/restored-run.log" 2>&1
      assert_eq "after every restore, the barrel reading comes back" \
        "$(barrel_lines "$ROOT/$TRACE_DIR/restored.trace" | grep -c 'reason=settled' || true)" "2"
      assert_eq "after every restore, the picture is the first run's picture" \
        "$(byte_diff "$ROOT/$TRACE_DIR/on1.bmp" "$ROOT/$TRACE_DIR/restored.bmp")" "0"
    else
      echo "  FAIL m4: the mutated product did not build"
      fail=1; FAIL_LINES+=("m4: build")
      restore_mutation
      bash build-target.sh tf2_demo_native > "$ROOT/$OUT_DIR/m4-restore.log" 2>&1 || true
    fi
  else
    restore_mutation
  fi

  printf 'mutation summary: caught=%s of %s\n' "$MUTATION_CATCHES" "$MUTATION_TOTAL"
  assert_eq "mutations that were caught" "$MUTATION_CATCHES" "$MUTATION_TOTAL_EXPECTED"
  assert_eq "mutations that ran" "$MUTATION_TOTAL" "$MUTATION_TOTAL_EXPECTED"
  if [ "$fail" -eq 0 ]; then
    echo "MUTATION-CAUGHT=PASS (4 defects, each with its own named reading)"
    exit 0
  fi
  echo "MUTATION-CAUGHT=FAIL ($MUTATION_CATCHES/$MUTATION_TOTAL caught)"
  printf 'failed assertions:\n'
  printf '  %s\n' "${FAIL_LINES[@]}"
  exit 1
fi

# ---------------------------------------------------------------------------
# The verdict
# ---------------------------------------------------------------------------
echo
if [ "$fail" -eq 0 ]; then
  echo "GRENADE-BARREL=PASS (the curve, the 60-degree base, the settled 240-degree"
  echo "                    read on procedural_chamber, and a picture pair that differs)"
  exit 0
fi
echo "GRENADE-BARREL=FAIL"
printf 'failed assertions:\n'
printf '  %s\n' "${FAIL_LINES[@]}"
exit 1
