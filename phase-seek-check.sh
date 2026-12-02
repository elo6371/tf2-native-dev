#!/usr/bin/env bash
# phase-seek-check.sh -- D-26/R5: the phase at a tick is a function of the
# tick, not of the route the playhead took to get there.
#
# WHAT IS ASSERTED
#   1. same tick yields the same phase kind=player
#   2. same tick yields the same phase kind=prop      (a non-player skinned entity)
#      Both lines are produced by phase_seek_probe from the SAME tick-indexed
#      travel track, queried three ways:
#        A: forward playback, one phase per tick from the first tick to T;
#        B: a seek straight to T (no intermediate ticks observed);
#        C: reverse playback from the last retained tick down to T.
#      The phase/time float bits must be identical (memcmp, not an epsilon).
#   3. tick-indexed phase is finite, forward playback is idempotent.
#   4. synthetic checks: a duplicate tick adds no travel, a teleport is not
#      travel, a missing tick rate is refused, a non-player run speed falls
#      back to the class table's 300.
#   5. PRODUCT ACTIVATION (R-D26-SNAPSHOT-1). The product, armed with
#      --tick-phase-pure, must activate the player phase across the recording,
#      not only on the one exact-snapshot tick. The probe counts the active
#      updates in the product's own `tickpure:` lines and requires a floor
#      (default 100). The ruling relaxed the player snapshot gate to
#      Available || Checkpoint; a mutation back to Available-only measures 1
#      active update and reds this assertion.
#
# WHY THIS GATE EXISTS
#   D-26 was CANNOT-RED: the old clock integrated rate*dt over the draws that
#   happened, and the product deliberately cleared the per-player runtimes on a
#   backward seek, so a rewound demo started the animation at phase 0. The
#   owner ruling of 2026-12-02 11:44 approved the opposite semantics and
#   widened the scope to every skinned entity. This gate is the machine
#   judgement that the new semantics holds for both families.
#
# MUTATION
#   --mutation replaces the pure return in animation_phase_for_tick.cpp with
#   an accumulator (cycle += dt), rebuilds, and requires the named player
#   assertion above to FAIL. The file is restored and rebuilt afterwards, and
#   the gate only reports PASS when the restored build is green again.
#   The tree must be clean before --mutation (git is the restore proof).
#
# INPUTS
#   phase-seek-check.sh [--demo <path>] [--tick <n>] [--exe <path>]
#                       [--out <dir>] [--no-build] [--self-only]
#                       [--no-product] [--mutation] [--unlocked]
#   Env: PHASE_SEEK_PRODUCT (product exe), PHASE_SEEK_TF_ROOT, PHASE_SEEK_FLOOR
#        (active-update floor), PHASE_SEEK_TIMEOUT.
#   Default demo: the snakewater recording the timeline gates use. If it is
#   absent the gate runs the synthetic family only and says NOT-OBSERVED for
#   the real-demo family; it does not silently pass.
#
# Exit: 0 PASS / 1 FAIL / 2 missing input or bad usage.
# Run under the host lock: bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh d26 -- bash phase-seek-check.sh

set -uo pipefail
cd "$(dirname "$0")"

EXE="${PHASE_SEEK_EXE:-native/build-nmake/phase_seek_probe.exe}"
SELFTEST_EXE="${PHASE_SELFTEST_EXE:-native/build-nmake/animation_phase_tick_pure_probe.exe}"
DEMO="${PHASE_SEEK_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}"
TICK="${PHASE_SEEK_TICK:-64161}"
# R-D26-SNAPSHOT-1: the product arm. PRODUCT must be built from a main.cpp that
# carries the Available || Checkpoint relaxation; FLOOR is the number of updates
# the player phase must be active on (measured 1 before the ruling, ~500 after).
PRODUCT="${PHASE_SEEK_PRODUCT:-native/build-nmake/tf2_demo_native.exe}"
TF_ROOT="${PHASE_SEEK_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}"
PRODUCT_FLOOR="${PHASE_SEEK_FLOOR:-100}"
TIMEOUT="${PHASE_SEEK_TIMEOUT:-1200}"
# Ephemeral output: this gate runs under lockrun, whose D40/D49 guard reddens
# when a run leaves tracked evidence/ dirty. .scratch/ is ignored.
OUT="${PHASE_SEEK_OUT:-.scratch/d26/phase-seek}"
BUILD=1
SELF_ONLY=0
PRODUCT_CHECK=1
MUTATION=0
UNLOCKED=0
PY="${PYTHON:-python}"

usage() {
  sed -n '2,55p' "$0" | sed 's/^# \{0,1\}//'
}

while [ $# -gt 0 ]; do
  case "$1" in
    --demo) DEMO="${2:?--demo needs a path}"; shift 2 ;;
    --tick) TICK="${2:?--tick needs a number}"; shift 2 ;;
    --exe) EXE="${2:?--exe needs a path}"; shift 2 ;;
    --out) OUT="${2:?--out needs a path}"; shift 2 ;;
    --no-build) BUILD=0; shift ;;
    --self-only) SELF_ONLY=1; shift ;;
    --no-product) PRODUCT_CHECK=0; shift ;;
    --mutation) MUTATION=1; shift ;;
    --unlocked) UNLOCKED=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "phase-seek-check: unknown arg: $1" >&2; exit 2 ;;
  esac
done

command -v "$PY" >/dev/null 2>&1 || PY=python3
command -v "$PY" >/dev/null 2>&1 || { echo "phase-seek-check: no python" >&2; echo "PHASE-SEEK-CHECK=FAIL assertions=0"; exit 2; }

mkdir -p "$OUT"
MODULE="native/src/animation_phase_for_tick.cpp"
ANCHOR='  return tickPhaseAt(toTickPhaseInput(resolved));'
ASSERTIONS=0
FAILED=0

say() { printf '%s\n' "$*"; }
fail() { say "FAIL $*"; FAILED=1; }

count_pass() {
  # Counts the probe's own PASS lines; the gate reports the number it read.
  grep -c '^PASS ' "$1" 2>/dev/null || true
}

build_targets() {
  [ "$BUILD" -eq 1 ] || return 0
  # The product arm must run the binary built from THIS tree, otherwise a stale
  # exe could answer the activation floor from an old gate. Build it with the
  # probes whenever that arm is enabled.
  local targets=(phase_seek_probe animation_phase_tick_pure_probe)
  if [ "$PRODUCT_CHECK" -eq 1 ] && [ "$SELF_ONLY" -eq 0 ]; then
    targets+=(tf2_demo_native)
  fi
  if ! bash build-target.sh "${targets[@]}" >>"$OUT/build.log" 2>&1; then
    fail "build failed (see $OUT/build.log)"
    return 1
  fi
  return 0
}

run_probe() {
  # run_probe <tag> <args...>
  local tag="$1"; shift
  local log="$OUT/$tag.log"
  "$EXE" "$@" >"$log" 2>&1
  return $?
}

check_log() {
  # check_log <tag> <expected rc> <require real-demo>
  local tag="$1" want="$2" log="$OUT/$1.log"
  local got=0
  run_probe "$tag" "${@:3}" || got=$?
  if [ "$got" -ne "$want" ]; then
    fail "$tag exited $got, expected $want (see $log)"
    return 1
  fi
  if ! grep -q '^PHASE-SEEK=PASS' "$log"; then
    fail "$tag did not report PHASE-SEEK=PASS"
    return 1
  fi
  if ! grep -qF 'PASS same tick yields the same phase kind=player' "$log"; then
    fail "$tag did not assert the player same-tick phase"
    return 1
  fi
  if ! grep -qF 'PASS same tick yields the same phase kind=prop' "$log"; then
    fail "$tag did not assert the non-player same-tick phase"
    return 1
  fi
  local n
  n=$(count_pass "$log")
  n=${n:-0}
  ASSERTIONS=$((ASSERTIONS + n))
  say "  $tag: assertions=$n"
  return 0
}

restore_module() {
  if [ -f "$OUT/module.bak" ]; then
    cp -f "$OUT/module.bak" "$MODULE"
  fi
}

on_exit() {
  # A mutation that fails mid-run must still leave the source restored.
  if [ "$MUTATION" -eq 1 ]; then restore_module; fi
}
trap on_exit EXIT

say "PHASE-SEEK-CHECK: D-26/R5 three-path same-tick phase"
say "  exe=$EXE demo=$DEMO tick=$TICK out=$OUT"

build_targets || { say "PHASE-SEEK-CHECK=FAIL assertions=0"; exit 1; }
[ -x "$EXE" ] || { echo "phase-seek-check: missing probe: $EXE" >&2; say "PHASE-SEEK-CHECK=FAIL assertions=0"; exit 2; }

# --- 1. synthetic family (no demo needed) ----------------------------------
if ! check_log self 0 --self; then :; fi

# --- 2. real demo family ---------------------------------------------------
if [ "$SELF_ONLY" -eq 0 ]; then
  if [ -f "$DEMO" ]; then
    if ! check_log demo 0 --demo "$DEMO" --tick "$TICK"; then :; fi
    grep -E '^phase-seek: (player|prop|targetTick)' "$OUT/demo.log" | sed 's/^/  /'
  else
    # A CAN-RED claim that only ran the synthetic fixture would be a false
    # green for the non-player half. Missing input is its own exit.
    say "FAIL real-demo family: demo not found: $DEMO"
    say "PHASE-SEEK-CHECK=FAIL assertions=$ASSERTIONS"
    exit 2
  fi
else
  say "  real-demo family: SKIPPED by --self-only (not a full D-26 claim)"
fi

# --- 3. the D84 pure core still agrees -------------------------------------
if [ -x "$SELFTEST_EXE" ]; then
  if "$SELFTEST_EXE" >"$OUT/selftest.log" 2>&1 && grep -q '^SELFTEST=PASS' "$OUT/selftest.log"; then
    ASSERTIONS=$((ASSERTIONS + 1))
    say "  selftest: PASS"
  else
    fail "animation_phase_tick_pure_probe did not report SELFTEST=PASS"
  fi
else
  fail "missing selftest probe: $SELFTEST_EXE"
fi

# --- 4. product: --tick-phase-pure activates the player phase --------------
# R-D26-SNAPSHOT-1 (owner ruling 2026-12-02) relaxed the player snapshot gate
# to Available || Checkpoint. On this recording the capture-stepped product
# resolves a Checkpoint on almost every update, so the player phase must now
# cover the recording; before the ruling it activated on the one exact-snapshot
# tick only (measured: 1 of 502 updates). The probe reads the product's own
# `tickpure:` lines and requires the floor, so a mutation back to Available-only
# reds a named assertion instead of leaving a human to read a count.
if [ "$PRODUCT_CHECK" -eq 1 ] && [ "$SELF_ONLY" -eq 0 ]; then
  if [ ! -x "$PRODUCT" ]; then
    say "FAIL product activation: missing product exe: $PRODUCT"
    say "  build it with: bash build-target.sh tf2_demo_native, or pass --no-product"
    say "PHASE-SEEK-CHECK=FAIL assertions=$ASSERTIONS"
    exit 2
  fi
  if [ ! -e "$TF_ROOT" ]; then
    say "FAIL product activation: missing --tf-root: $TF_ROOT"
    say "PHASE-SEEK-CHECK=FAIL assertions=$ASSERTIONS"
    exit 2
  fi
  PTAG=product
  PTRACE="$OUT/$PTAG.trace"
  PSET="$OUT/$PTAG.settings.ini"
  PUI="$OUT/$PTAG.ui.ini"
  rm -f "$PTRACE" "$OUT/$PTAG.bmp"
  if ! cp native/tests/fixtures/gate-settings.ini "$PSET"; then
    say "FAIL product activation: cannot seed the gate settings"
    say "PHASE-SEEK-CHECK=FAIL assertions=$ASSERTIONS"
    exit 2
  fi
  : > "$PUI"
  trace_win=$(cygpath -w "$PTRACE")
  TF2_NATIVE_TRACE="$trace_win" timeout "$TIMEOUT" "$PRODUCT" \
    --window-size 1280x720 --quality standard --tf-root "$TF_ROOT" \
    --hidden-window --audio-disabled \
    --settings-file "$PSET" --ui-settings-file "$PUI" \
    --demo "$DEMO" --capture-tick "$TICK" --playback-speed 8 \
    --tick-phase-pure --capture-frame "$OUT/$PTAG.bmp" > "$OUT/$PTAG.log" 2>&1
  prc=$?
  if [ "$prc" -ne 0 ] || [ ! -f "$OUT/$PTAG.bmp" ]; then
    fail "product activation run failed (rc=$prc, see $OUT/$PTAG.log)"
  else
    "$EXE" --product-trace "$PTRACE" --min-active-player-updates "$PRODUCT_FLOOR" \
      > "$OUT/$PTAG-probe.log" 2>&1
    prb=$?
    grep -E '^product-phase:' "$OUT/$PTAG-probe.log" | sed 's/^/  /'
    if [ "$prb" -eq 0 ] \
       && grep -qF 'PASS player phase activates across the recording' "$OUT/$PTAG-probe.log"; then
      n=$(count_pass "$OUT/$PTAG-probe.log"); n=${n:-0}
      ASSERTIONS=$((ASSERTIONS + n))
      say "  product: player phase active on >= $PRODUCT_FLOOR updates"
      # The trace is tens of MB and the counts above are the evidence; keep it
      # only when a reader asked (PHASE_SEEK_KEEP_TRACE=1 or a red run).
      [ "${PHASE_SEEK_KEEP_TRACE:-0}" = "1" ] || rm -f "$PTRACE"
    else
      fail "product: player phase did not activate across the recording (see $OUT/$PTAG-probe.log)"
    fi
  fi
fi

# --- 5. mutation: reintroduce integration and require the named FAIL ------
if [ "$MUTATION" -eq 1 ]; then
  if [ -n "$(git status --porcelain -- "$MODULE")" ]; then
    fail "tree is dirty at $MODULE; commit before --mutation"
  else
    cp -f "$MODULE" "$OUT/module.bak"
    "$PY" - "$MODULE" "$ANCHOR" <<'PY'
import sys
path, anchor = sys.argv[1], sys.argv[2]
src = open(path, encoding="utf-8").read()
if src.count(anchor) != 1:
    sys.stderr.write("mutation anchor not found exactly once\n")
    sys.exit(3)
replacement = """  // D26-MUTATION: the integration clock D-26 removed, put back on purpose.
  // The rate depends on HOW MANY calls the playhead made (the old clock's rate
  // was a function of the draws that happened), so a closed tick loop no
  // longer cancels: forward, seek and reverse end at different cycles.
  static double d26MutationCycle = 0.0;
  static std::int32_t d26MutationLastTick = resolved.tick;
  static unsigned long long d26MutationCalls = 0;
  const double d26MutationDt = (resolved.tickRate > 0.0f)
    ? (static_cast<double>(resolved.tick) - static_cast<double>(d26MutationLastTick))
        / static_cast<double>(resolved.tickRate)
    : 0.0;
  const double d26MutationRate = 1.0 / (1.0 + 0.001 * static_cast<double>(++d26MutationCalls));
  d26MutationCycle = static_cast<double>(wrapPhase01(
    d26MutationCycle + d26MutationRate * d26MutationDt));
  d26MutationLastTick = resolved.tick;
  TickPhaseResult d26Mutated = tickPhaseAt(toTickPhaseInput(resolved));
  d26Mutated.cycle = static_cast<float>(d26MutationCycle);
  return d26Mutated;
"""
open(path, "w", encoding="utf-8", newline="").write(src.replace(anchor, replacement))
PY
    if [ $? -ne 0 ]; then
      fail "mutation could not be applied"
      restore_module
    else
      if ! bash build-target.sh phase_seek_probe >>"$OUT/build-mutation.log" 2>&1; then
        fail "mutation did not compile (see $OUT/build-mutation.log)"
        restore_module
      else
        run_probe mutation --self || true
        if grep -qF 'FAIL same tick yields the same phase kind=player' "$OUT/mutation.log"; then
          say "  mutation: integration phase reintroduced -> named assertion red (CAUGHT)"
          MUTATION_CAUGHT=1
        else
          fail "mutation was not caught: the player same-tick assertion stayed green"
          MUTATION_CAUGHT=0
        fi
        restore_module
        if ! bash build-target.sh phase_seek_probe >>"$OUT/build-restore.log" 2>&1; then
          fail "restored build failed (see $OUT/build-restore.log)"
          MUTATION_CAUGHT=0
        else
          run_probe restored --self || true
          if grep -q '^PHASE-SEEK=PASS' "$OUT/restored.log" \
             && grep -qF 'PASS same tick yields the same phase kind=player' "$OUT/restored.log"; then
            say "  mutation: restored build is green again"
          else
            fail "restored build is not green (see $OUT/restored.log)"
            MUTATION_CAUGHT=0
          fi
        fi
        if [ "${MUTATION_CAUGHT:-0}" -eq 1 ]; then
          say "PHASE-SEEK-MUTATION=CAUGHT"
        else
          say "PHASE-SEEK-MUTATION=FAIL"
        fi
      fi
    fi
    if [ -n "$(git status --porcelain -- "$MODULE")" ]; then
      fail "$MODULE is still modified after the mutation run"
    fi
  fi
fi

if [ "$FAILED" -ne 0 ]; then
  say "PHASE-SEEK-CHECK=FAIL assertions=$ASSERTIONS"
  exit 1
fi
say "PHASE-SEEK-CHECK=PASS assertions=$ASSERTIONS"
exit 0
