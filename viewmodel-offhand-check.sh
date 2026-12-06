#!/usr/bin/env bash
# viewmodel-offhand-check.sh -- P0: Spy offhand ViewModel (cloak watch) gate.
#
# Verifies product vmOffhand behavior on E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem:
#   1. Negative control: `--viewmodel-offhand bogus` exits 13 and emits no BMP.
#   2. Play tick 660: empty offhand slot -> zero `scene: vmOffhand` and zero
#      `capture: viewmodel offhand` lines.
#   3. Play tick 900: `v_watch_pocket_spy.mdl` with `EF_NODRAW=1` -> suppressed,
#      zero visible offhand lines and byte-identical to `--viewmodel-offhand off`.
#   4. Play tick 850: `v_watch_pocket_spy.mdl` active -> `draw 20/21` and `holster
#      9/11`, `bones=50`, `capture: viewmodel offhand vertices=29079 ranges=2 bones=50`,
#      and differs from `--viewmodel-offhand off` by >= 2000 bytes.
#   5. Play tick 1408: `v_watch_spy.mdl` active -> `idle ... frame=40/61`, `bones=26`,
#      `capture: viewmodel offhand vertices=10707 ranges=2 bones=26`, deterministic
#      across repeat captures, and differs from `--viewmodel-offhand off` by >= 2000 bytes.
#
# Exit: 0 = PASS, 1 = assertion failed, 2 = required input missing.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")"
ROOT=$PWD

TF=${OFFHAND_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${OFFHAND_DEMO:-E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem}
PRODUCT=${OFFHAND_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
OUT=${OFFHAND_OUT:-$ROOT/evidence/p0-viewmodel-offhand}
TIMEOUT=${OFFHAND_TIMEOUT:-180}
PY=${OFFHAND_PYTHON:-C:/Users/Administrator/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe}
[ -x "$PY" ] || PY=python

if [ ! -x "$PRODUCT" ]; then echo "FATAL: missing product: $PRODUCT" >&2; exit 2; fi
if [ ! -f "$DEMO" ]; then echo "FATAL: missing demo: $DEMO" >&2; exit 2; fi
if [ ! -d "$TF" ]; then echo "FATAL: missing TF2 root: $TF" >&2; exit 2; fi

mkdir -p "$OUT"
rm -f "$OUT"/*.bmp "$OUT"/*.trace "$OUT"/*.stdout

ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-offhand-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated settings directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"
iso_seed_gate_settings "$ISO_DIR" || {
  echo "FATAL: cannot seed isolated gate settings" >&2; exit 2; }
SET_WIN=$(cygpath -m "$ISO_DIR/settings.ini")
UI_WIN=$(cygpath -m "$ISO_DIR/ui.ini")

fail=0
say_ok() { echo "  OK   $*"; }
say_fail() { echo "  FAIL $*"; fail=1; }
sha_of() { sha256sum "$1" 2>/dev/null | cut -d' ' -f1; }

run_capture() { # run_capture <tag> <tick> <mode>
  local tag="$1" tick="$2" mode="$3"
  local trace="$OUT/$tag.trace"
  local bmp="$OUT/$tag.bmp"
  local log="$OUT/$tag.stdout"
  local trace_win=$(cygpath -w "$trace")
  local bmp_win=$(cygpath -m "$bmp")
  TF2_NATIVE_TRACE="$trace_win" timeout "$TIMEOUT" "$PRODUCT" \
    --tf-root "$TF" --demo "$DEMO" \
    --hidden-window --audio-disabled --ui-shell off \
    --window-size 1280x720 --playback-speed 64 \
    --viewmodel-offhand "$mode" \
    --capture-tick "$tick" --capture-frame "$bmp_win" \
    --settings-file "$SET_WIN" --ui-settings-file "$UI_WIN" \
    > "$log" 2>&1
  return $?
}

LOCK_SH=/d/TF2_Native_Delivery/proven/tools/lockrun.sh
run_with_lock() {
  if [ -f "$LOCK_SH" ] && [ "${OFFHAND_UNLOCKED:-0}" != "1" ]; then
    bash "$LOCK_SH" viewmodel-offhand -- "$@"
  else
    "$@"
  fi
}

echo "=== 1/3 negative control: bogus --viewmodel-offhand exits 13 ==="
timeout 30 "$PRODUCT" \
  --tf-root "$TF" --demo "$DEMO" \
  --hidden-window --audio-disabled --ui-shell off \
  --window-size 1280x720 --viewmodel-offhand bogus \
  --capture-tick 1408 --capture-frame "$(cygpath -m "$OUT/bogus.bmp")" \
  --settings-file "$SET_WIN" --ui-settings-file "$UI_WIN" \
  > "$OUT/bogus.stdout" 2>&1
rc_bogus=$?
if [ "$rc_bogus" -eq 13 ]; then say_ok "bogus --viewmodel-offhand exited 13"
else say_fail "bogus --viewmodel-offhand exited $rc_bogus (expected 13)"; fi
if [ ! -e "$OUT/bogus.bmp" ]; then say_ok "bogus run produced no BMP"
else say_fail "bogus run unexpectedly wrote $OUT/bogus.bmp"; fi

echo "=== 2/3 product captures (under lock) ==="
capture_all() {
  run_capture empty660 660 on;   echo "rc_660=$?"
  run_capture nodraw900 900 on;  echo "rc_900_on=$?"
  run_capture nodraw900_off 900 off; echo "rc_900_off=$?"
  run_capture pocket850 850 on;  echo "rc_850_on=$?"
  run_capture pocket850_off 850 off; echo "rc_850_off=$?"
  run_capture watch1408_a 1408 on; echo "rc_1408_a=$?"
  run_capture watch1408_b 1408 on; echo "rc_1408_b=$?"
  run_capture watch1408_off 1408 off; echo "rc_1408_off=$?"
}
export OUT TIMEOUT PRODUCT TF DEMO SET_WIN UI_WIN
export -f run_capture capture_all
if [ -f "$LOCK_SH" ] && [ "${OFFHAND_UNLOCKED:-0}" != "1" ]; then
  bash "$LOCK_SH" viewmodel-offhand -- bash -c 'capture_all'
else
  capture_all
fi

echo "=== 3/3 assertions ==="
for tag in empty660 nodraw900 nodraw900_off pocket850 pocket850_off watch1408_a watch1408_b watch1408_off; do
  if [ -s "$OUT/$tag.bmp" ]; then say_ok "$tag BMP exists ($(wc -c < "$OUT/$tag.bmp") B)"
  else say_fail "$tag BMP missing or empty"; fi
done

# 660: empty slot -> zero vmOffhand lines and zero capture: viewmodel offhand lines
c660_vm=$(grep -c "scene: vmOffhand " "$OUT/empty660.trace" || true)
c660_cap=$(grep -c "capture: viewmodel offhand " "$OUT/empty660.stdout" || true)
[ "$c660_vm" -eq 0 ] && say_ok "play 660 zero vmOffhand trace lines" || say_fail "play 660 had $c660_vm vmOffhand lines"
[ "$c660_cap" -eq 0 ] && say_ok "play 660 zero capture offhand stdout lines" || say_fail "play 660 had $c660_cap stdout lines"

# 900: EF_NODRAW=1 suppressed at capture tick (only pre-hide tick<=2956 draw appears)
c900_late=$(grep -cE "scene: vmOffhand tick=(29[6-9][0-9]|3[0-9]{3})" "$OUT/nodraw900.trace" || true)
c900_cap=$(grep -c "capture: viewmodel offhand " "$OUT/nodraw900.stdout" || true)
[ "$c900_late" -eq 0 ] && say_ok "play 900 EF_NODRAW suppressed vmOffhand at tick>=2960 ($c900_late)" || say_fail "play 900 had $c900_late post-nodraw vmOffhand lines"
[ "$c900_cap" -eq 0 ] && say_ok "play 900 EF_NODRAW suppressed capture offhand ($c900_cap)" || say_fail "play 900 had $c900_cap stdout lines"
sha900_on=$(sha_of "$OUT/nodraw900.bmp")
sha900_off=$(sha_of "$OUT/nodraw900_off.bmp")
[ -n "$sha900_on" ] && [ "$sha900_on" = "$sha900_off" ] && say_ok "play 900 hidden on == off ($sha900_on)" || say_fail "play 900 hidden on($sha900_on) != off($sha900_off)"

# 850: pocket watch draw/holster, bones=50, vertices=29079, off != on
grep -q "scene: vmOffhand .*seq=0 label=draw frame=20/21 bones=50 model=models/weapons/v_models/v_watch_pocket_spy.mdl" "$OUT/pocket850.trace" \
  && say_ok "play 850 pocket draw 20/21 bones=50" || say_fail "play 850 missing pocket draw 20/21"
grep -q "scene: vmOffhand .*seq=2 label=holster frame=9/11 bones=50 model=models/weapons/v_models/v_watch_pocket_spy.mdl" "$OUT/pocket850.trace" \
  && say_ok "play 850 pocket holster 9/11 bones=50" || say_fail "play 850 missing pocket holster 9/11"
grep -q "capture: viewmodel offhand vertices=29079 ranges=2 bones=50" "$OUT/pocket850.stdout" \
  && say_ok "play 850 stdout vertices=29079 ranges=2 bones=50" || say_fail "play 850 missing stdout offhand vertices=29079"
diff850=$("$PY" -c "a=open(r'$(cygpath -w "$OUT/pocket850.bmp")','rb').read(); b=open(r'$(cygpath -w "$OUT/pocket850_off.bmp")','rb').read(); print(sum(x!=y for x,y in zip(a,b)) if len(a)==len(b) else -1)")
[ "$diff850" -ge 2000 ] && say_ok "play 850 on/off diff bytes=$diff850 (>= 2000)" || say_fail "play 850 on/off diff bytes=$diff850 (< 2000)"

# 1408: wristwatch idle 40/61, bones=26, vertices=10707, deterministic & on/off diff >= 2000
grep -q "scene: vmOffhand .*seq=1 label=idle frame=40/61 bones=26 model=models/weapons/v_models/v_watch_spy.mdl" "$OUT/watch1408_a.trace" \
  && say_ok "play 1408 wristwatch idle 40/61 bones=26" || say_fail "play 1408 missing wristwatch idle 40/61"
grep -q "capture: viewmodel offhand vertices=10707 ranges=2 bones=26" "$OUT/watch1408_a.stdout" \
  && say_ok "play 1408 stdout vertices=10707 ranges=2 bones=26" || say_fail "play 1408 missing stdout offhand vertices=10707"
sha1408_a=$(sha_of "$OUT/watch1408_a.bmp")
sha1408_b=$(sha_of "$OUT/watch1408_b.bmp")
[ -n "$sha1408_a" ] && [ "$sha1408_a" = "$sha1408_b" ] && say_ok "play 1408 deterministic ($sha1408_a)" || say_fail "play 1408 not deterministic ($sha1408_a vs $sha1408_b)"
diff1408=$("$PY" -c "a=open(r'$(cygpath -w "$OUT/watch1408_a.bmp")','rb').read(); b=open(r'$(cygpath -w "$OUT/watch1408_off.bmp")','rb').read(); print(sum(x!=y for x,y in zip(a,b)) if len(a)==len(b) else -1)")
[ "$diff1408" -ge 2000 ] && say_ok "play 1408 on/off diff bytes=$diff1408 (>= 2000)" || say_fail "play 1408 on/off diff bytes=$diff1408 (< 2000)"

if [ "$fail" -eq 0 ]; then
  echo "VIEWMODEL-OFFHAND=PASS (empty660, nodraw900, pocket850, watch1408, determinism, and on/off pixel diff)"
  exit 0
else
  echo "VIEWMODEL-OFFHAND=FAIL"
  exit 1
fi
