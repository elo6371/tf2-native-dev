#!/usr/bin/env bash
# ca02b-entity-interp-check.sh -- CA-02b: entity interpolation holds, holds on
# parents, never blends across dormancy, and its own red controls turn red.
#
# WHY THIS EXISTS
#   CA-02b shipped entity interpolation in native/src/entity_interp_view.cpp and
#   two probes:
#     entity_interp_view_probe   unit self-test plus a red control that treats an
#                                invalid parent handle as a valid one
#                                (native/tools/entity_interp_view_probe.cpp:513-537,
#                                :559-562)
#     demo_open_probe --scan --entity-interp-check
#                                walks EVERY bracket in a real recording and
#                                prints entity_interp_check=PASS|FAIL plus its
#                                coverage counters (native/tools/demo_open_probe.cpp:2106)
#   The probe's output was quoted in a task note; no gate ran it. This is that gate.
#
# WHAT THIS GATE ASSERTS
#   1  The unit probe's self-test exits 0 and prints 'SELF-TEST OK: <n> assertions'
#      (no 'FAILED'). Its assertion count is printed and pinned to PIN_ASSERTIONS
#      once the first locked run records it (TODO below); an empty pin is a
#      reading, not a verdict.
#   2  The unit probe's RED CONTROL exits 1 and prints
#      'RED-CONTROL-INVALID-PARENT CAUGHT: ...'. 'UNEXPECTED PASS' is a FAIL: a
#      probe that cannot report the defect cannot certify its absence.
#   3  The whole-demo scan prints entity_interp_check=PASS with
#      entity_interp_series > 0, dormant_brackets > 0, dormant_violations == 0,
#      parent_violations == 0 and lerp_found == 1. The dormant-bracket count is a
#      COVERAGE precondition (the probe says so at demo_open_probe.cpp:2085-2091):
#      with zero dormant brackets the dormancy half is vacuous, so it is refused,
#      not treated as a pass.
#   4  The scan's own RED CONTROL (--entity-interp-red-late, dormancy collection
#      off) prints entity_interp_check=FAIL with dormant_brackets == 0 and exits
#      non-zero. If it stays green, this gate fails: the check would be blind.
#
# INPUTS
#   --exe/--exe-sha        the tree's product identity (must match the probes)
#   --probe/--probe-sha    demo_open_probe.exe
#   --interp-probe/--interp-probe-sha
#                          entity_interp_view_probe.exe
#   --demo, --tf-root      the recording and its assets
#   All are explicit; there is no implicit build output.
#
# SETTINGS
#   These arms launch probes, not the product window, so no settings file is
#   consumed. The gate still seeds the verify-iso directory (the convention every
#   product-adjacent gate follows) and requires the product identity.
#
# Usage: bash ca02b-entity-interp-check.sh --exe PATH --exe-sha SHA \
#          --probe PATH --probe-sha SHA --interp-probe PATH --interp-probe-sha SHA [options]
#   --demo PATH   recording (default the pl_upward_f12 DB/CA pinned scene)
#   --tf-root DIR Team Fortress 2/tf
#   --out DIR     output dir (default evidence/ca02b-entity-interp)
#   --unlocked    accepted (probe-only: no product launch, no lock needed)
#   --self-test   static check, launches nothing
# Exit: 0 PASS, 1 FAIL, 2 missing/invalid input.
# Last line: CA02B-ENTITY-INTERP=PASS|FAIL ...
set -uo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$SCRIPT_DIR"
cd "$REPO_ROOT" || exit 2
. "$REPO_ROOT/tools/gate-lib.sh"

EXE=""
EXE_SHA=""
PROBE=""
PROBE_SHA=""
INTERP_PROBE=""
INTERP_PROBE_SHA=""
DEMO="D:/TF2_Demo_Player/testdata/demos/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem"
TF_ROOT="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
OUT="$REPO_ROOT/evidence/ca02b-entity-interp"
UNLOCKED=0
SELF_TEST=0
# Measured 2026-12-01 under the shared lock on demo
# a9630c65...pl_upward_f12.dem (85,204 ticks, SourceTV):
#   unit probe: SELF-TEST OK: 146 assertions (was 69 before CA-02c added the
#               bracket-vs-interpolatedTransform, hold/edge/ambiguous and P0
#               z-sibling cases)
#   scan: series=4160 dormant_brackets=1303 dormant_violations=0
#         parent_brackets=0 parent_violations=0 lerp_found=1 check=PASS
# CA-02c P0 moved series/dormant from 4165/1305 to 4160/1303: the row readers
# now read the m_vecOrigin[2] sibling, so the change-only comparison retains a
# slightly different row set before the 1.2M-row cap truncates the scan. Both
# are measurements of the same recording under the corrected reader; the
# coverage precondition (dormant_brackets > 0) still holds.
# parent_brackets=0 is a real reading: this recording's brackets carry no live
# parented pair, so the parent half is vacuous HERE by coverage, while the
# dormancy half (1303 brackets) is not. Pinned so a recording change is visible.
#
# Re-baselined 2026-12-08 (S18.1, w12-interp):
#   unit probe: 148 assertions -- entity_interp_view_probe.cpp gained 2
#               assertions (a recycled slot resolved by scene tick, and a
#               genuine two-lifetime overlap still refusing). A fixture's own
#               bookkeeping, not a moved pixel.
#   scan: series=4222 dormant_brackets=1299. These are NOT the 2026-12-01
#         values and the drift is NOT from S18.1. Measured by building
#         demo_open_probe twice from the same tree, differing only in
#         native/src/entity_interp_view.cpp (HEAD's copy vs the fixed copy):
#         both binaries read series=4222 dormant=1299, while the slot-side
#         counters moved exactly as designed (ambiguous 507 -> 0,
#         recycled_resolved 0 -> 32). So the series-side drift predates S18.1
#         and belongs to the commits that changed the sample readers since the
#         2026-12-01 measurement: 4e756613 (perf(scan) Stage 1 fast bits,
#         stream cursor, single-pass tracks, baseline cache), 660ef3a5 (A7
#         EntityFieldCache), 1f820f4c, 7b9a2e61, c76948eb.
#         Evidence: evidence/interp-default/probe-scan-prefix.txt and
#         probe-scan-fixed.txt.
#   parent_brackets=0 unchanged: still a real reading, still pinned.
PIN_ASSERTIONS="148"
PIN_SERIES="4222"
PIN_DORMANT_BRACKETS="1299"
PIN_PARENT_BRACKETS="0"

usage() { sed -n '2,90p' "$0" | sed 's/^# \{0,1\}//'; }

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
    --interp-probe) INTERP_PROBE="${2:?--interp-probe needs a path}"; shift 2 ;;
    --interp-probe=*) INTERP_PROBE="${1#--interp-probe=}"; shift ;;
    --interp-probe-sha) INTERP_PROBE_SHA="${2:?--interp-probe-sha needs a sha256}"; shift 2 ;;
    --interp-probe-sha=*) INTERP_PROBE_SHA="${1#--interp-probe-sha=}"; shift ;;
    --demo) DEMO="${2:?--demo needs a path}"; shift 2 ;;
    --demo=*) DEMO="${1#--demo=}"; shift ;;
    --tf-root) TF_ROOT="${2:?--tf-root needs a dir}"; shift 2 ;;
    --tf-root=*) TF_ROOT="${1#--tf-root=}"; shift ;;
    --out) OUT="${2:?--out needs a dir}"; shift 2 ;;
    --out=*) OUT="${1#--out=}"; shift ;;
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
verdict() { echo "CA02B-ENTITY-INTERP=$1 $2"; }
die() { echo "FAIL: $2" >&2; verdict FAIL "reason=$1"; exit 2; }
sha_of() { gl_sha256 "$1" 2>/dev/null || true; }
field_of() { printf '%s\n' "$1" | tr ' ' '\n' | sed -n "s/^$2=//p" | head -1; }
is_num() { case "${1:-}" in ''|*[!0-9]*) return 1 ;; *) return 0 ;; esac; }

if [ "$SELF_TEST" -eq 1 ]; then
  line="entity_interp_series=12 entity_interp_dormant_brackets=4 entity_interp_dormant_violations=0 entity_interp_parent_brackets=3 entity_interp_parent_violations=0 entity_interp_lerp_found=1 entity_interp_lerp_case=1 entity_interp_check=PASS"
  [ "$(field_of "$line" entity_interp_check)" = "PASS" ] || { verdict FAIL "reason=self-test"; exit 1; }
  [ "$(field_of "$line" entity_interp_dormant_brackets)" = "4" ] || { verdict FAIL "reason=self-test"; exit 1; }
  echo "SELF-TEST=PASS script=$SCRIPT_DIR/ca02b-entity-interp-check.sh"
  verdict PASS "mode=self-test"
  exit 0
fi

EXE="$(abs_path "$EXE")"
PROBE="$(abs_path "$PROBE")"
INTERP_PROBE="$(abs_path "$INTERP_PROBE")"
DEMO="$(abs_path "$DEMO")"
OUT="$(abs_path "$OUT")"

gl_require_explicit_bin "tf2_demo_native" "$EXE" "$EXE_SHA" "--exe" || die "exe-unverified" "explicit --exe and --exe-sha did not verify"
gl_require_explicit_bin "demo_open_probe" "$PROBE" "$PROBE_SHA" "--probe" || die "probe-unverified" "explicit --probe and --probe-sha did not verify"
gl_require_explicit_bin "entity_interp_view_probe" "$INTERP_PROBE" "$INTERP_PROBE_SHA" "--interp-probe" || die "interp-probe-unverified" "explicit --interp-probe and --interp-probe-sha did not verify"
[ -f "$DEMO" ] || die "demo-missing" "recording not found: $DEMO"
[ -e "$TF_ROOT" ] || die "tf-root-missing" "tf root not found: $TF_ROOT"

. "$REPO_ROOT/verify-iso.sh"
ISO_DIR="$(mktemp -d "${TMPDIR:-/tmp}/tf2-ca02b.XXXXXX")" || die "iso-mkdtemp" "cannot create an isolated settings directory"
iso_seed_gate_settings "$ISO_DIR" || die "iso-seed" "cannot seed the gate settings fixture"
iso_chain_exit "$ISO_DIR"
mkdir -p "$OUT" || die "out-mkdir" "cannot create $OUT"

echo "  product=$EXE sha256=$(sha_of "$EXE")"
echo "  probe=$PROBE sha256=$(sha_of "$PROBE")"
echo "  interp-probe=$INTERP_PROBE sha256=$(sha_of "$INTERP_PROBE")"
echo "  demo=$DEMO"

fail=0
bad() { echo "  FAIL $*"; fail=1; }
ok() { echo "  OK   $*"; }

echo "== 1. unit probe self-test =="
st_rc=0
"$INTERP_PROBE" --self-test > "$OUT/unit-selftest.txt" 2>&1 || st_rc=$?
cat "$OUT/unit-selftest.txt"
if [ "$st_rc" -ne 0 ]; then
  bad "entity_interp_view_probe --self-test rc=$st_rc"
elif grep -q 'FAILED' "$OUT/unit-selftest.txt"; then
  bad "self-test printed FAILED"
# The probe is a Windows binary writing CRLF, so a bare '$' anchor never matches
# (it only matches before a '\n'). Four other gates in this repo already carry the
# same fix -- player-animation-pixels.sh:420, verify-all.sh:432/433/468 -- and this
# arm was silently dead until it did too: PIN_ASSERTIONS was never once enforced.
elif grep -qE $'^SELF-TEST OK: [0-9]+ assertions\r?$' "$OUT/unit-selftest.txt"; then
  assertions=$(sed -n 's/^SELF-TEST OK: \([0-9][0-9]*\) assertions\r\{0,1\}$/\1/p' "$OUT/unit-selftest.txt" | head -1)
  ok "self-test OK ($assertions assertions)"
  if [ -z "$PIN_ASSERTIONS" ]; then
    echo "    TODO: pin after first locked run: unit assertion count measured=$assertions"
  elif [ "$assertions" = "$PIN_ASSERTIONS" ]; then
    ok "assertion count $assertions matches PIN_ASSERTIONS"
  else
    bad "assertion count $assertions != PIN_ASSERTIONS=$PIN_ASSERTIONS"
  fi
else
  bad "self-test did not print 'SELF-TEST OK: <n> assertions'"
fi

echo "== 2. unit probe red control must be caught =="
red_rc=0
"$INTERP_PROBE" --red-invalid-parent > "$OUT/unit-red.txt" 2>&1 || red_rc=$?
cat "$OUT/unit-red.txt"
if [ "$red_rc" -eq 1 ] && grep -q '^RED-CONTROL-INVALID-PARENT CAUGHT:' "$OUT/unit-red.txt"; then
  ok "red control caught the invalid parent (rc=1)"
elif grep -q 'UNEXPECTED PASS' "$OUT/unit-red.txt"; then
  bad "red control printed UNEXPECTED PASS (the probe cannot see the defect)"
else
  bad "red control rc=$red_rc and no CAUGHT line: the control did not run or did not report"
fi

echo "== 3. whole-demo scan =="
DEMO_WIN="$(win_path "$DEMO")"
TF_WIN="$(win_path "$TF_ROOT")"
scan_rc=0
timeout 1800 "$PROBE" --scan --entity-interp-check --tf-root "$TF_WIN" "$DEMO_WIN" > "$OUT/scan.txt" 2> "$OUT/scan.err" || scan_rc=$?
echo "$scan_rc" > "$OUT/scan.rc"
if [ ! -s "$OUT/scan.txt" ]; then
  bad "demo_open_probe --entity-interp-check wrote no output (fail-closed)"
else
  # The probe prints these fields on the same line as the entity_transform_*
  # fields (the std::wcout chain has no newline before the interp block), so the
  # line is matched on entity_interp_check=, not on a column-zero anchor.
  check=$(grep -a 'entity_interp_check=' "$OUT/scan.txt" | tail -1)
  [ -n "$check" ] && echo "  reading: $check" || bad "no entity_interp_ summary line (fail-closed)"
  series=$(field_of "$check" entity_interp_series)
  dormant=$(field_of "$check" entity_interp_dormant_brackets)
  dormant_bad=$(field_of "$check" entity_interp_dormant_violations)
  parent_brackets=$(field_of "$check" entity_interp_parent_brackets)
  parent_bad=$(field_of "$check" entity_interp_parent_violations)
  lerp=$(field_of "$check" entity_interp_lerp_found)
  verdict_field=$(field_of "$check" entity_interp_check)
  echo "  series=${series:-?} dormant=${dormant:-?}/${dormant_bad:-?} parent=${parent_brackets:-?}/${parent_bad:-?} lerp=${lerp:-?} check=${verdict_field:-?}"
  [ "$scan_rc" -eq 0 ] && ok "scan rc=0" || bad "scan rc=$scan_rc"
  [ "$verdict_field" = "PASS" ] && ok "entity_interp_check=PASS" || bad "entity_interp_check='${verdict_field:-<none>}'"
  is_num "$series" && [ "$series" -gt 0 ] && ok "series=$series > 0" || bad "series='${series:-<none>}' is not a positive coverage count"
  is_num "$dormant" && [ "$dormant" -gt 0 ] && ok "dormant_brackets=$dormant > 0 (coverage precondition)" || bad "dormant_brackets='${dormant:-<none>}': the dormancy half is vacuous"
  [ "$dormant_bad" = "0" ] && ok "dormant_violations=0" || bad "dormant_violations='${dormant_bad:-<none>}'"
  [ "$parent_bad" = "0" ] && ok "parent_violations=0" || bad "parent_violations='${parent_bad:-<none>}'"
  [ "$lerp" = "1" ] && ok "lerp_found=1 (a real blend exists)" || bad "lerp_found='${lerp:-<none>}'"
  pin_optional() { # pin_optional <label> <actual> <pin>
    if [ -z "${3:-}" ]; then
      echo "    TODO: pin after first locked run: $1 measured=${2:-<none>}"
    elif [ "$2" = "$3" ]; then
      ok "$1=$2 matches the pin"
    else
      bad "$1=$2 != pinned $3"
    fi
  }
  pin_optional series "$series" "$PIN_SERIES"
  pin_optional dormant_brackets "$dormant" "$PIN_DORMANT_BRACKETS"
  pin_optional parent_brackets "$parent_brackets" "$PIN_PARENT_BRACKETS"
fi

echo "== 4. scan red control: dormancy collection off must turn it red =="
red_late_rc=0
timeout 1800 "$PROBE" --scan --entity-interp-red-late --tf-root "$TF_WIN" "$DEMO_WIN" > "$OUT/scan-red-late.txt" 2> "$OUT/scan-red-late.err" || red_late_rc=$?
echo "$red_late_rc" > "$OUT/scan-red-late.rc"
red_line=$(grep -a 'entity_interp_check=' "$OUT/scan-red-late.txt" | tail -1)
if [ -z "$red_line" ]; then
  bad "red-late scan printed no entity_interp_ summary line (fail-closed)"
else
  echo "  red-late: $red_line"
  red_check=$(field_of "$red_line" entity_interp_check)
  red_dormant=$(field_of "$red_line" entity_interp_dormant_brackets)
  [ "$red_check" = "FAIL" ] && ok "red-late check=FAIL" || bad "red-late check='${red_check:-<none>}' (must be FAIL; a blind check would stay green)"
  [ "$red_dormant" = "0" ] && ok "red-late dormant_brackets=0" || bad "red-late dormant_brackets='${red_dormant:-<none>}' (expect 0)"
  [ "$red_late_rc" -ne 0 ] && ok "red-late scan exits non-zero (rc=$red_late_rc)" || bad "red-late scan exited 0 with a FAIL check"
fi

if [ "$fail" -ne 0 ]; then
  verdict FAIL "series=${series:-?} dormant=${dormant:-?} check=${verdict_field:-?}"
  exit 1
fi
verdict PASS "series=$series dormant=$dormant parent=$parent_brackets check=PASS"
exit 0
