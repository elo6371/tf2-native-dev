#!/usr/bin/env bash
# db1-parent-parity-check.sh -- DB-1: the cart prop parent chain, three ticks,
# against the community reference parser.
#
# WHY THIS EXISTS
#   DB-1's acceptance is a reading, not a story: at three ticks of the pl_upward
#   recording, every entity's WORLD position computed by the product must be
#   within 1.0 unit of the same entity's world position computed by the reference
#   parser (TF2 Demo Analyser's recording.rs parent-chain formula). The two
#   inputs already existed:
#     reference  /d/tmp-analyser/db1-harness/out/parents-3ticks.txt
#     product    demo_open_probe --scan --parent-rows <ticks>
#   and native/tools/db1_parent_parity.py compares them, with its own 7-case
#   self-test (native/tools/db1_parent_parity.py:279). Nothing in a chain called
#   the pair, so the claim had no shell gate.
#
# WHAT THIS GATE ASSERTS
#   1  The reference dump and the recording are the bytes DB-1 pinned (sha256);
#      a substituted recording or dump is refused, not silently paired.
#   2  db1_parent_parity.py --self-test passes all 7 cases first. A comparator
#      that cannot turn red is not evidence, so it is tested before it judges.
#   3  demo_open_probe emits a 'parent_rows tick=... rows=...' summary for every
#      tick the reference names, and at least one 'parent_row' row. A missing
#      summary/row is a FAIL, never an empty comparison.
#   3b The two lifecycle readings the unpaired rows are classified against:
#      entity 605/476 resolve before the wire's explicit-delete list (server
#      tick 11390) and are absent after it; entity 1055 merges the class-303
#      baseline created by svc_UpdateStringTable (origin 0,0,0 parent 8) at the
#      two ticks the reference names it as CTFShotgunBuildingRescue.
#   3c Class A (owner ruling 2026-12-02): a parent link with no m_vecOrigin (the
#      CTFViewModel case) is a unit transform, so the child resolves with its own
#      local origin as the reference's world_of() does. Rows 472@11871,
#      815@39704 and 757@79235 must resolve at their local origin; the
#      origin-less viewmodel itself must still be refused.
#   4  The comparator's verdict is exactly DB1-PARENT-PARITY=PASS (rc 0). Its
#      full PASS condition is: every reference row paired and within 1.0 unit,
#      AND over == unpaired == product_only == 0. product_only (rows the product
#      emits that the reference never names) is a failure too, alongside parent
#      index, attachment and malformed-row checks
#      (native/tools/db1_parent_parity.py:177-195). This gate adds no tolerance
#      of its own.
#
# DB-1 CONTRACT ALIGNMENT (2026-12-02)
#   The reference emits parented entities only: its handle_target returns None
#   for an empty/invalid handle (db1-harness/src/main.rs:61-67,267-271). The
#   probe emits every live entity, so every unparented row used to be
#   structurally "product-only" (~1716 rows). The comparator now skips exactly
#   those rows (parentIndex == '-'); a product-only row WITH a parent index is
#   still a failure. The self-test's two extra cases pin both directions. The
#   probe is untouched on purpose: dynamic-brush-check.sh:339-348 consumes the
#   same --parent-rows dump for unparented moving brush entities.
#
# THE TICK LIST IS READ FROM THE REFERENCE
#   The audit note for this task names ticks 11871,14901,17199, but the dump on
#   disk declares 11871,39704,79235 (re-verified 2026-12-02 against the
#   regenerated dump). Hardcoding either list
#   would either fail every run (mismatched tick sets) or silently test a
#   different scene. This gate derives the tick list from the reference's own
#   'tick=' headers and prints it. If the dump is regenerated, the gate follows
#   it; the sha256 pin is what notices that it changed, and the operator updates
#   the pin deliberately.
#
# SETTINGS
#   This gate launches probes, not the product, so no settings file is consumed.
#   It still seeds the verify-iso directory and requires --exe/--exe-sha as the
#   tree's product identity; the probe and product must come from the same build.
#
# Usage: bash db1-parent-parity-check.sh --probe PATH --probe-sha SHA --exe PATH --exe-sha SHA [options]
#   --demo PATH        recording (default the pl_upward_f12 demo the reference names)
#   --demo-sha SHA     expected recording sha256 (default pinned below)
#   --reference PATH   reference dump (default /d/tmp-analyser/db1-harness/out/parents-3ticks.txt)
#   --reference-sha SHA expected dump sha256 (default pinned below)
#   --tf-root DIR      Team Fortress 2/tf (default the installed tree)
#   --out DIR          output dir (default evidence/db1-parent-parity)
#   --unlocked         accepted (probe-only: no product launch, no lock needed)
#   --self-test        static check, launches nothing
# Exit: 0 PASS, 1 FAIL, 2 missing/invalid input.
# Last line: DB1-PARENT-PARITY-CHECK=PASS|FAIL ...
set -uo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$SCRIPT_DIR"
cd "$REPO_ROOT" || exit 2
. "$REPO_ROOT/tools/gate-lib.sh"

EXE=""
EXE_SHA=""
PROBE=""
PROBE_SHA=""
DEMO="D:/TF2_Demo_Player/testdata/demos/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem"
# The reference harness recorded this sha beside its dump: demo.sha256.
DEMO_SHA="7e047aff1f7743915e355eac907a95dc3d981aa0fae5591b6b15346fb77dc4a3"
REFERENCE="/d/tmp-analyser/db1-harness/out/parents-3ticks.txt"
# sha256 of the DB-1 reference dump on disk (regenerated 2026-12-02).
#
# STALE-INPUT ATTRIBUTION (2026-12-02): the previous dump
# (4dedc9db4e67a3b3aa05874c578034ebf08857d71c5ffe3868782116a021bf7e, kept at
# /d/tmp-analyser/db1-harness/out/parents-3ticks-20261126.txt) was written before
# the reference harness's 2026-11-26 11:28 fixes for PVS Leave preservation,
# props() baseline merge, and server-tick scheduling. It carried a different
# state for every residual DB-1 red (244-250 @11871, the invalid moveparent on
# 255/510/966, 654, 319/321, and 243 + the reference-only rows); the product and
# the current harness agree on all of them. The dump was regenerated at the same
# three ticks with the current harness, and this pin is that new dump. Do not
# silently substitute a dump under this pin.
#
# ACCOUNTING CORRECTION (follow-up to ba09894f): that commit's message said
# "434/442 rows agree <=1.0", which overstates the result. The honest reading of
# the .scratch comparison was: paired=434, of which 430 are within 1.0 (4 exceed
# it); plus product_only=1589 (all unparented). That reading was against the
# stale 2026-11-26 dump and is superseded by the regeneration above.
#
# HARNESS FIX (2026-12-02, follow-up to ef232c11): the 2fc53ce0 dump was still
# produced by a harness that kept a slot named in packet.removed_entities. That
# list is the server's explicit-delete path ([S] engine/sv_ents_write.cpp:813-857
# SV_WriteDeletions; engine/client.cpp:1313-1323 ReadDeletions), and the
# analyser's own handler forgets those ids ([DA] src/player/recording.rs:
# 1097-1099 "for removed in &packet.removed_entities { self.forget(*id) }").
# Keeping them put three phantom rows in the dump: entity 605 (CDynamicProp) and
# its parent 476 (CBaseDoor), deleted at server tick 11390, appeared at 11871,
# 39704 and 79235. The harness now applies recording.rs's rule
# (/d/tmp-analyser/db1-harness/src/main.rs, after the entity loop); the same
# three ticks were regenerated and the dump lost exactly those three rows
# (442 -> 439, 605/476 gone, 1055's two rows unchanged). The old dump is kept at
# /d/tmp-analyser/db1-harness/out/parents-3ticks-preharnessfix-20261202.txt
# (sha256 2fc53ce0...) with a source copy at src/main.rs.pre-removed-entities-
# 20261202.bak. This pin is the regenerated dump; do not substitute one silently.
REFERENCE_SHA="ae6de58e035c340a1a82a5a2cbec89b39e702593066df2b4a2496cdecfdcb33c"
TF_ROOT="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
OUT="$REPO_ROOT/evidence/db1-parent-parity"
UNLOCKED=0
SELF_TEST=0
PY="${DB1_PYTHON:-}"

usage() { sed -n '2,80p' "$0" | sed 's/^# \{0,1\}//'; }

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
    --demo-sha) DEMO_SHA="${2:?--demo-sha needs a sha256}"; shift 2 ;;
    --demo-sha=*) DEMO_SHA="${1#--demo-sha=}"; shift ;;
    --reference) REFERENCE="${2:?--reference needs a path}"; shift 2 ;;
    --reference=*) REFERENCE="${1#--reference=}"; shift ;;
    --reference-sha) REFERENCE_SHA="${2:?--reference-sha needs a sha256}"; shift 2 ;;
    --reference-sha=*) REFERENCE_SHA="${1#--reference-sha=}"; shift ;;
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
verdict() { echo "DB1-PARENT-PARITY-CHECK=$1 $2"; }
die() { echo "FAIL: $2" >&2; verdict FAIL "reason=$1"; exit 2; }

sha_of() { gl_sha256 "$1" 2>/dev/null || true; }

find_python() {
  local candidate
  for candidate in "$PY" \
    "C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe" \
    "C:/Users/Administrator/AppData/Local/Programs/Python/Python310/python.exe" \
    python python3 py; do
    [ -n "$candidate" ] || continue
    if [ -x "$candidate" ] || command -v "$candidate" >/dev/null 2>&1; then
      printf '%s' "$candidate"; return 0
    fi
  done
  return 1
}

if [ "$SELF_TEST" -eq 1 ]; then
  PY=$(find_python) || { echo "SELF-TEST=FAIL no-python" >&2; verdict FAIL "reason=self-test"; exit 1; }
  st_tmp=$(mktemp "${TMPDIR:-/tmp}/db1-selftest.XXXXXX") || { verdict FAIL "reason=self-test"; exit 1; }
  "$PY" native/tools/db1_parent_parity.py --self-test > "$st_tmp" 2>&1
  rc=$?
  out=$(cat "$st_tmp")
  rm -f "$st_tmp"
  if [ "$rc" -ne 0 ] || ! printf '%s\n' "$out" | grep -q '^DB1-PARENT-PARITY-SELFTEST=PASS 7/7'; then
    echo "$out" >&2
    verdict FAIL "reason=self-test"
    exit 1
  fi
  echo "SELF-TEST=PASS script=$SCRIPT_DIR/db1-parent-parity-check.sh"
  verdict PASS "mode=self-test"
  exit 0
fi

EXE="$(abs_path "$EXE")"
PROBE="$(abs_path "$PROBE")"
DEMO="$(abs_path "$DEMO")"
REFERENCE="$(abs_path "$REFERENCE")"
OUT="$(abs_path "$OUT")"

gl_require_explicit_bin "tf2_demo_native" "$EXE" "$EXE_SHA" "--exe" || die "exe-unverified" "explicit --exe and --exe-sha did not verify"
gl_require_explicit_bin "demo_open_probe" "$PROBE" "$PROBE_SHA" "--probe" || die "probe-unverified" "explicit --probe and --probe-sha did not verify"
[ -f "$DEMO" ] || die "demo-missing" "recording not found: $DEMO"
[ -f "$REFERENCE" ] || die "reference-missing" "DB-1 reference dump not found: $REFERENCE (external artifact; pass --reference/--reference-sha)"
[ -e "$TF_ROOT" ] || die "tf-root-missing" "tf root not found: $TF_ROOT"
[ -f native/tools/db1_parent_parity.py ] || die "comparator-missing" "native/tools/db1_parent_parity.py is not in this tree"

. "$REPO_ROOT/verify-iso.sh"
ISO_DIR="$(mktemp -d "${TMPDIR:-/tmp}/tf2-db1.XXXXXX")" || die "iso-mkdtemp" "cannot create an isolated settings directory"
iso_seed_gate_settings "$ISO_DIR" || die "iso-seed" "cannot seed the gate settings fixture"
iso_chain_exit "$ISO_DIR"
mkdir -p "$OUT" || die "out-mkdir" "cannot create $OUT"

echo "  product=$EXE sha256=$(sha_of "$EXE")"
echo "  probe=$PROBE sha256=$(sha_of "$PROBE")"
echo "  demo=$DEMO"
echo "  reference=$REFERENCE"

fail=0
bad() { echo "  FAIL $*"; fail=1; }
ok() { echo "  OK   $*"; }

echo "== 1. input identity =="
demo_sha=$(sha_of "$DEMO")
[ "$demo_sha" = "$DEMO_SHA" ] && ok "recording sha256=$demo_sha" || bad "recording sha256=$demo_sha, pinned $DEMO_SHA"
ref_sha=$(sha_of "$REFERENCE")
[ "$ref_sha" = "$REFERENCE_SHA" ] && ok "reference sha256=$ref_sha" || bad "reference sha256=$ref_sha, pinned $REFERENCE_SHA"

echo "== 2. the comparator's own self-test =="
PY=$(find_python) || die "no-python" "no python interpreter found (set DB1_PYTHON)"
"$PY" native/tools/db1_parent_parity.py --self-test > "$OUT/selftest.txt" 2>&1
st_rc=$?
cat "$OUT/selftest.txt"
if [ "$st_rc" -eq 0 ] && grep -q '^DB1-PARENT-PARITY-SELFTEST=PASS 7/7' "$OUT/selftest.txt"; then
  ok "db1_parent_parity.py self-test PASS 7/7"
else
  bad "db1_parent_parity.py self-test rc=$st_rc (a comparator that cannot turn red is not evidence)"
fi

echo "== 3. the probe dump =="
# The header line is 'tick=<n> entities=<m>', so with -F= field 2 is
# '<n> entities' -- the count would be glued onto the tick. Take the first
# whitespace token and strip its 'tick=' prefix instead.
TICKS=$(tr -d '\r' < "$REFERENCE" | awk '/^tick=[0-9]+/{t=$1; sub(/^tick=/,"",t); printf "%s%s", sep, t; sep=","}')
TICK_COUNT=$(printf '%s' "$TICKS" | awk -F, '{print NF}')
if [ -z "$TICKS" ] || [ "$TICK_COUNT" -lt 1 ]; then
  die "reference-no-ticks" "the reference declares no 'tick=' header: $REFERENCE"
fi
echo "  ticks from the reference: $TICKS"
DUMP="$OUT/product-parent-rows.txt"
ERR="$OUT/product-parent-rows.err"
DEMO_WIN="$(win_path "$DEMO")"
TF_WIN="$(win_path "$TF_ROOT")"
probe_rc=0
timeout 1800 "$PROBE" --scan --parent-rows "$TICKS" --tf-root "$TF_WIN" "$DEMO_WIN" > "$DUMP" 2> "$ERR" || probe_rc=$?
echo "$probe_rc" > "$OUT/product-parent-rows.rc"
if [ "$probe_rc" -ne 0 ]; then
  bad "demo_open_probe rc=$probe_rc (stderr: $ERR)"
elif [ ! -s "$DUMP" ]; then
  bad "demo_open_probe wrote an empty dump (fail-closed)"
else
  summaries=$(awk -F'\t' '$1=="parent_rows"{n++} END{print n+0}' "$DUMP")
  rows=$(awk -F'\t' '$1=="parent_row"{n++} END{print n+0}' "$DUMP")
  if [ "${summaries:-0}" -eq "$TICK_COUNT" ]; then
    ok "probe wrote one parent_rows summary per tick ($summaries)"
  else
    bad "probe wrote ${summaries:-0} parent_rows summaries, expected $TICK_COUNT"
  fi
  if [ "${rows:-0}" -gt 0 ]; then
    ok "probe wrote $rows parent_row lines"
  else
    bad "probe wrote no parent_row lines (fail-closed: an empty dump is not a pass)"
  fi
fi

echo "== 3b. DB-1 lifecycle pins (B: explicit delete, C: instance-baseline update) =="
# B -- entity 605 (CDynamicProp) and its parent 476 (CBaseDoor) are alive at the
# first checkpoint (net tick 11057, packet 1) and resolved there; the wire's
# explicit-delete list names BOTH at server tick 11390 / packet 334
# (SV_WriteDeletions, engine/sv_ents_write.cpp:813-857; consumed by
# engine/client.cpp:1313-1323 ReadDeletions). The product applies that list, so
# 605/476 are absent at every later tick. The DB-1 reference harness keeps them
# only because it ignores packet.removed_entities -- the analyser's own
# recording handler forgets them (work/_refs_demostf is not the harness:
# src/player/recording.rs:1097-1099). This pins the product's lifecycle reading
# so a change that stops applying the delete list (or stops resolving the
# pre-delete checkpoint) is named.
LIFE_DUMP="$OUT/lifecycle-early-rows.txt"
life_rc=0
timeout 1800 "$PROBE" --scan --parent-rows 11389 --tf-root "$TF_WIN" "$DEMO_WIN" > "$LIFE_DUMP" 2> "$LIFE_DUMP.err" || life_rc=$?
if [ "$life_rc" -ne 0 ]; then
  bad "B lifecycle probe rc=$life_rc (stderr: $LIFE_DUMP.err)"
else
  alive=$(awk -F'\t' '$1=="parent_row" && $2==11389 && $4==605 && $5=="CDynamicProp" && $9==476 && $11==1 && $12=="762.0000,544.0000,710.0000"' "$LIFE_DUMP" | head -1)
  if [ -n "$alive" ]; then
    ok "B 605 alive at resolved tick 11057: parent=476 world=762.0000,544.0000,710.0000"
  else
    bad "B 605 not resolved under parent 476 before the explicit delete (first checkpoint lost or baseline/parent decode broke)"
  fi
fi
removed_rows=0
for t in 11871 39704 79235; do
  n=$(awk -F'\t' -v t="$t" '$1=="parent_row" && $2==t && ($4==605 || $4==476){n++} END{print n+0}' "$DUMP")
  removed_rows=$((removed_rows + n))
done
if [ "$removed_rows" -eq 0 ]; then
  ok "B 605/476 absent at 11871/39704/79235 (explicit-delete list at server tick 11390 is applied)"
else
  bad "B 605/476 present in $removed_rows rows after the explicit delete (the delete list is no longer applied)"
fi

# C -- class 303 (CTFShotgunBuildingRescue) has no baseline at signon. Source
# creates it when the first instance enters the PVS (SV_EnsureInstanceBaseline,
# engine/sv_packedentities.cpp:63-98), and the demo carries it as
# svc_UpdateStringTable in the SAME packet as entity 1055's EnterPVS. The Enter
# itself carries no props (they equal the baseline), so m_vecOrigin=(0,0,0) and
# m_hMoveParent=8 exist only if the update-string-table entry was filed before
# the entity decode. Both reference rows are world-parented to entity 8.
C_FAIL=0
for spec in "11871:622.2500,1069.8750,558.6250" "39704:-93.2500,-171.0000,720.0000"; do
  t=${spec%%:*}
  want=${spec#*:}
  row=$(awk -F'\t' -v t="$t" '$1=="parent_row" && $2==t && $4==1055 && $5=="CTFShotgunBuildingRescue"' "$DUMP" | head -1)
  if [ -z "$row" ]; then bad "C 1055@$t row missing"; C_FAIL=1; continue; fi
  origin=$(printf '%s\n' "$row" | cut -f6)
  parent=$(printf '%s\n' "$row" | cut -f9)
  okflag=$(printf '%s\n' "$row" | cut -f11)
  world=$(printf '%s\n' "$row" | cut -f12)
  if [ "$origin" != "0.0000,0.0000,0.0000" ]; then bad "C 1055@$t origin=$origin want 0.0000,0.0000,0.0000 (class baseline m_vecOrigin not merged)"; C_FAIL=1; fi
  if [ "$parent" != "8" ]; then bad "C 1055@$t parentIndex=$parent want 8 (class baseline moveparent not merged)"; C_FAIL=1; fi
  if [ "$okflag" != "1" ]; then bad "C 1055@$t ok=$okflag want 1"; C_FAIL=1; fi
  # Same 1.0-unit acceptance the comparator applies; the world itself is checked
  # there too, but this pins it even if the row were later dropped from pairing.
  world_ok=$(printf '%s\n' "$row" | awk -F'\t' -v want="$want" '
    { n=split($12,p,","); m=split(want,w,","); if (n!=3 || m!=3) { print 0; exit }
      d=sqrt((p[1]-w[1])^2+(p[2]-w[2])^2+(p[3]-w[3])^2); print (d<=1.0 ? 1 : 0) }')
  if [ "$world_ok" != "1" ]; then bad "C 1055@$t world=$world farther than 1.0 from $want"; C_FAIL=1; fi
done
[ "$C_FAIL" -eq 0 ] && ok "C 1055 origin=0,0,0 parent=8 resolved at 11871 and 39704"

echo "== 3c. DB-1 Class A: an origin-less CTFViewModel ancestor is a unit transform =="
# Owner ruling (2026-12-02): where a parent link carries no m_vecOrigin, the
# ancestor is a unit transform and the child resolves with its own local origin.
# This is the CTFViewModel case: the networked viewmodel is deliberately not in
# the moveparent hierarchy ([S] CBaseViewModel::SetOwner(), SetParent commented
# out, baseviewmodel_shared.cpp:254-262), so it has no transmitted origin. The
# reference does the same: world_of() returns None for an origin-less entity and
# the caller falls through to the child's own local origin ([DA]
# /d/tmp-analyser/db1-harness/src/main.rs:114-134). Reverting the fallback in
# resolveEntityWorldMatrix() puts these three rows back to ok=0 ("map model has
# no finite live transform"), and this section then goes red by name.
A_FAIL=0
for spec in "11871:472:703" "39704:815:715" "79235:757:703"; do
  t=${spec%%:*}; rest=${spec#*:}; ent=${rest%%:*}; par=${rest#*:}
  row=$(awk -F'\t' -v t="$t" -v e="$ent" '$1=="parent_row" && $2==t && $4==e' "$DUMP" | head -1)
  if [ -z "$row" ]; then bad "A CVGuiScreen $ent@$t row missing"; A_FAIL=1; continue; fi
  cls=$(printf '%s\n' "$row" | cut -f5)
  parent=$(printf '%s\n' "$row" | cut -f9)
  okflag=$(printf '%s\n' "$row" | cut -f11)
  world=$(printf '%s\n' "$row" | cut -f12)
  [ "$cls" = "CVGuiScreen" ] || { bad "A $ent@$t class=$cls want CVGuiScreen"; A_FAIL=1; }
  [ "$parent" = "$par" ] || { bad "A $ent@$t parentIndex=$parent want $par"; A_FAIL=1; }
  # The child's own local origin is (0,0,0), so a unit-transform ancestor must
  # leave its world at (0,0,0) -- exactly the reference row.
  [ "$okflag" = "1" ] || { bad "A $ent@$t ok=$okflag want 1 (origin-less ancestor refused again?)"; A_FAIL=1; }
  [ "$world" = "0.0000,0.0000,0.0000" ] || { bad "A $ent@$t world=$world want 0.0000,0.0000,0.0000"; A_FAIL=1; }
  # The origin-less ancestor itself is NOT the fallback case: the requested
  # entity has no local transform to report, so it must still be refused. This
  # is the distinction the fallback comment names.
  prow=$(awk -F'\t' -v t="$t" -v p="$par" '$1=="parent_row" && $2==t && $4==p' "$DUMP" | head -1)
  if [ -z "$prow" ]; then bad "A parent $par@$t row missing"; A_FAIL=1; continue; fi
  pcls=$(printf '%s\n' "$prow" | cut -f5)
  pok=$(printf '%s\n' "$prow" | cut -f11)
  [ "$pcls" = "CTFViewModel" ] || { bad "A parent $par@$t class=$pcls want CTFViewModel"; A_FAIL=1; }
  [ "$pok" = "0" ] || { bad "A parent $par@$t ok=$pok want 0 (a requested entity with no origin must stay a refusal)"; A_FAIL=1; }
done
[ "$A_FAIL" -eq 0 ] && ok "A 472@11871, 815@39704, 757@79235 resolve through the origin-less CTFViewModel ancestor; the viewmodel itself still refuses"

echo "== 4. the comparator verdict =="
REF_WIN="$(win_path "$REFERENCE")"
DUMP_WIN="$(win_path "$DUMP")"
cmp_rc=0
"$PY" native/tools/db1_parent_parity.py --reference "$REF_WIN" --product "$DUMP_WIN" > "$OUT/parity.txt" 2>&1 || cmp_rc=$?
cat "$OUT/parity.txt"
[ "$cmp_rc" -eq 0 ] && ok "comparator rc=0" || bad "comparator rc=$cmp_rc"
grep -q '^DB1-PARENT-PARITY=PASS ' "$OUT/parity.txt" && ok "DB1-PARENT-PARITY=PASS" || bad "the comparator did not print DB1-PARENT-PARITY=PASS"
# '.*paired=' is greedy and the same report line also carries 'unpaired=0'
# ('paired=' is a suffix of 'unpaired='), so the field is taken with a leading
# space and cut, not with a greedy sed capture.
paired=$(grep -o ' paired=[0-9][0-9]*' "$OUT/parity.txt" | head -1 | cut -d= -f2)
max_delta=$(grep -o ' max_delta=[0-9.][0-9.]*' "$OUT/parity.txt" | head -1 | cut -d= -f2)
[ -n "$paired" ] && [ "$paired" -gt 0 ] && ok "paired=$paired max_delta=$max_delta" || bad "no entity pair was compared (paired='${paired:-<none>}')"

if [ "$fail" -ne 0 ]; then
  verdict FAIL "ticks=$TICKS paired=${paired:-?} max_delta=${max_delta:-?}"
  exit 1
fi
verdict PASS "ticks=$TICKS paired=$paired max_delta=$max_delta"
exit 0
