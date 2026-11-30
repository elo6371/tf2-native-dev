#!/usr/bin/env bash
# lt2-bsp-capture.sh -- LT-2 (BSP worldlights arm) capture / reading gate.
#
# WHAT THIS PROVES, AND WITH WHICH FRAMES
#   A-column (LT-2-ACCEPTANCE.md 0/4): with --worldlights-bsp on the capture log
#   must carry exactly
#       capture: worldlights-bsp arm=1 parsed=<n> kept=<n> selected=<n>
#   together with the pre-existing "capture: lights ..." line, and selected<=4.
#   parsed>0 (the lump was really decoded), kept<parsed (the r_worldlightmin cull
#   removed something), 1<=selected<=4 (the Top-4 cap).
#   B-column (1): OFF runs must read worldlightsBsp=0 parsed=0 selected=0, print
#   NO "capture: worldlights-bsp" line at all, and be byte-identical (stdout,
#   stderr, argv, frame sha256) to the same run of the baseline exe.
#
# WHY THE FRAMES ARE COMPARED, NOT JUST THE LOG
#   A trace line is a reading, not a pixel. Mutation M4 deletes the post-select
#   cbuffer upload: the capture line still reads selected=4 while the frame is
#   untouched. So the ON frame at a tick must DIFFER from the OFF frame at the
#   same tick (tools/bmp-frame-delta.py). Identical means the arm never reached
#   the pixel and the reading is a lie.
#
# COLOUR GATE (D-42)
#   colors<=2, or one colour over >95% of the frame, is INVALID: never PASS,
#   never FAIL. tools/frame-validity-gate.sh owns that rule.
#
# GEOMETRY
#   1280x720 is the OUTER window; the capture is the 1264x681 client area.
#
# Usage: bash tools/lt2-bsp-capture.sh full|pair|on [suffix]
#   full  OFF byte-identity at alpha/beta pins + ON reading + pixel delta
#   pair  one OFF and one ON run at LT2_TICK + both readings + pixel delta
#         (the mutation workhorse: cheap tick, same checks as full)
#   on    one ON run, reading checks only
# Env: LT2_EXE (native/build-lt2/tf2_demo_native.exe)
#      LT2_BASELINE_EXE (native/build-base/tf2_demo_native.exe)
#      LT2_TICK (2000), LT2_ALPHA_TICK (64161), LT2_BETA_TICK (26866)
#      LT2_OUT (.scratch/lt2-capture), LT2_EXPECT (1264x681)
# Exit: 0 every reading matched; 1 a claim failed; 2 usage/environment;
#       3 the ON reading is RED (missing/wrong token).
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
export LC_ALL=C
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

EXE="${LT2_EXE:-native/build-lt2/tf2_demo_native.exe}"
BASE_EXE="${LT2_BASELINE_EXE:-native/build-base/tf2_demo_native.exe}"
TF="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
DEMO="E:/demo测试/cp_sultry_b8a/STV/f63a7a2040379d7d6a8414f76bbb81dc_matcha-20260703-1442-cp_sultry_b8a.dem"
VIEWMODEL="models/weapons/v_models/v_scattergun_scout.mdl"
TICK="${LT2_TICK:-2000}"
ALPHA_TICK="${LT2_ALPHA_TICK:-64161}"
BETA_TICK="${LT2_BETA_TICK:-26866}"
OUT="${LT2_OUT:-.scratch/lt2-capture}"
EXPECT="${LT2_EXPECT:-1264x681}"
MODE="${1:-full}"
SUFFIX="${2:-run}"

[ -e "$EXE" ] || { echo "FATAL: missing exe: $EXE" >&2; exit 2; }
[ -e "$DEMO" ] || { echo "FATAL: missing demo: $DEMO" >&2; exit 2; }
# "test -d" returns false for this path in this MSYS shell even though it exists
# (it is a Windows reparse point); "ls -d" follows it, so that is the check.
ls -d "$TF" >/dev/null 2>&1 || { echo "FATAL: missing tf root: $TF" >&2; exit 2; }
mkdir -p "$OUT" || exit 2

. "$(dirname "$0")/../verify-iso.sh"
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-lt2bsp.XXXXXX") || exit 2
ISO_SETTINGS="$ISO_DIR/settings.ini"
ISO_UI="$ISO_DIR/ui.ini"
iso_seed_gate_settings "$ISO_DIR" || { echo "FATAL: iso seed failed" >&2; exit 2; }
iso_chain_exit "$ISO_DIR"

abs_win_path() {
  case "$1" in
    /*|[A-Za-z]:*) cygpath -m "$1" ;;
    *)            cygpath -m "$PWD/$1" ;;
  esac
}
sha() { sha256sum "$1" | cut -d' ' -f1; }
say() { echo "$@"; }

{
  echo "exe=$(sha "$EXE") path=$EXE"
  [ -e "$BASE_EXE" ] && echo "baseline_exe=$(sha "$BASE_EXE") path=$BASE_EXE"
  echo "settings_ini=$(sha "$ISO_SETTINGS")"
  # ui.ini is written by the product itself, so it has no fixture to compare
  # against; what matters is that every run STARTS from the same state, which
  # run() enforces by deleting it first.
  echo "ui_ini=product-written, deleted before every run"
  echo "demo=$(sha "$DEMO")"
  echo "window=1280x720 expect=$EXPECT tick=$TICK alpha=$ALPHA_TICK beta=$BETA_TICK"
} > "$OUT/manifest-$SUFFIX.txt"

run() { # run <exe> <tag> <tick> [args...]
  local exe="$1" tag="$2" tick="$3"; shift 3
  rm -f "$OUT/$tag.bmp" "$OUT/$tag.trace" "$OUT/$tag.out" "$OUT/$tag.err" "$OUT/$tag.argv.txt"
  # Hermetic start: the product creates ui.ini as it runs, and a leftover one
  # would make run N start from run N-1's HUD state. Deleting it (not
  # regenerating it) is what makes baseline and LT-2 comparable and the rerun a
  # real determinism test.
  rm -f "$ISO_UI"
  {
    echo "$(basename "$exe")"
    echo --tf-root;          echo "$TF"
    echo --demo;             echo "$DEMO"
    echo --audio-disabled
    echo --hidden-window
    echo --window-size;      echo 1280x720
    echo --settings-file;    echo "$(abs_win_path "$ISO_SETTINGS")"
    echo --ui-settings-file; echo "$(abs_win_path "$ISO_UI")"
    echo --capture-tick;     echo "$tick"
    echo --capture-frame;    echo "$(abs_win_path "$OUT/$tag.bmp")"
    echo --viewmodel;        echo "$VIEWMODEL"
    echo --viewmodel-render; echo companion
    printf '%s\n' "$@"
  } > "$OUT/$tag.argv.txt"
  TF2_NATIVE_TRACE="$(abs_win_path "$OUT/$tag.trace")" \
  timeout 420 "$exe" \
    --tf-root "$TF" --demo "$DEMO" --audio-disabled --hidden-window \
    --window-size 1280x720 \
    --settings-file "$(abs_win_path "$ISO_SETTINGS")" \
    --ui-settings-file "$(abs_win_path "$ISO_UI")" \
    --capture-tick "$tick" \
    --capture-frame "$(abs_win_path "$OUT/$tag.bmp")" \
    --viewmodel "$VIEWMODEL" --viewmodel-render companion \
    "$@" > "$OUT/$tag.out" 2> "$OUT/$tag.err"
  local rc=$?
  local bmp=none; [ -e "$OUT/$tag.bmp" ] && bmp=$(sha "$OUT/$tag.bmp")
  {
    echo "tag=$tag rc=$rc"
    echo "settings_ini=$(sha "$ISO_SETTINGS")"
    if [ -e "$ISO_UI" ]; then echo "ui_ini=$(sha "$ISO_UI")"; else echo "ui_ini=absent"; fi
    if [ -e "$OUT/$tag.bmp" ]; then echo "bmp=$(sha "$OUT/$tag.bmp")"; fi
  } > "$OUT/$tag.shas"
  say "  run $tag rc=$rc bmp=$bmp"
  return $rc
}

line() { grep -aE "$2" "$OUT/$1.out" 2>/dev/null | tail -1; }
num() { printf '%s\n' "$1" | sed -n "s/.*$2=\([0-9][0-9]*\).*/\1/p"; }
frame_ok() { bash tools/frame-validity-gate.sh --expect "$EXPECT" --label "$2" "$OUT/$1.bmp"; }

fail=0
ON_RED=1

check_on() { # check_on <tag>
  local tag="$1"
  ON_RED=0
  local l; l=$(line "$tag" '^capture: worldlights-bsp ')
  if [ -z "$l" ]; then echo "  FAIL ON missing 'capture: worldlights-bsp' line"; ON_RED=1; return; fi
  say "  $(printf '%s' "$l")"
  local arm parsed kept sel
  arm=$(num "$l" arm); parsed=$(num "$l" parsed); kept=$(num "$l" kept); sel=$(num "$l" selected)
  [ "${arm:-0}" = "1" ] || { echo "  FAIL ON arm!=1 (got ${arm:-none})"; ON_RED=1; }
  if [ -n "${parsed:-}" ] && [ "$parsed" -gt 0 ]; then :; else echo "  FAIL ON parsed<=0 (got ${parsed:-none})"; ON_RED=1; fi
  if [ -n "${kept:-}" ] && [ -n "${parsed:-}" ] && [ "$kept" -lt "$parsed" ]; then :; else echo "  FAIL ON kept>=parsed (cull removed nothing: kept=${kept:-none} parsed=${parsed:-none})"; ON_RED=1; fi
  if [ -n "${sel:-}" ] && [ "$sel" -ge 1 ] && [ "$sel" -le 4 ]; then :; else echo "  FAIL ON selected out of 1..4 (got ${sel:-none})"; ON_RED=1; fi
  local ll; ll=$(line "$tag" '^capture: lights ')
  if [ -z "$ll" ]; then echo "  FAIL ON missing 'capture: lights' line"; ON_RED=1; else say "  $(printf '%s' "$ll")"; fi
  local upl; upl=$(num "$ll" uploaded)
  if [ -n "${upl:-}" ] && [ "${upl}" = "${sel}" ]; then :; else echo "  FAIL ON lights uploaded=${upl:-none} != selected=${sel:-none}"; ON_RED=1; fi
  local tl; tl=$(grep -a 'worldlights-bsp:' "$OUT/$tag.trace" 2>/dev/null | tail -1)
  say "  trace: ${tl:-none}"
  case "$tl" in *worldlightsBsp=1*) : ;; *) echo "  FAIL ON trace worldlightsBsp!=1"; ON_RED=1 ;; esac
  local tparsed; tparsed=$(num "$tl" parsed)
  if [ "${tparsed:-x}" = "${parsed:-y}" ]; then :; else echo "  FAIL ON trace parsed=${tparsed:-none} != capture parsed=${parsed:-none}"; ON_RED=1; fi
}

check_off() { # check_off <tag>
  local tag="$1"
  if grep -qa 'capture: worldlights-bsp' "$OUT/$tag.out"; then
    echo "  FAIL OFF printed a 'capture: worldlights-bsp' line (must print none)"; fail=1
  fi
  local tl; tl=$(grep -a 'worldlights-bsp:' "$OUT/$tag.trace" 2>/dev/null | tail -1)
  say "  trace: ${tl:-none}"
  for kv in worldlightsBsp=0 parsed=0 selected=0; do
    case "$tl" in *" $kv"*) : ;; *) echo "  FAIL OFF trace missing $kv"; fail=1 ;; esac
  done
  case "$tl" in *source=off-no-lump-read*) : ;; *) echo "  FAIL OFF trace source!=off-no-lump-read"; fail=1 ;; esac
}

delta_check() { # delta_check <off-tag> <on-tag>
  if [ ! -e "$OUT/$1.bmp" ] || [ ! -e "$OUT/$2.bmp" ]; then
    echo "  FAIL cannot compare frames (missing bmp)"; fail=1; return
  fi
  local d dpix
  d=$(python tools/bmp-frame-delta.py "$OUT/$1.bmp" "$OUT/$2.bmp" 2>&1 | tail -1)
  say "  delta $1 vs $2: $d"
  # Exact-token match: a plain ".*differing=" would also hit
  # mean_delta_on_differing= and read a one-digit number.
  dpix=$(printf '%s' "$d" | tr ' ' '\n' | sed -n 's/^differing=\([0-9][0-9]*\)$/\1/p')
  if [ -n "${dpix:-}" ] && [ "$dpix" -gt 0 ]; then say "  ok ON reaches the pixel ($dpix pixels differ)"
  else echo "  FAIL ON frame identical to OFF frame -- arm never reached the pixel"; fail=1; fi
}

case "$MODE" in
on)
  echo "== LT-2 ON structural run tick=$TICK tag=$SUFFIX"
  run "$EXE" "on-$SUFFIX" "$TICK" --worldlights-bsp on || { echo "  FAIL ON run rc!=0"; exit 3; }
  check_on "on-$SUFFIX"
  [ "$ON_RED" -eq 0 ] || { echo "LT2-BSP-ON=RED tag=$SUFFIX"; exit 3; }
  echo "LT2-BSP-ON=GREEN tag=$SUFFIX"; exit 0
  ;;
pair)
  echo "== LT-2 pair run tick=$TICK tag=$SUFFIX"
  run "$EXE" "off-$SUFFIX" "$TICK" || { echo "  FAIL OFF run rc!=0"; fail=1; }
  run "$EXE" "on-$SUFFIX"  "$TICK" --worldlights-bsp on || { echo "  FAIL ON run rc!=0"; fail=1; }
  check_off "off-$SUFFIX"
  check_on  "on-$SUFFIX"; [ "$ON_RED" -eq 0 ] || fail=1
  frame_ok "off-$SUFFIX" "off-$SUFFIX" || fail=1
  frame_ok "on-$SUFFIX"  "on-$SUFFIX"  || fail=1
  delta_check "off-$SUFFIX" "on-$SUFFIX"
  if [ "$fail" -eq 0 ]; then echo "LT2-BSP-PAIR=PASS tag=$SUFFIX"; exit 0; fi
  echo "LT2-BSP-PAIR=FAIL tag=$SUFFIX"; exit 1
  ;;
full) ;;
*) echo "usage: $0 full|pair|on [suffix]" >&2; exit 2 ;;
esac

echo "== manifest"; sed 's/^/  /' "$OUT/manifest-$SUFFIX.txt"

echo "== OFF byte-identity (baseline vs LT-2 exe, alpha=$ALPHA_TICK beta=$BETA_TICK)"
if [ -e "$BASE_EXE" ]; then
  for pair in "alpha:$ALPHA_TICK" "beta:$BETA_TICK"; do
    name=${pair%%:*}; tick=${pair##*:}
    run "$BASE_EXE" "base-off-$name-$SUFFIX" "$tick" >/dev/null || { echo "  FAIL baseline run $name rc!=0"; fail=1; continue; }
    run "$EXE"      "off-$name-$SUFFIX"      "$tick" >/dev/null || { echo "  FAIL LT-2 OFF run $name rc!=0"; fail=1; continue; }
    frame_ok "base-off-$name-$SUFFIX" "base-off-$name" || fail=1
    frame_ok "off-$name-$SUFFIX"      "off-$name"      || fail=1
    for what in out err argv.txt bmp; do
      a="$OUT/base-off-$name-$SUFFIX.$what"; b="$OUT/off-$name-$SUFFIX.$what"
      if [ ! -e "$a" ] || [ ! -e "$b" ]; then echo "  FAIL $name missing $what"; fail=1; continue; fi
      if [ "$what" = "argv.txt" ]; then
        # argv.txt differs by construction in exactly one line: the value of
        # --capture-frame carries the tag, so the baseline run and the LT-2 run
        # cannot share it without overwriting each other's frame. Mask that one
        # value and compare the rest of the command line byte for byte; the raw
        # shas are still reported so the difference is visible, not hidden.
        na="$OUT/$name-na.txt"; nb="$OUT/$name-nb.txt"
        sed -E 's#^.*\.bmp$#<capture-frame>#' "$a" > "$na"
        sed -E 's#^.*\.bmp$#<capture-frame>#' "$b" > "$nb"
        sa=$(sha "$na"); sb=$(sha "$nb"); rm -f "$na" "$nb"
        ra=$(sha "$a"); rb=$(sha "$b")
        if [ "$sa" = "$sb" ]; then
          say "  ok $name argv.txt identical once --capture-frame is masked (sha=$sa)"
          [ "$ra" = "$rb" ] || say "     raw differ only in the capture-frame path: base=$ra lt2=$rb"
        else echo "  FAIL $name argv.txt DIFFERS beyond --capture-frame base=$sa lt2=$sb"; fail=1; fi
        continue
      fi
      sa=$(sha "$a"); sb=$(sha "$b")
      if [ "$sa" = "$sb" ]; then say "  ok $name $what identical sha=$sa"
      else echo "  FAIL $name $what DIFFERS base=$sa lt2=$sb"; fail=1; fi
    done
    check_off "off-$name-$SUFFIX"
  done
  run "$EXE" "off-alpha-r2-$SUFFIX" "$ALPHA_TICK" >/dev/null || { echo "  FAIL determinism rerun rc!=0"; fail=1; }
  for what in out err bmp; do
    a="$OUT/off-alpha-$SUFFIX.$what"; b="$OUT/off-alpha-r2-$SUFFIX.$what"
    if [ "$(sha "$a")" = "$(sha "$b")" ]; then say "  ok determinism (rerun) $what identical"
    else echo "  FAIL determinism (rerun) $what differs -- product not deterministic, byte-identity meaningless"; fail=1; fi
  done
  run "$EXE" "offexplicit-$SUFFIX" "$ALPHA_TICK" --worldlights-bsp off >/dev/null || { echo "  FAIL explicit-off run rc!=0"; fail=1; }
  for what in out err bmp; do
    a="$OUT/off-alpha-$SUFFIX.$what"; b="$OUT/offexplicit-$SUFFIX.$what"
    if [ "$(sha "$a")" = "$(sha "$b")" ]; then say "  ok --worldlights-bsp off $what identical to default"
    else echo "  FAIL --worldlights-bsp off $what differs from default"; fail=1; fi
  done
  check_off "offexplicit-$SUFFIX"
else
  echo "  SKIP baseline byte-identity: no baseline exe at $BASE_EXE"
fi

echo "== ON reading (tick=$ALPHA_TICK) + pixel delta vs OFF"
run "$EXE" "on-alpha-$SUFFIX" "$ALPHA_TICK" --worldlights-bsp on || { echo "  FAIL ON run rc!=0"; fail=1; }
check_on "on-alpha-$SUFFIX"; [ "$ON_RED" -eq 0 ] || fail=1
frame_ok "on-alpha-$SUFFIX" "on-alpha" || fail=1
delta_check "off-alpha-$SUFFIX" "on-alpha-$SUFFIX"

if [ "$fail" -eq 0 ]; then echo "LT2-BSP-CAPTURE=PASS suffix=$SUFFIX"; exit 0; fi
echo "LT2-BSP-CAPTURE=FAIL suffix=$SUFFIX"
exit 1
