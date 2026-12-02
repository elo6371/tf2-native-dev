#!/usr/bin/env bash
# dynamic-brush-check.sh -- DB-4: dynamic brush models follow their entity, freeze
# while paused, land back correctly after a seek, and an identity-transform
# mutation must turn this gate red.
#
# SPEC
#   /d/TF2_Native_Delivery/handoff/V0.1-SCOPE.md:80 (DB-4):
#     "门的位移跟着实体走；暂停时冻结；seek 之后回到正确位置；变异测试（把变换
#      改成恒等）必须变红" -- the door's displacement follows the entity, the
#     pose freezes while paused, a seek returns it to the correct position, and a
#     mutation that makes the transform identity MUST turn red.
#   The product contract this gate reads is evidence/E/DB/DB-2-plan.md section 4.9:
#     'brush: dyn model=*N ent=E class=C origin=x,y,z angles=p,y,r effects=0x..
#      hidden=0/1 draw=1/0 pvs=1/0 frustum=1/0 faces=N tris=N'
#   plus the existing header 'gpu: world brush dynamic enabled=1 models=... faces=...'
#   and 'gpu: world brush dynamic check=pass rows=...'. The entity-side reference
#   is demo_open_probe --scan --parent-rows <ticks>, the same world transform
#   resolver the world pass draws with.
#
# WHAT THIS GATE ASSERTS
#   1  DEFAULT IS OFF, BYTE-IDENTICAL: a run with no --world-dynamic-brush flag and
#      a run with '--world-dynamic-brush off' produce the same frame (sha256) at
#      tick A, and the off trace carries neither 'brush: dyn ' nor
#      'gpu: world brush dynamic enabled=1'. Two off runs are also identical, so a
#      difference below is not nondeterminism.
#   2  ON IS A DIFFERENT FRAME: '--world-dynamic-brush on' at tick A changes the
#      frame, prints the dynamic header, prints 'check=pass', and names at least
#      one drawable 'brush: dyn' row.
#      DB-4b: the renderer uploads dynamicBrushTriangles posed by the same
#      per-tick matrix section 3 reads and draws them in the world pass, so
#      this assertion is GREEN once the draw path is in. Default/off remain
#      byte-identical (section 1).
#   3  THE POSE FOLLOWS THE ENTITY: at ticks A and B the product's origin for one
#      named dynamic entity is within 1.0 unit of the entity world position
#      resolved from the recording by demo_open_probe, and the product's
#      displacement between A and B differs from the entity's by at most 1.0
#      unit. The entity must actually move; a static door at these ticks makes the
#      assertion vacuous and is refused.
#   4  PAUSE FREEZES / SEEK RESTORES: a camera-script run pauses, seeks to A,
#      captures twice, seeks to B, captures, seeks back to A, captures. The two
#      paused-at-A frames and the frame captured after seeking back to A are
#      byte-identical; the frame at B is not. The trace must show both seeks
#      accepted and the final transport at paused cursor=A. The first paused
#      capture waits 24 frames for the seek's camera state to settle: at 8
#      frames the same tick can still differ by a few pixels (measured at
#      playback 2643, 3 px), which is a seek settle, not a moving door.
#   5  MUTATION RED (--mutation): the forward gate passes; a source mutation that
#      makes the dynamic-brush transform identity is applied, rebuilt, and the
#      same assertions must FAIL; the source is restored, rebuilt, and the gate
#      passes again. The mutation anchors and rebuild command are deliberately
#      not guessed -- see MUTATION below.
#
# MUTATION
#   DB-4a pins the identity-transform edit to the row that writes the composed
#   translation in native/src/main.cpp:
#     rows[3] = origin[0]; rows[7] = origin[1]; rows[11] = origin[2];
#   The default mutation zeroes all three, then `bash build-cmake.sh` rebuilds.
#   DB4_MUTATION_FILE / DB4_MUTATION_SEARCH / DB4_MUTATION_REPLACE /
#   DB4_REBUILD_CMD override the four values; none is required.
#   NOTE: while DB-4a is landed alone, section 2 is expected red (no DB-4b draw
#   path), so the wrapper stops at reason=mutation-baseline-red. The §3 pose
#   comparison is what names the mutation: with the translation zeroed the
#   product origin reads 0,0,0 while the probe still sees the door move.
#
# SETTINGS
#   Every product arm seeds native/tests/fixtures/gate-settings.ini through
#   verify-iso.sh and passes --settings-file/--ui-settings-file, so the run cannot
#   edit the user's live configuration (N03/D40, D-22). The probe arm consumes no
#   settings.
#
# RUNNING
#   Product launches: run under the shared host lock and pass --unlocked.
#     bash /d/TF2_Native_Worktrees/_shared/hostlock.sh run db4 \
#       bash /d/TF2_Native_Worktrees/t55-gates/dynamic-brush-check.sh \
#         --exe /abs/native/build-nmake/tf2_demo_native.exe --exe-sha <64-hex> \
#         --probe /abs/native/build-nmake/demo_open_probe.exe --probe-sha <64-hex> \
#         --tick-a <door-closed tick> --tick-b <door-open tick>
#
# Usage: bash dynamic-brush-check.sh --exe PATH --exe-sha SHA --probe PATH --probe-sha SHA \
#          --tick-a N --tick-b N [options]
#   --demo PATH     recording (default pl_upward_f12, the DB-4 door scene)
#   --tf-root DIR   Team Fortress 2/tf
#   --class RE      dynamic class to follow (default the DB-2 Dynamic whitelist)
#   --out DIR       output dir (default evidence/db4-dynamic-brush)
#   --unlocked      required for product launches
#   --mutation      run the identity-transform red control (anchors required)
#   --self-test     static check, launches nothing
# Exit: 0 PASS, 1 FAIL, 2 missing/invalid input.
# Last line: DYNAMIC-BRUSH=PASS|FAIL ...
set -uo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$SCRIPT_DIR"
cd "$REPO_ROOT" || exit 2
. "$REPO_ROOT/tools/gate-lib.sh"

ORIG_ARGS=("$@")
EXE=""
EXE_SHA=""
PROBE=""
PROBE_SHA=""
DEMO="D:/TF2_Demo_Player/testdata/demos/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem"
TICK_A=""
TICK_B=""
TF_ROOT="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
OUT="$REPO_ROOT/evidence/db4-dynamic-brush"
# DB-4b: the door-framing camera the A/B frames use (map units, then pitch and
# yaw as --debug-camera parses them). It stands inside the pl_upward spawn
# corridor and looks at entity 483's doorway, which is where the DB-4a probe
# measured the 63-unit displacement; the default observer camera never frames a
# dynamic brush, so a whole-frame comparison from it could not see the draw.
DOOR_CAMERA=${DB4_CAMERA:-"512 900 640 0 90"}
CLASS_RE="func_(door|door_rotating|movelinear|rotating|tracktrain|breakable|physbox|wall_toggle|physbox_multiplayer|respawnroomvisualizer)"
SPEED="32"
UNLOCKED=0
MUTATION=0
SELF_TEST=0

usage() { sed -n '2,95p' "$0" | sed 's/^# \{0,1\}//'; }

while [ "$#" -gt 0 ]; do
  case "$1" in
    --exe) EXE="${2:?--exe needs a path}"; shift 2 ;;
    --exe=*) EXE="${1#--exe=}"; shift ;;
    --exe-sha) EXE_SHA="${2:?--exe-sha needs a sha256}"; shift 2 ;;
    --exe-sha=*) EXE_SHA="${1#--exe-sha=}"; shift ;;
    --probe) PROBE="${2:?--probe needs a path}"; shift 2 ;;
    --probe=*) PROBE="${1#--probe=}"; shift ;;
    --probe-sha) PROBE_SHA="${2:?--probe-sha needs a sha256}"; shift 2 ;;
    --probe-sha=*) PROBE_SHA="${1#--probe-sha=}"; shift ;;
    --demo) DEMO="${2:?--demo needs a path}"; shift 2 ;;
    --demo=*) DEMO="${1#--demo=}"; shift ;;
    --tick-a) TICK_A="${2:?--tick-a needs a number}"; shift 2 ;;
    --tick-a=*) TICK_A="${1#--tick-a=}"; shift ;;
    --tick-b) TICK_B="${2:?--tick-b needs a number}"; shift 2 ;;
    --tick-b=*) TICK_B="${1#--tick-b=}"; shift ;;
    --tf-root) TF_ROOT="${2:?--tf-root needs a dir}"; shift 2 ;;
    --tf-root=*) TF_ROOT="${1#--tf-root=}"; shift ;;
    --class) CLASS_RE="${2:?--class needs an ERE}"; shift 2 ;;
    --class=*) CLASS_RE="${1#--class=}"; shift ;;
    --out) OUT="${2:?--out needs a dir}"; shift 2 ;;
    --out=*) OUT="${1#--out=}"; shift ;;
    --speed) SPEED="${2:?--speed needs a number}"; shift 2 ;;
    --speed=*) SPEED="${1#--speed=}"; shift ;;
    --unlocked) UNLOCKED=1; shift ;;
    --mutation) MUTATION=1; shift ;;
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
verdict() { echo "DYNAMIC-BRUSH=$1 $2"; }
die() { echo "FAIL: $2" >&2; verdict FAIL "reason=$1"; exit 2; }
sha_of() { gl_sha256 "$1" 2>/dev/null || true; }
field_of() { printf '%s\n' "$1" | tr ' ' '\n' | sed -n "s/^$2=//p" | head -1; }
is_num() { case "${1:-}" in ''|*[!0-9]*) return 1 ;; *) return 0 ;; esac; }
dist3() { # dist3 "x,y,z" "x,y,z"
  awk -v a="$1" -v b="$2" 'BEGIN {
    n=split(a,A,","); m=split(b,B,",");
    if (n!=3 || m!=3) { print "nan"; exit }
    dx=A[1]-B[1]; dy=A[2]-B[2]; dz=A[3]-B[3];
    printf "%.4f", sqrt(dx*dx+dy*dy+dz*dz)
  }'
}
# The emitted line is "<ms> brush: dyn ..." (traceFmt prefixes every line with a
# timestamp). Anchoring at ^ never matched and silently emptied the on arm; the
# bind-refused rows name a model that is not drawn, so they are not pose rows.
all_dynamic_rows() { grep -a 'brush: dyn ' "$1" || true; }
dynamic_rows() { all_dynamic_rows "$1" | grep -av 'bind-refused' || true; }
bind_refused_rows() { grep -a 'brush: dyn bind-refused ' "$1" || true; }
# The trace carries one row per model per scene tick the run drew. The capture
# tick is the LAST scene tick, so one row per entity (the last) is the state at
# the tick the frame was taken at. The last row is selected BEFORE refused rows
# are dropped: a model refused at the capture tick must not fall back to a stale
# pose from an earlier tick.
latest_rows() {
  all_dynamic_rows "$1" | awk '
    { ent = ""; for (i = 1; i <= NF; ++i) if ($i ~ /^ent=/) { ent = $i; break }
      if (ent == "") next
      if (!(ent in seen)) { seen[ent] = 1; order[++n] = ent }
      last[ent] = $0 }
    END { for (i = 1; i <= n; ++i) print last[order[i]] }' | grep -av 'bind-refused' || true
}

if [ "$SELF_TEST" -eq 1 ]; then
  d=$(dist3 "1,2,3" "2,2,3")
  [ "$d" = "1.0000" ] || { echo "SELF-TEST=FAIL dist=$d" >&2; verdict FAIL "reason=self-test"; exit 1; }
  line="brush: dyn model=*7 ent=42 class=func_door origin=10.0000,20.0000,30.0000 angles=0.0000,0.0000,0.0000 effects=0x0 hidden=0 draw=1 pvs=1 frustum=1 faces=6 tris=12"
  [ "$(field_of "$line" model)" = "*7" ] || { verdict FAIL "reason=self-test"; exit 1; }
  [ "$(field_of "$line" ent)" = "42" ] || { verdict FAIL "reason=self-test"; exit 1; }
  [ "$(field_of "$line" origin)" = "10.0000,20.0000,30.0000" ] || { verdict FAIL "reason=self-test"; exit 1; }
  st=$(mktemp) || { verdict FAIL "reason=self-test"; exit 1; }
  {
    echo "12.3 brush: dyn bind-refused model=*7 ent=42 class=func_door reason=no-origin"
    echo "12.3 $line"
    echo "13.7 brush: dyn model=*8 ent=43 class=func_door origin=1.0000,2.0000,3.0000 angles=0.0000,0.0000,0.0000 effects=0x0 hidden=0 draw=1 pvs=1 frustum=1 faces=4 tris=8"
  } > "$st"
  [ "$(dynamic_rows "$st" | wc -l | tr -d ' ')" = "2" ] || { rm -f "$st"; echo "SELF-TEST=FAIL dynamic_rows did not match timestamped pose rows" >&2; verdict FAIL "reason=self-test"; exit 1; }
  dynamic_rows "$st" | grep -q 'bind-refused' && { rm -f "$st"; echo "SELF-TEST=FAIL dynamic_rows kept a bind-refused row" >&2; verdict FAIL "reason=self-test"; exit 1; }
  [ "$(bind_refused_rows "$st" | wc -l | tr -d ' ')" = "1" ] || { rm -f "$st"; echo "SELF-TEST=FAIL bind_refused_rows count" >&2; verdict FAIL "reason=self-test"; exit 1; }
  rm -f "$st"
  echo "SELF-TEST=PASS script=$SCRIPT_DIR/dynamic-brush-check.sh"
  verdict PASS "mode=self-test"
  exit 0
fi

EXE="$(abs_path "$EXE")"
PROBE="$(abs_path "$PROBE")"
DEMO="$(abs_path "$DEMO")"
OUT="$(abs_path "$OUT")"

gl_require_explicit_bin "tf2_demo_native" "$EXE" "$EXE_SHA" "--exe" || die "exe-unverified" "explicit --exe and --exe-sha did not verify"
gl_require_explicit_bin "demo_open_probe" "$PROBE" "$PROBE_SHA" "--probe" || die "probe-unverified" "explicit --probe and --probe-sha did not verify"
[ -f "$DEMO" ] || die "demo-missing" "recording not found: $DEMO"
[ -e "$TF_ROOT" ] || die "tf-root-missing" "tf root not found: $TF_ROOT"
for tick in "$TICK_A" "$TICK_B"; do
  case "$tick" in ''|*[!0-9]*) die "tick-not-set" "--tick-a and --tick-b are required (TODO: pin after first locked run; choose a door-closed and a door-open tick)" ;; esac
done
[ "$TICK_A" -ne "$TICK_B" ] || die "ticks-equal" "--tick-a and --tick-b must differ"
[ "$UNLOCKED" -eq 1 ] || die "lock-not-held" "must be invoked via lockrun.sh with --unlocked"

. "$REPO_ROOT/verify-iso.sh"
ISO_DIR="$(mktemp -d "${TMPDIR:-/tmp}/tf2-db4.XXXXXX")" || die "iso-mkdtemp" "cannot create an isolated settings directory"
iso_seed_gate_settings "$ISO_DIR" || die "iso-seed" "cannot seed the gate settings fixture"
iso_chain_exit "$ISO_DIR"
ISO_SETTINGS="$(win_path "$ISO_DIR/settings.ini")"
ISO_UI="$(win_path "$ISO_DIR/ui.ini")"
mkdir -p "$OUT" || die "out-mkdir" "cannot create $OUT"

TF_WIN="$(win_path "$TF_ROOT")"
DEMO_WIN="$(win_path "$DEMO")"

find_python() {
  local candidate
  for candidate in "${DB4_PYTHON:-}" \
    "C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe" \
    "C:/Users/Administrator/AppData/Local/Python/Python310/python.exe" \
    python python3 py; do
    [ -n "$candidate" ] || continue
    if [ -x "$candidate" ] || command -v "$candidate" >/dev/null 2>&1; then
      printf '%s' "$candidate"; return 0
    fi
  done
  return 1
}

# --- mutation wrapper: re-run this same file with the same arguments ----------
# The forward body below is the whole gate. --mutation calls the forward body
# recursively (without --mutation), then mutates/rebuilds and requires the body
# to go red, then restores/rebuilds and requires it green again.
if [ "$MUTATION" -eq 1 ]; then
  # DB-4a pins the mutation here (plan section 3.3). The anchor is the row that
  # writes the composed translation; zeroing it makes the transform identity in
  # translation. The environment can override all four, but a default run no
  # longer pretends the anchor is unknown.
  MUT_FILE="${DB4_MUTATION_FILE:-$REPO_ROOT/native/src/main.cpp}"
  MUT_SEARCH="${DB4_MUTATION_SEARCH:-rows[3] = origin[0]; rows[7] = origin[1]; rows[11] = origin[2];}"
  MUT_REPLACE="${DB4_MUTATION_REPLACE:-rows[3] = 0.0f; rows[7] = 0.0f; rows[11] = 0.0f;}"
  MUT_BUILD="${DB4_REBUILD_CMD:-bash $REPO_ROOT/build-cmake.sh}"
  if [ -z "$MUT_FILE" ] || [ -z "$MUT_SEARCH" ] || [ -z "$MUT_REPLACE" ] || [ -z "$MUT_BUILD" ]; then
    verdict FAIL "reason=mutation-anchor-not-set"
    exit 2
  fi
  forward_args=()
  if [ "${#ORIG_ARGS[@]}" -gt 0 ]; then
    for arg in "${ORIG_ARGS[@]}"; do
      [ "$arg" = "--mutation" ] && continue
      forward_args+=("$arg")
    done
  fi
  BACKUP="$OUT/mutation-source.pre"
  restore_mutation() {
    if [ -f "$BACKUP" ]; then
      cp "$BACKUP" "$MUT_FILE" && touch "$MUT_FILE"
      $MUT_BUILD >/dev/null 2>&1 || echo "WARNING: restore rebuild failed; $EXE may still be the mutated build" >&2
    fi
  }
  trap restore_mutation EXIT

  echo "== M0: forward gate on the unmutated product =="
  base_rc=0
  bash "$0" "${forward_args[@]}" || base_rc=$?
  [ "$base_rc" -eq 0 ] || { verdict FAIL "reason=mutation-baseline-red"; exit 1; }

  echo "== M1: make the dynamic-brush transform identity and require red =="
  PY_BIN=$(find_python) || { verdict FAIL "reason=mutation-python"; exit 1; }
  MUT_FILE="$(abs_path "$MUT_FILE")"
  cp "$MUT_FILE" "$BACKUP" || { verdict FAIL "reason=mutation-backup"; exit 1; }
  { printf '%s\n' "$MUT_SEARCH"; printf '%%%%\n'; printf '%s\n' "$MUT_REPLACE"; } \
    | "$PY_BIN" "$REPO_ROOT/patch-source.py" "$MUT_FILE" \
    || { verdict FAIL "reason=mutation-patch"; exit 1; }
  $MUT_BUILD >/dev/null 2>&1 || { verdict FAIL "reason=mutation-build"; exit 1; }
  mut_rc=0
  bash "$0" "${forward_args[@]}" || mut_rc=$?
  if [ "$mut_rc" -eq 0 ]; then
    echo "  FAIL the identity mutation stayed green: the gate is blind" >&2
    verdict FAIL "reason=mutation-not-caught"
    exit 1
  fi
  echo "  OK   identity mutation turned the forward gate red (rc=$mut_rc)"

  echo "== M2: restore the source, rebuild, require green again =="
  restore_mutation
  trap - EXIT
  after_rc=0
  bash "$0" "${forward_args[@]}" || after_rc=$?
  [ "$after_rc" -eq 0 ] || { verdict FAIL "reason=restore-red"; exit 1; }
  verdict PASS "mutation=caught"
  exit 0
fi

fail=0
bad() { echo "  FAIL $*"; fail=1; }
ok() { echo "  OK   $*"; }

run_direct() { # run_direct <tag> <on|off|default> <tick> [extra...]
  local tag="$1" mode="$2" tick="$3"; shift 3
  local trace="$OUT/$tag.trace" bmp="$OUT/$tag.bmp" log="$OUT/$tag.log"
  local trace_win bmp_win rc=0
  trace_win="$(win_path "$trace")"
  bmp_win="$(win_path "$bmp")"
  rm -f "$trace" "$bmp" "$log"
  local -a args=(--tf-root "$TF_WIN" --demo "$DEMO_WIN" --audio-disabled --hidden-window
    --settings-file "$ISO_SETTINGS" --ui-settings-file "$ISO_UI"
    --playback-speed "$SPEED" --capture-tick "$tick" --capture-frame "$bmp_win"
    --window-size 1280x720 --quality standard
    --debug-camera $DOOR_CAMERA)
  [ "$mode" = "default" ] || args+=(--world-dynamic-brush "$mode")
  TF2_NATIVE_TRACE="$trace_win" timeout 1800 "$EXE" "${args[@]}" "$@" >"$log" 2>&1 || rc=$?
  echo "$rc" > "$OUT/$tag.rc"
  [ "$rc" -eq 0 ] || { echo "  FAIL [$tag] exe rc=$rc (log: $log)" >&2; tail -5 "$log" >&2 2>/dev/null || true; return 1; }
  [ -s "$trace" ] || { echo "  FAIL [$tag] empty trace (fail-closed)" >&2; return 1; }
  [ -s "$bmp" ] || { echo "  FAIL [$tag] empty frame (fail-closed)" >&2; return 1; }
  return 0
}

row_for_entity() { # row_for_entity <trace> <ent>
  latest_rows "$1" | grep -a " ent=$2 " | tail -1
}

echo "== 1. default is off and byte-identical =="
if ! run_direct off-a off "$TICK_A"; then verdict FAIL "reason=off-run-failed"; exit 1; fi
if ! run_direct off-a2 off "$TICK_A"; then verdict FAIL "reason=off-run-failed"; exit 1; fi
if ! run_direct default-a default "$TICK_A"; then verdict FAIL "reason=default-run-failed"; exit 1; fi
OFF_A_SHA=$(sha_of "$OUT/off-a.bmp")
OFF_A2_SHA=$(sha_of "$OUT/off-a2.bmp")
DEFAULT_A_SHA=$(sha_of "$OUT/default-a.bmp")
[ "$OFF_A_SHA" = "$OFF_A2_SHA" ] && ok "two off runs are byte-identical ($OFF_A_SHA)" || bad "off runs differ ($OFF_A_SHA vs $OFF_A2_SHA): no comparison below would be deterministic"
[ "$DEFAULT_A_SHA" = "$OFF_A_SHA" ] && ok "default frame == explicit off frame" || bad "default frame ($DEFAULT_A_SHA) != explicit off ($OFF_A_SHA): the feature is not off by default"
if dynamic_rows "$OUT/off-a.trace" | grep -q .; then bad "off trace printed brush: dyn rows"; else ok "off trace prints no brush: dyn row"; fi
if grep -aq 'gpu: world brush dynamic enabled=1' "$OUT/off-a.trace"; then bad "off trace printed the dynamic header"; else ok "off trace prints no dynamic header"; fi

echo "== 2. on is a different frame and names its rows =="
if ! run_direct on-a on "$TICK_A"; then verdict FAIL "reason=on-run-failed"; exit 1; fi
ON_A_SHA=$(sha_of "$OUT/on-a.bmp")
[ "$ON_A_SHA" != "$OFF_A_SHA" ] && ok "on frame differs from off ($ON_A_SHA)" || bad "on frame is byte-identical to off: the switch drew nothing"
grep -aq 'gpu: world brush dynamic enabled=1' "$OUT/on-a.trace" && ok "dynamic header present" || bad "on trace lacks 'gpu: world brush dynamic enabled=1' (fail-closed)"
grep -aq 'gpu: world brush dynamic check=pass' "$OUT/on-a.trace" && ok "row tiling check=pass" || bad "on trace lacks 'gpu: world brush dynamic check=pass'"
rows_a=$(latest_rows "$OUT/on-a.trace" | wc -l | tr -d ' ')
[ "${rows_a:-0}" -gt 0 ] && ok "$rows_a brush: dyn entity row(s) at tick $TICK_A" || bad "no 'brush: dyn' row (fail-closed: the DB-2 pose trace is the contract this gate reads)"
# The row must carry the fields the entity-follow assertion consumes.
badrow=0
while IFS= read -r row; do
  case "$row" in '') continue ;; esac
  for key in model ent class origin angles draw; do
    case " $row " in *" $key="*) : ;; *) badrow=$((badrow + 1)) ;; esac
  done
done <<EOF
$(latest_rows "$OUT/on-a.trace")
EOF
[ "$badrow" -eq 0 ] && ok "every brush: dyn row carries model/ent/class/origin/angles/draw" || bad "$badrow field(s) missing from brush: dyn rows"

echo "== 3. the pose follows the entity (probe reference) =="
# TICK DOMAIN SPLIT: --capture-tick is a PLAYBACK tick, while --parent-rows
# wants SERVER ticks. The product's own "scene: clock" line is the mapping that
# cannot drift from the frame that was captured, so tick B is captured first and
# both server ticks are taken from the traces before the probe is asked.
if ! run_direct on-b on "$TICK_B"; then
  bad "tick-B run failed (cannot compare displacement)"
fi
ON_B_SHA=$(sha_of "$OUT/on-b.bmp")
[ -n "$ON_B_SHA" ] && [ "$ON_B_SHA" != "$ON_A_SHA" ] \
  && ok "frame at B differs from A (the door moved)" \
  || bad "frames at A and B are identical: the trace moves but the renderer does not redraw it"
server_tick_of() { # <trace> <playback tick>
  grep -a "scene: clock tick=$2 " "$1" | tail -1 \
    | sed -n 's/.* serverTick=\([0-9][0-9]*\) serverTickKnown=1.*/\1/p'
}
SERVER_A=$(server_tick_of "$OUT/on-a.trace" "$TICK_A")
SERVER_B=$(server_tick_of "$OUT/on-b.trace" "$TICK_B")
echo "  playback ticks A=$TICK_A B=$TICK_B -> server ticks A=${SERVER_A:-<none>} B=${SERVER_B:-<none>}"
if ! is_num "$SERVER_A" || ! is_num "$SERVER_B"; then
  bad "could not read a known server tick for both playback ticks from 'scene: clock'"
else
PROBE_DUMP="$OUT/probe-parent-rows.txt"
PROBE_TICKS="$SERVER_A,$SERVER_B"
probe_rc=0
"$PROBE" --scan --parent-rows "$PROBE_TICKS" --tf-root "$TF_WIN" "$DEMO_WIN" > "$PROBE_DUMP" 2> "$OUT/probe-parent-rows.err" || probe_rc=$?
echo "$probe_rc" > "$OUT/probe-parent-rows.rc"
if [ "$probe_rc" -ne 0 ] || [ ! -s "$PROBE_DUMP" ]; then
  bad "demo_open_probe rc=$probe_rc or empty dump (fail-closed)"
else
  # parent_row columns: 1 kind, 2 tick, 3 resolved, 4 entity, 5 class, 11 ok, 12 world.
  awk -F'\t' '$1=="parent_row" && $11=="1"{print $2"\t"$4"\t"$12}' "$PROBE_DUMP" > "$OUT/probe-world.txt"
  # Pick the drawable dynamic entity with the largest probe displacement A->B.
  : > "$OUT/candidates.txt"
  while IFS= read -r row; do
    [ -n "$row" ] || continue
    ent=$(field_of "$row" ent)
    cls=$(field_of "$row" class)
    draw=$(field_of "$row" draw)
    printf '%s\n' "$cls" | grep -Eq "$CLASS_RE" || continue
    [ "$draw" = "1" ] || continue
    wa=$(awk -F'\t' -v t="$SERVER_A" -v e="$ent" '$1==t && $2==e{print $3}' "$OUT/probe-world.txt" | head -1)
    wb=$(awk -F'\t' -v t="$SERVER_B" -v e="$ent" '$1==t && $2==e{print $3}' "$OUT/probe-world.txt" | head -1)
    [ -n "$wa" ] && [ -n "$wb" ] && [ "$wa" != "-" ] && [ "$wb" != "-" ] || continue
    move=$(dist3 "$wa" "$wb")
    printf '%s\t%s\t%s\t%s\t%s\n' "$move" "$ent" "$cls" "$wa" "$wb" >> "$OUT/candidates.txt"
  done <<EOF
$(latest_rows "$OUT/on-a.trace")
EOF
  best=$(awk -F'\t' 'BEGIN{m=-1} {v=$1+0; if(v>m){m=v; line=$0}} END{print line}' "$OUT/candidates.txt")
  if [ -z "$best" ]; then
    bad "no drawable dynamic entity from the trace is present in the probe dump at both server ticks"
  else
    ENT=$(printf '%s\n' "$best" | cut -f2)
    CLS=$(printf '%s\n' "$best" | cut -f3)
    WA=$(printf '%s\n' "$best" | cut -f4)
    WB=$(printf '%s\n' "$best" | cut -f5)
    echo "  follow entity=$ENT class=$CLS probe A=$WA B=$WB"
    row_a=$(row_for_entity "$OUT/on-a.trace" "$ENT")
    row_b=$(row_for_entity "$OUT/on-b.trace" "$ENT")
    OA=$(field_of "$row_a" origin)
    OB=$(field_of "$row_b" origin)
    echo "  product origin A=${OA:-<none>} B=${OB:-<none>}"
    if [ -z "$OA" ] || [ -z "$OB" ]; then
      bad "the followed entity has no brush: dyn origin at one of the two ticks"
    else
      da=$(dist3 "$OA" "$WA")
      db=$(dist3 "$OB" "$WB")
      dmove=$(dist3 "$OA" "$OB")
      bref=$(dist3 "$WA" "$WB")
      echo "  |productA-probeA|=$da |productB-probeB|=$db |productMove|=$dmove |probeMove|=$bref"
      awk -v d="$da" 'BEGIN{exit !(d+0 <= 1.0)}' && ok "at tick A the product is within 1.0 unit of the entity world" || bad "at tick A |product-probe|=$da > 1.0"
      awk -v d="$db" 'BEGIN{exit !(d+0 <= 1.0)}' && ok "at tick B the product is within 1.0 unit of the entity world" || bad "at tick B |product-probe|=$db > 1.0"
      awk -v a="$dmove" -v b="$bref" 'BEGIN{d=a-b; if(d<0)d=-d; exit !(d <= 1.0)}' \
        && ok "the product displacement matches the entity's within 1.0 ($dmove vs $bref)" \
        || bad "product displacement $dmove does not match entity displacement $bref (tolerance 1.0)"
      awk -v d="$bref" 'BEGIN{exit !(d+0 > 0.01)}' && ok "the followed entity moves between A and B ($bref)" || bad "the followed entity does not move between A and B ($bref): the displacement assertion would be vacuous"
    fi
  fi
fi
fi

echo "== 4. pause freezes, seek restores =="
SCRIPT="$OUT/db4-camera.script"
CAP_A="$OUT/frozen-a.bmp"; CAP_A2="$OUT/frozen-a2.bmp"; CAP_B="$OUT/moved-b.bmp"; CAP_A3="$OUT/after-seek-a.bmp"
{
  echo "pause"
  echo "seek $TICK_A"
  # Let the paused scene settle before the first capture. At 8 frames a seek's
  # camera/HUD state can still differ by a few pixels (measured at playback
  # 2643: 3 px), while at 24 frames frozen-a, frozen-a2 and after-seek-a are
  # byte-identical and the frame at B still differs. The 16-frame gap between
  # the two paused captures is unchanged, so the freeze assertion is intact.
  echo "frames 24"
  echo "capture $(win_path "$CAP_A") frozen-a"
  echo "frames 16"
  echo "capture $(win_path "$CAP_A2") frozen-a2"
  echo "seek $TICK_B"
  echo "frames 24"
  echo "capture $(win_path "$CAP_B") moved-b"
  echo "seek $TICK_A"
  echo "frames 24"
  echo "capture $(win_path "$CAP_A3") after-seek-a"
  echo "playback-state"
  echo "quit"
} > "$SCRIPT"
rm -f "$CAP_A" "$CAP_A2" "$CAP_B" "$CAP_A3"
script_rc=0
TF2_NATIVE_TRACE="$(win_path "$OUT/script.trace")" timeout 1800 "$EXE" \
  --tf-root "$TF_WIN" --demo "$DEMO_WIN" \
  --audio-disabled --hidden-window \
  --settings-file "$ISO_SETTINGS" --ui-settings-file "$ISO_UI" \
  --playback-speed "$SPEED" \
  --window-size 1280x720 --quality standard \
  --world-dynamic-brush on \
  --debug-camera $DOOR_CAMERA \
  --camera-script "$(win_path "$SCRIPT")" \
  > "$OUT/script.log" 2>&1 || script_rc=$?
echo "$script_rc" > "$OUT/script.rc"
if [ "$script_rc" -ne 0 ]; then
  bad "camera-script run rc=$script_rc (log: $OUT/script.log)"
elif [ ! -s "$OUT/script.trace" ]; then
  bad "camera-script run wrote no trace (fail-closed)"
else
  for cap in "$CAP_A" "$CAP_A2" "$CAP_B" "$CAP_A3"; do
    [ -s "$cap" ] && ok "captured $(basename "$cap")" || bad "missing/empty capture $cap"
  done
  if [ -s "$CAP_A" ] && [ -s "$CAP_A2" ] && [ -s "$CAP_B" ] && [ -s "$CAP_A3" ]; then
    FROZEN_A=$(sha_of "$CAP_A"); FROZEN_A2=$(sha_of "$CAP_A2")
    MOVED_B=$(sha_of "$CAP_B"); AFTER_A=$(sha_of "$CAP_A3")
    [ "$FROZEN_A" = "$FROZEN_A2" ] && ok "paused frame is frozen across 16 frames" || bad "paused frame changed while paused ($FROZEN_A vs $FROZEN_A2)"
    [ "$MOVED_B" != "$FROZEN_A" ] && ok "seeking to B moved the scene" || bad "seeking to B changed nothing"
    [ "$AFTER_A" = "$FROZEN_A" ] && ok "seeking back to A restored the exact frame" || bad "after seeking back to A the frame differs ($AFTER_A vs $FROZEN_A)"
  fi
  seeks_ok=$(grep -ac 'cmd=seek result=ok' "$OUT/script.trace" || true)
  [ "${seeks_ok:-0}" -ge 2 ] && ok "both seeks were accepted ($seeks_ok)" || bad "saw ${seeks_ok:-0} accepted seek(s), expected 2"
  grep -aq "label=frozen-a tick=$TICK_A paused=1" "$OUT/script.trace" && ok "capture frozen-a landed at paused tick $TICK_A" || bad "no 'label=frozen-a tick=$TICK_A paused=1' line"
  grep -aq "label=moved-b tick=$TICK_B paused=1" "$OUT/script.trace" && ok "capture moved-b landed at paused tick $TICK_B" || bad "no 'label=moved-b tick=$TICK_B paused=1' line"
  grep -aq "playback: state phase=paused cursor=$TICK_A " "$OUT/script.trace" && ok "final transport is paused at cursor=$TICK_A" || bad "final transport is not paused at cursor=$TICK_A"
fi

if [ "$fail" -ne 0 ]; then
  verdict FAIL "tick_a=$TICK_A tick_b=$TICK_B"
  exit 1
fi
verdict PASS "tick_a=$TICK_A tick_b=$TICK_B off_sha=$OFF_A_SHA on_sha=$ON_A_SHA"
exit 0
