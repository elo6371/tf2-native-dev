#!/usr/bin/env bash
# brush-entity-check.sh -- DB-3 S4 (2026-11-29): the brush-model ledger, balanced.
#
# WHAT CHANGED SINCE N09
#   The N09 gate (2026-11-23) proved the refused brush models exist and counted them:
#   pl_upward total=173 drawn=100 skippedMoving=73, faces 1182/476/1658. What it could
#   not do is say WHY a model was refused, because the trace said reason=moving for all
#   73 -- 59 of which are classes that cannot move at all (S1 baseline section 6: no arm
#   could tell dynamic from nodraw). DB-3 split the refusal into dynamic-off /
#   nodraw-clip / unknown-class and made every count reconcile.
#
#   [S] tf2_src/game/server/brush_entities.cpp:182-186 -- the server keys its brush
#   classification off the same class names, so the classifier here is a whitelist and
#   not a heuristic; [DA] src/map.rs:35-48 -- the analyser buckets brush models the same
#   way, which is the cross-check that the two-bucket split is the standard one.
#
# WHAT THIS GATE ASSERTS
#   Static (no build, no demo, no lock):
#     S1  the classifier bsp_map.cpp implements, replayed over the class names the
#         pinned S1 traces printed, reproduces the pinned baseline split exactly
#         (per-class models AND faces, 12 checks across 4 arms, plus the R1 fixture
#         table and the two whitelists read out of the source) -- if the whitelist and
#         the ledger ever disagree, this is where it shows.
#     S2  db3-account.py's own selftest: 4 clean arms pass, 14 mutants each turn exactly
#         one assertion red, an empty trace is invalid. A checker that cannot fail is
#         not evidence.
#   Product (needs a lock window: build + four demo runs):
#     S3  build probe and product, inputs present
#     S4  probe controls on pl_upward and cp_sunshine (candidates=0 stays the answer),
#         preceded by the probe's own classifier self-test (R1: the fixture table and
#         the disjointness of the two whitelists, which no ledger identity can see)
#     S5  arm up-off   -- pl_upward tick 1200, switch off  -> account must PASS on pins
#     S6  arm up-on    -- same, switch on                  -> account must PASS on pins
#     S7  arm sw-off   -- cp_snakewater tick 63000         -> account must PASS on pins
#     S8  arm sw-on    -- same, switch on                  -> account must PASS on pins
#     S9  two stages. S9a compares the built exe's .text section sha256 with DB3_TEXT_PIN;
#         with no pin it prints SKIP reason=pin-not-set and passes (--require-pin makes it
#         fatal), because the only meaningful pin is the first DB-3 build's .text and that
#         value cannot exist before the build. S9b the switch must not repaint a STATIC-class
#         entity (DB-4b owner ruling 2026-12-02): the static drawn-model/face counts off == on
#         on both maps, while the dynamic classes are excluded because the on arm now draws
#         them; the default-off frame guarantee is held by the DB-4 gate's default==off arm.
#     S10 the checker must refuse a real trace it should refuse: four mutations of the
#         up-off trace (bumped counter, deleted census block, renamed reason, deleted
#         legacy ledger line) each have to turn it red
#
#   Exit 0 only if every assertion that ran passed and none was skipped. Zero, not-run
#   and missing are reported as NOT-RUN, never as PASS.
#
# Usage:
#   bash brush-entity-check.sh --offline     # S1, S2 only (no exe, no lock)
#   bash brush-entity-check.sh --text-sha    # print the exe's .text sha256 (pin derivation)
#   bash brush-entity-check.sh --pin-only    # S9a only (needs the exe, no demo runs)
#   DB3_EXE=native/build-final/tf2_demo_native.exe bash brush-entity-check.sh [--require-pin]
# Environment:
#   DB3_EXE     product exe (default native/build-final/tf2_demo_native.exe)
#   DB3_TOOLS   dir holding db3-account.py and db3-classify-replay.py (default tools)
#   DB3_BASE    pinned S1 baseline dir (default the evidence tree below)
#   DB3_SOURCE  bsp_map.cpp to read the whitelist from (default native/src/bsp_map.cpp)
#   DB3_TEXT_PIN  sha256 of the .text section this gate must reproduce. Unset is not
#               fatal: S9a prints SKIP reason=pin-not-set (--require-pin makes it fatal).
#               The only meaningful pin is the first DB-3 build's .text, so derive it in
#               the lock window with --text-sha and commit it to tools/db3-text-pin.txt;
#               from the second build on S9a is armed automatically.
#   DB3_OBJCOPY   objcopy used to dump .text (default: objcopy from PATH)
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")" || exit 1
export LC_ALL=C

MODE=full
REQUIRE_PIN=0
for arg in "$@"; do
  case "$arg" in
    --offline) MODE=offline ;;
    --pin-only) MODE=pinonly ;;
    --text-sha) MODE=textsha ;;
    --require-pin) REQUIRE_PIN=1 ;;
    -h|--help) sed -n '2,72p' "$0"; exit 0 ;;
    *) echo "usage: bash brush-entity-check.sh [--offline|--pin-only|--text-sha] [--require-pin]"; exit 2 ;;
  esac
done

EXE="${DB3_EXE:-native/build-final/tf2_demo_native.exe}"
PROBE_BUILD=native/build-nmake/brush_entity_probe.exe
# 2026-11-29 window-2 fix: the classifier self-test (R1) lives in world_geometry_probe.cpp,
# the tool that owns the map/brush taxonomy -- brush_entity_probe stays the demo's own
# oracle. Pointing --self-test at brush_entity_probe made the live gate print
# "unknown option: --self-test" and fail S4 on a correct build (seen in window 2).
PROBE_SELFTEST=native/build-nmake/world_geometry_probe.exe
TOOLS="${DB3_TOOLS:-tools}"
BASE="${DB3_BASE:-evidence/E/DB/db3-baseline-20261127}"
SOURCE="${DB3_SOURCE:-native/src/bsp_map.cpp}"
TF="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
DEMO_UP="D:/TF2_Demo_Player/testdata/demos/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem"
DEMO_SW="D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem"
DEMO2="E:/demo测试/cp_sunshine/STV/SUNSHINE.dem"
OUT=.scratch/db3-gate
RUN_TIMEOUT=420

fail=0
notrun=0
mkdir -p "$OUT"

win() { cygpath -m "$1"; }
say() { printf '%s\n' "$*"; }

assert_eq() { # <label> <actual> <expected>
  if [ "${2:-<none>}" = "$3" ]; then say "  OK   $1 = $3"
  else say "  FAIL $1 = ${2:-<none>}, expected $3"; fail=1; fi
}
assert_num_gt() { # <label> <actual> <bound>
  if [ -n "${2:-}" ] && [ "${2:-0}" -gt "$3" ] 2>/dev/null; then say "  OK   $1 = $2 (> $3)"
  else say "  FAIL $1 = ${2:-<none>}, expected > $3"; fail=1; fi
}
assert_file() { # <path>
  if [ -e "$1" ]; then say "  OK   input $1"
  else say "  FAIL missing input $1"; fail=1; fi
}
sfield() { printf '%s\n' "$1" | grep -oE "$2=[^[:space:]]*" | tail -1 | cut -d= -f2; }

PY=""
for candidate in "${DB3_PYTHON:-}" \
  "C:/Users/Administrator/AppData/Local/Programs/Python/Python310/python.exe" python python3 py; do
  [ -n "$candidate" ] || continue
  if [ -x "$candidate" ] || command -v "$candidate" >/dev/null 2>&1; then PY="$candidate"; break; fi
done
if [ -z "$PY" ]; then say "  FAIL no python found"; say "BRUSH-ENTITY=FAIL scope=$MODE"; exit 1; fi

account() { "$PY" "$TOOLS/db3-account.py" "$@"; }
replay()  { "$PY" "$TOOLS/db3-classify-replay.py" "$@"; }

# ------------------------------------------------------------ S9a: .text pin resolution
PIN_FILE="$TOOLS/db3-text-pin.txt"
if [ -n "${DB3_TEXT_PIN:-}" ]; then
  PIN_SOURCE="env DB3_TEXT_PIN"
elif [ -s "$PIN_FILE" ]; then
  DB3_TEXT_PIN=$(tr -d '\r\n \t' < "$PIN_FILE")
  PIN_SOURCE="file $PIN_FILE"
else
  DB3_TEXT_PIN=""
  PIN_SOURCE="none"
fi
OBJCOPY=""
for candidate in "${DB3_OBJCOPY:-}" objcopy \
  "C:/msys64/mingw64/bin/objcopy.exe" "C:/msys64/usr/bin/objcopy.exe" \
  /mingw64/bin/objcopy.exe /usr/bin/objcopy; do
  [ -n "$candidate" ] || continue
  if [ -x "$candidate" ] || command -v "$candidate" >/dev/null 2>&1; then OBJCOPY="$candidate"; break; fi
done

dump_text_sha() { # fills TEXT_SHA; non-zero on failure
  TEXT_SHA=""
  [ -n "$OBJCOPY" ] || return 1
  "$OBJCOPY" --dump-section .text="$OUT/text.bin" "$EXE" > "$OUT/objcopy.txt" 2>&1 || return 1
  [ -s "$OUT/text.bin" ] || return 1
  TEXT_SHA=$(sha256sum "$OUT/text.bin" | cut -d' ' -f1)
  [ -n "$TEXT_SHA" ]
}

s9a_pin() {
  say "=== S9a .text pin (source: $PIN_SOURCE) ==="
  if [ -z "$DB3_TEXT_PIN" ]; then
    if [ "$REQUIRE_PIN" = 1 ]; then
      say "  FAIL .text pin required (--require-pin) but none is set"
      say "       derive it once: bash brush-entity-check.sh --text-sha > tools/db3-text-pin.txt"
      fail=1
    else
      say "  SKIP S9a reason=pin-not-set (derive with --text-sha; --require-pin makes this fatal)"
    fi
    return
  fi
  assert_file "$EXE"
  if dump_text_sha; then
    assert_eq ".text sha256 (built exe vs pin)" "$TEXT_SHA" "$DB3_TEXT_PIN"
  else
    say "  FAIL could not dump .text (objcopy: ${OBJCOPY:-<none found>})"
    say "       set DB3_OBJCOPY to an objcopy that can read PE; got:"
    sed -n '1,5p' "$OUT/objcopy.txt" 2>/dev/null | sed 's/^/       /'; fail=1
  fi
}

if [ "$MODE" = textsha ]; then
  if [ ! -e "$EXE" ]; then
    say "missing exe $EXE" >&2; say "BRUSH-ENTITY=FAIL scope=text-sha" >&2; exit 1
  fi
  if dump_text_sha; then say "$TEXT_SHA"; exit 0; fi
  sed -n '1,5p' "$OUT/objcopy.txt" | sed 's/^/       /' >&2
  say "BRUSH-ENTITY=FAIL scope=text-sha" >&2; exit 1
fi

if [ "$MODE" = pinonly ]; then
  s9a_pin
  say ""
  if [ "$fail" = 0 ]; then say "BRUSH-ENTITY=PASS scope=pin-only"; exit 0; fi
  say "BRUSH-ENTITY=FAIL scope=pin-only fails=$fail"; exit 1
fi

# ---------------------------------------------------------------- S1: whitelist replay
say "=== S1/10 whitelist replay over the pinned S1 traces ==="
assert_file "$TOOLS/db3-classify-replay.py"
assert_file "$BASE/arm-up-off/trace.lf.log"
assert_file "$SOURCE"
if [ "$fail" = 0 ]; then
  if replay --source "$SOURCE" --trace-root "$BASE" --selftest > "$OUT/replay.txt" 2>&1; then
    say "  OK   whitelist reproduces the baseline split ($(tail -1 "$OUT/replay.txt"))"
  else
    say "  FAIL whitelist does not reproduce the baseline:"
    sed -n '1,40p' "$OUT/replay.txt" | sed 's/^/       /'
    fail=1
  fi
else
  say "  NOT-RUN whitelist replay (inputs missing)"; notrun=$((notrun + 1))
fi

# ------------------------------------------------------------ S2: the checker's controls
say "=== S2/10 db3-account.py self-test (mutants must turn red) ==="
assert_file "$TOOLS/db3-account.py"
if account --selftest > "$OUT/account-selftest.txt" 2>&1; then
  say "  OK   $(tail -1 "$OUT/account-selftest.txt")"
else
  say "  FAIL account selftest:"; sed -n '1,40p' "$OUT/account-selftest.txt" | sed 's/^/       /'; fail=1
fi

if [ "$MODE" = offline ]; then
  say ""
  say "scope=offline: S3-S10 need a build and four demo runs, which need the lock."
  if [ "$fail" = 0 ] && [ "$notrun" = 0 ]; then
    say "BRUSH-ENTITY=PASS scope=offline sections=2"
  else
    say "BRUSH-ENTITY=FAIL scope=offline fails=$fail notrun=$notrun"
  fi
  exit "$fail"
fi

# ---------------------------------------------------------------- S3: build and inputs
say "=== S3/10 build (probes + product) ==="
if bash build-target.sh brush_entity_probe world_geometry_probe tf2_demo_native > "$OUT/build.txt" 2>&1; then
  say "  OK   build"
else
  say "  FAIL build:"; tail -30 "$OUT/build.txt" | sed 's/^/       /'; say "BRUSH-ENTITY=FAIL"; exit 1
fi
OBJCOPY=""
for candidate in "${DB3_OBJCOPY:-}" objcopy \
  "C:/msys64/mingw64/bin/objcopy.exe" "C:/msys64/usr/bin/objcopy.exe" \
  /mingw64/bin/objcopy.exe /usr/bin/objcopy; do
  [ -n "$candidate" ] || continue
  if [ -x "$candidate" ] || command -v "$candidate" >/dev/null 2>&1; then OBJCOPY="$candidate"; break; fi
done
for path in "$EXE" "$PROBE_BUILD" "$PROBE_SELFTEST" "$TF" "$DEMO_UP" "$DEMO_SW" "$DEMO2"; do assert_file "$path"; done
[ "$fail" = 0 ] || { say "BRUSH-ENTITY=FAIL scope=full (inputs)"; exit 1; }
PROBE="$PROBE_BUILD"

# --------------------------------------------------------------------- S4: probe controls
say "=== S4/10 the probe on both demos (the demo's own answer) ==="
# DB-3 R1: the classifier fixture table, bucket by bucket. The ledger identities in
# S5-S8 count buckets; they cannot see WHICH class sits in which bucket, so a class
# moved from Dynamic to NoDrawClip leaves them balanced. This section can see it.
"$PROBE_SELFTEST" --self-test > "$OUT/classify-selftest.txt" 2>&1; rc=$?
assert_eq "classifier self-test rc" "$rc" 0
line=$(grep -a "BRUSH-CLASSIFY-SELFTEST=" "$OUT/classify-selftest.txt" | tail -1)
say "  ..   $line"
assert_eq "classifier self-test fails" "$(printf '%s' "$line" | sed -n 's/.*fails=\([0-9]*\).*/\1/p')" 0
assert_num_gt "classifier fixtures" "$(printf '%s' "$line" | sed -n 's/.*checks=\([0-9]*\).*/\1/p')" 30
run_probe() { local name="$1"; shift; "$PROBE" "$@" > "$OUT/$name.txt" 2>&1; say "$?"; }
summary() { grep -a "brush_entity_probe summary" "$1" | tail -1; }
rc=$(run_probe upward "$DEMO_UP"); assert_eq "probe rc" "$rc" 0
line=$(summary "$OUT/upward.txt"); say "  ..   $line"
assert_eq "probe map" "$(sfield "$line" map)" pl_upward_f12
assert_num_gt "snapshots asked" "$(sfield "$line" snapshots)" 50
assert_eq "candidates (networked *N brush entities)" "$(sfield "$line" candidates)" 0
assert_eq "verdict" "$(sfield "$line" verdict)" no-brush-entities
rc=$(run_probe upward2 "$DEMO_UP"); assert_eq "second run rc" "$rc" 0
if cmp -s "$OUT/upward.txt" "$OUT/upward2.txt"; then say "  OK   the probe is deterministic"
else say "  FAIL probe printed a different answer twice"; fail=1; fi
rc=$(run_probe second "$DEMO2"); assert_eq "second demo rc" "$rc" 0
line=$(summary "$OUT/second.txt")
assert_eq "second demo map" "$(sfield "$line" map)" cp_sunshine
assert_eq "second demo candidates" "$(sfield "$line" candidates)" 0
"$PROBE" > /dev/null 2>&1; assert_eq "no demo is a usage error" "$?" 2

# ------------------------------------------------------------------ S5-S8: the four arms
# arm <name> <pinned arm key> <demo> <tick> <switch> [extra args...]
arm() {
  local name="$1" key="$2" demo="$3" tick="$4" sw="$5"; shift 5
  say "=== arm $name (tick $tick, switch $sw) ==="
  local trace="$OUT/$name.trace" log="$OUT/$name.log" frame="$OUT/$name.bmp"
  # Seed the run with the exact settings bytes the pinned S1 arm used, so the arm keeps
  # the baseline renderer/FOV/layout instead of whatever the compiled defaults are. A
  # missing baseline file leaves the path absent, which the product treats as defaults.
  if [ -f "$BASE/arm-$key/body-settings.ini" ]; then cp "$BASE/arm-$key/body-settings.ini" "$OUT/$name-settings.ini"; fi
  if [ -f "$BASE/arm-$key/body-ui.ini" ]; then cp "$BASE/arm-$key/body-ui.ini" "$OUT/$name-ui.ini"; fi
  TF2_NATIVE_TRACE="$(win "$trace")" timeout "$RUN_TIMEOUT" "$EXE" \
    --tf-root "$TF" --demo "$demo" --hidden-window --audio-disabled \
    --settings-file "$(win "$OUT/$name-settings.ini")" \
    --ui-settings-file "$(win "$OUT/$name-ui.ini")" \
    --capture-tick "$tick" --playback-speed 8 \
    --capture-frame "$(win "$frame")" \
    --world-dynamic-brush "$sw" "$@" > "$log" 2>&1
  assert_eq "$name rc" "$?" 0
  if [ ! -s "$trace" ]; then say "  FAIL $name wrote no trace ($log)"; fail=1; return; fi
  if account --trace "$trace" --arm "$key" --quiet > "$OUT/$name.account.txt" 2>&1; then
    say "  OK   account $(tail -1 "$OUT/$name.account.txt")"
  else
    say "  FAIL account:"; sed -n '1,40p' "$OUT/$name.account.txt" | sed 's/^/       /'; fail=1
  fi
  local line refused skip unknown
  line=$(grep -a "gpu: world brush models total=" "$trace" | tail -1); say "  ..   $line"
  refused=$(grep -ac "gpu: world brush model refused " "$trace")
  skip=$(sfield "$line" skippedMoving)
  unknown=$(sfield "$line" skippedUnknown)
  if [ "$sw" = off ]; then
    assert_eq "$name refused rows" "$refused" "$((skip + unknown))"
  else
    # DB-3 S3: with the switch on the refused set holds nothing that moves
    assert_eq "$name refused rows (switch on)" "$refused" "$skip"
  fi
  grep -ao "refused class=[^ ]* reason=[a-z-]*" "$trace" | sed 's/refused //' \
    | sort | uniq -c | sort -rn | sed 's/^/  ..   /'
}

arm up-off up-off "$DEMO_UP" 1200 off
arm up-on  up-on  "$DEMO_UP" 1200 on
arm sw-off sw-off "$DEMO_SW" 63000 off \
  --playback-speed 32 --debug-camera 4207.3 -791.8 3.8 4.1 0.0 --player-animation --window-size 1280x720
arm sw-on  sw-on  "$DEMO_SW" 63000 on \
  --playback-speed 32 --debug-camera 4207.3 -791.8 3.8 4.1 0.0 --player-animation --window-size 1280x720

# ------------------------------------------------------- S9: the switch does not repaint
say "=== S9/10 the switch must not repaint STATIC-class entities ==="
# DB-4b ruling: compare STATIC-class counts only (dynamic brushes are drawn on the on arm); default-off frame identity is dynamic-brush-check.sh section 1.
s9a_pin
static_counts() { # <trace> -> "drawn/facesDrawn/originModels/originFaces"
  local line
  line=$(grep -a "gpu: world brush models total=" "$1" | tail -1)
  local drawn faces
  drawn=$(sfield "$line" drawn)
  faces=$(sfield "$line" facesDrawn)
  line=$(grep -a "gpu: world brush origin applied" "$1" | tail -1)
  printf '%s/%s/%s/%s' "${drawn:-<none>}" "${faces:-<none>}" \
    "$(sfield "$line" models)" "$(sfield "$line" faces)"
}
for pair in "up-off up-on" "sw-off sw-on"; do
  set -- $pair
  if [ -s "$OUT/$1.trace" ] && [ -s "$OUT/$2.trace" ]; then
    a=$(static_counts "$OUT/$1.trace"); b=$(static_counts "$OUT/$2.trace")
    assert_eq "$1 vs $2 static drawn/faces/origin" "$a" "$b"
    dyline=$(grep -a "gpu: world brush dynamic enabled=1 models=" "$OUT/$2.trace" | tail -1)
    dy=$(sfield "$dyline" models)
    assert_num_gt "$2 dynamic classes excluded (models)" "${dy:-0}" 0
  else
    say "  NOT-RUN $1 vs $2 static counts (no trace written)"; notrun=$((notrun + 1))
  fi
done

# ------------------------------------------------------- S10: the checker must refuse
say "=== S10/10 mutations of a real trace must turn the checker red ==="
SRC="$OUT/up-off.trace"
if [ -s "$SRC" ]; then
  mutate() { # <label> <sed program>
    # Local declarations are split on purpose: this bash leaves every name a single
    # `local a=$1 b=$2` creates unset while the statement runs, so `dst=...$label...`
    # in the same statement is an unbound variable under `set -u` (seen in window 2).
    local label="$1"
    local prog="$2"
    local dst="$OUT/mut-$label.trace"
    sed "$prog" "$SRC" | tr -d '\r' > "$dst"
    if account --trace "$dst" --arm up-off --quiet > "$OUT/mut-$label.txt" 2>&1; then
      say "  FAIL $label: checker still passed a mutated trace"; fail=1
    else
      say "  OK   $label turned it red ($(grep -c '^FAIL' "$OUT/mut-$label.txt") assertions)"
    fi
  }
  mutate bumped-counter '0,/ledger models total=173 drawn=100/s//ledger models total=173 drawn=101/'
  mutate dropped-census '/gpu: world brush refused class=/d'
  mutate relabelled-reason '0,/class=func_nobuild \(.*\) reason=nodraw-clip/s//class=func_nobuild \1 reason=dynamic-off/'
  mutate dropped-legacy-line '/gpu: world brush ledger legacy/d'
else
  say "  NOT-RUN mutations (no up-off trace)"; notrun=$((notrun + 1))
fi

say ""
if [ "$fail" = 0 ] && [ "$notrun" = 0 ]; then
  say "BRUSH-ENTITY=PASS scope=full sections=10"
  exit 0
fi
say "BRUSH-ENTITY=FAIL scope=full fails=$fail notrun=$notrun"
exit 1
