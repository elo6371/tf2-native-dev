#!/usr/bin/env bash
# cosmetics-check.sh -- A16: the player-wearable toggle, default ON.
#
# WHAT THIS GATE CAN GO RED ON (each is a named assertion)
# -------------------------------------------------------------------------
#   A. `--cosmetics off` skips the wearable draw: the trace carries no
#      `scene: cosmetics` ledger line and no `cosmetic:` piece line, and the
#      frame differs from the `on` frame by at least MIN_PIXELS pixels.
#   B. `--cosmetics on` (and the historical spelling `--cosmetics basic`) draws
#      them: the ledger line says on=1 with examined/renderable/drawn all > 0,
#      the piece lines are present, and both ledger identities close
#      (worldRenderable = noOwnerBody + templateRefused + noMesh + demand and
#      demand = drawn + overBudget + poseUnavailable).
#   C. DEFAULT ON: a run that passes no --cosmetics switch is byte-identical to
#      the explicit `on` frame, and its trace carries the ledger line.
#   D. NO OLD-INI POLLUTION: a settings file that never carried the
#      `cosmetics` key still does not carry it after a default run.
#   E. MUTATION RED: the `--cosmetics off` decision is broken in a copy of
#      main.cpp (`off` assigns the ON value), the product is rebuilt, and the
#      gate's own off/on assertions must go red. The source is restored and
#      rebuilt afterwards, and the restored bytes are compared.
#
# The wiring is delivered as native/patches/a16-main-cpp-wiring.patch because
# this task's writer must not commit an edit to main.cpp. If the checkout does
# not already carry the wiring, this gate applies that patch, runs the proof,
# and restores main.cpp byte-for-byte on exit.
#
# Builds and launches the product, so the caller holds the shared host lock:
#   bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh a16b -- \
#     bash -c 'cd /d/TF2_Native_Worktrees/t95-a16 && bash cosmetics-check.sh'
#
# Exit: 0 = PASS, 1 = a reading failed, 2 = a required input is missing.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")"
ROOT=$PWD

TF=${A16_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${A16_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}
PRODUCT=${A16_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
MAIN=$ROOT/native/src/main.cpp
PATCH=$ROOT/native/patches/a16-main-cpp-wiring.patch
OUT=${A16_OUT:-/d/tmp-a16-evidence}
# snakewater tick 64161, the registered alpha-family camera: the previous
# read-only probe measured 6518 differing pixels between off and basic here.
TICK=${A16_TICK:-64161}
MIN_PIXELS=${A16_MIN_PIXELS:-100}
TIMEOUT=${A16_TIMEOUT:-1200}
GUARD=${A16_GUARD:-/d/TF2_Native_Worktrees/_shared/bmp-guard.py}
PY=${A16_PYTHON:-C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe}
DIFF=$ROOT/bmp-diff-bbox.py
mkdir -p "$OUT" || { echo "FATAL: cannot create $OUT" >&2; exit 2; }
OUT=$(cd "$OUT" && pwd)

fail=0
say_fail() { echo "  FAIL $*"; fail=1; }
say_ok() { echo "  OK   $*"; }
sha_of() { sha256sum "$1" 2>/dev/null | cut -d' ' -f1; }
guard_ok() { "$PY" "$GUARD" "$1" --min-colors 1 >/dev/null 2>&1; }
diff_pixels() { "$PY" "$DIFF" "$1" "$2" 2>/dev/null | sed -n 's/^differing_pixels=\([0-9]*\).*/\1/p' | head -1; }

for path in "$TF" "$DEMO" "$PRODUCT" "$MAIN" "$PATCH" "$GUARD" "$PY" "$DIFF"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

# --- isolated settings (D-22/D-37) -----------------------------------------
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a16-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated settings directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_seed_gate_settings "$ISO_DIR" || {
  echo "FATAL: cannot seed the isolated gate settings" >&2; exit 2; }
# A separate copy for the no-pollution reading: it is allowed to be rewritten
# by the product, and it must not gain the new key.
POLL_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a16-poll.XXXXXX") || exit 2
iso_seed_gate_settings "$POLL_DIR" || exit 2

# --- source backup / optional patch application ----------------------------
ORIG_BACKUP=$OUT/main.cpp.orig
cp "$MAIN" "$ORIG_BACKUP" || exit 2
WIRING_APPLIED=0
if ! grep -q 'g_cliCosmetics' "$MAIN" \
   || ! grep -q 'wcscmp(value, L"on") == 0 || wcscmp(value, L"basic") == 0' "$MAIN"; then
  echo "wiring: not in main.cpp; applying $PATCH for this run"
  git apply --check "$PATCH" || {
    echo "FATAL: the wiring patch does not apply to this main.cpp" >&2
    cp "$ORIG_BACKUP" "$MAIN"; touch "$MAIN"; exit 2; }
  git apply "$PATCH" || {
    echo "FATAL: git apply failed" >&2
    cp "$ORIG_BACKUP" "$MAIN"; touch "$MAIN"; exit 2; }
  WIRING_APPLIED=1
else
  echo "wiring: main.cpp already carries the A16 switch"
fi

cleanup() {
  local rc=$?
  if [ "$WIRING_APPLIED" = "1" ]; then
    cp "$ORIG_BACKUP" "$MAIN" 2>/dev/null && touch "$MAIN"
  fi
  exit "$rc"
}
trap cleanup EXIT

iso_chain_exit "$ISO_DIR"
iso_chain_exit "$POLL_DIR"
# A copy whose `cosmetics=` key is written BY HAND. This is the only arm that
# exercises the settings READ path: the --quality arms replace RenderSettings
# wholesale, so their file value is ignored. The fixture is standard-quality, so
# dropping --quality still renders the same world and the two no-quality arms
# below can be compared byte for byte.
SETOFF_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a16-setoff.XXXXXX") || exit 2
iso_seed_gate_settings "$SETOFF_DIR" || exit 2
iso_chain_exit "$SETOFF_DIR"
# The reference arm for the settings read: a SECOND fresh fixture copy, so the
# only difference between it and SETOFF_DIR is how `off` is requested (command
# line vs file). The --quality arms above must not be reused here: the product's
# exit-save rewrites those copies without every fixture key, and a no-quality
# load of such a rewritten file would render a different world for a reason
# that has nothing to do with cosmetics.
NQCLI_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-a16-nqcli.XXXXXX") || exit 2
iso_seed_gate_settings "$NQCLI_DIR" || exit 2
iso_chain_exit "$NQCLI_DIR"
if ! "$PY" -I - "$SETOFF_DIR/settings.ini" <<'PY'
import sys
path = sys.argv[1]
data = open(path, "rb").read()
if b"cosmetics=" in data:
    raise SystemExit("fixture already carries a cosmetics key")
# The fixture is CRLF on this host (measured: [renderer]\r\n at the header), so
# match the section header with its own line terminator; a bare \n target would
# never match and the arm would silently test the compiled default instead.
for eol in (b"\r\n", b"\n"):
    needle = b"[renderer]" + eol
    if needle in data:
        data = data.replace(needle, needle + b"cosmetics=0" + eol, 1)
        break
else:
    raise SystemExit("[renderer] header not found")
if b"cosmetics=0" not in data:
    raise SystemExit("insertion did not take")
open(path, "wb").write(data)
PY
then
  echo "FATAL: cannot write the settings-read fixture" >&2
  exit 2
fi

# --- helpers ----------------------------------------------------------------
run_capture() { # run_capture <tag> <settings-dir> [argv...]
  local tag="$1" settings_dir="$2"; shift 2
  local bmp="$OUT/$tag.bmp" trace="$OUT/$tag.trace" log="$OUT/$tag.log"
  local quality_args=(--quality standard)
  # A16_NO_QUALITY=1 keeps the settings FILE's values (including cosmetics=)
  # instead of letting the preset replace them.
  [ "${A16_NO_QUALITY:-0}" = "1" ] && quality_args=()
  rm -f "$bmp" "$trace" "$log"
  local trace_win bmp_win
  trace_win=$(cygpath -m "$trace")
  bmp_win=$(cygpath -m "$bmp")
  TF2_NATIVE_TRACE="$trace_win" timeout "$TIMEOUT" "$PRODUCT" \
    --window-size 1280x720 "${quality_args[@]}" \
    --tf-root "$TF" --hidden-window --audio-disabled \
    --settings-file "$(cygpath -m "$settings_dir/settings.ini")" \
    --ui-settings-file "$(cygpath -m "$OUT/ui.ini")" \
    --demo "$DEMO" --capture-tick "$TICK" --playback-speed 32 \
    --capture-frame "$bmp_win" \
    --debug-camera 5363.8 -1102.1 5.9 4.1 0.0 "$@" \
    </dev/null > "$log" 2>&1
  echo "$?" > "$OUT/$tag.rc"
  return 0
}
field() { # field <trace> <name>  -- last ledger line's numeric value
  local trace="$1" name="$2" line
  line=$(grep -a 'scene: cosmetics' "$trace" 2>/dev/null | tail -1)
  printf '%s' "$line" | grep -ao "$name=[0-9]*" | head -1 | cut -d= -f2
}
build_product() {
  local log="$OUT/build.log"
  bash "$ROOT/build-target.sh" tf2_demo_native > "$log" 2>&1
  local rc=$?
  echo "$rc" > "$OUT/build.rc"
  tail -3 "$log"
  return "$rc"
}

echo "=== build (patched wiring) ==="
if build_product; then
  say_ok "A build tf2_demo_native rc=0"
else
  say_fail "A build tf2_demo_native rc=$(cat "$OUT/build.rc") (see $OUT/build.log)"
  echo "A16-COSMETICS=FAIL"
  exit 1
fi

echo "=== captures: off / on / basic / default ==="
run_capture off "$ISO_DIR" --cosmetics off
run_capture on "$ISO_DIR" --cosmetics on
run_capture basic "$ISO_DIR" --cosmetics basic
run_capture default "$POLL_DIR"
off_rc=$(cat "$OUT/off.rc"); on_rc=$(cat "$OUT/on.rc")
basic_rc=$(cat "$OUT/basic.rc"); default_rc=$(cat "$OUT/default.rc")
# No --quality: the file's own `cosmetics=` value is the input under test. Both
# arms load an intact fixture; only the WAY off is requested differs.
A16_NO_QUALITY=1 run_capture nq_off "$NQCLI_DIR" --cosmetics off
A16_NO_QUALITY=1 run_capture nq_settings_off "$SETOFF_DIR"
nq_off_rc=$(cat "$OUT/nq_off.rc"); nq_set_rc=$(cat "$OUT/nq_settings_off.rc")

# --- A. off skips the draw ------------------------------------------------
if [ "$off_rc" -eq 0 ] && guard_ok "$OUT/off.bmp"; then
  say_ok "A off capture rc=0 frame valid"
else
  say_fail "A off capture rc=$off_rc frame invalid"
fi
off_ledger=$(grep -ac 'scene: cosmetics' "$OUT/off.trace" 2>/dev/null || true)
off_pieces=$(grep -ac '^.*cosmetic:' "$OUT/off.trace" 2>/dev/null || true)
if [ "${off_ledger:-0}" -eq 0 ] && [ "${off_pieces:-0}" -eq 0 ]; then
  say_ok "A off skips the draw (ledger=0 pieceLines=0)"
else
  say_fail "A off still draws (ledger=${off_ledger:-0} pieceLines=${off_pieces:-0})"
fi
off_sha=$(sha_of "$OUT/off.bmp"); on_sha=$(sha_of "$OUT/on.bmp")
if [ -n "$off_sha" ] && [ -n "$on_sha" ] && [ "$off_sha" != "$on_sha" ]; then
  say_ok "A off and on frames differ ($off_sha != $on_sha)"
else
  say_fail "A off and on frames are identical (off=${off_sha:-none} on=${on_sha:-none})"
fi
off_on_px=$(diff_pixels "$OUT/off.bmp" "$OUT/on.bmp")
if [ -n "$off_on_px" ] && [ "$off_on_px" -ge "$MIN_PIXELS" ]; then
  say_ok "A pixel delta off vs on = $off_on_px (>= $MIN_PIXELS)"
else
  say_fail "A pixel delta off vs on = ${off_on_px:-none} (< $MIN_PIXELS or unreadable)"
fi

# --- B. on draws, stats honest -------------------------------------------
on_line=$(grep -a 'scene: cosmetics' "$OUT/on.trace" 2>/dev/null | tail -1)
examined=$(field "$OUT/on.trace" examined)
renderable=$(field "$OUT/on.trace" renderable)
world_renderable=$(field "$OUT/on.trace" worldRenderable)
drawn=$(field "$OUT/on.trace" drawn)
no_owner=$(field "$OUT/on.trace" noOwnerBody)
no_mesh=$(field "$OUT/on.trace" noMesh)
over_budget=$(field "$OUT/on.trace" overBudget)
pose_unavail=$(field "$OUT/on.trace" poseUnavailable)
refused=$(field "$OUT/on.trace" templateRefused)
demand=$(field "$OUT/on.trace" demand)
on_pieces=$(grep -ac '^.*cosmetic:' "$OUT/on.trace" 2>/dev/null || true)
if [ "$on_rc" -eq 0 ] && guard_ok "$OUT/on.bmp" && [ -n "$on_line" ] \
   && [ "${examined:-0}" -gt 0 ] && [ "${renderable:-0}" -gt 0 ] \
   && [ "${drawn:-0}" -gt 0 ] && [ "${on_pieces:-0}" -gt 0 ]; then
  say_ok "B on draws (examined=$examined renderable=$renderable drawn=$drawn pieces=$on_pieces)"
else
  say_fail "B on did not draw (rc=$on_rc line=${on_line:-none} examined=${examined:-none} renderable=${renderable:-none} drawn=${drawn:-none} pieces=${on_pieces:-0})"
fi
# The two ledger identities, on the same line. Arithmetic is the audit: a
# counter that moved into an untracked bucket breaks one of these sums.
if [ "${world_renderable:-x}" != "x" ] && [ "${no_owner:-x}" != "x" ] \
   && [ "${no_mesh:-x}" != "x" ] && [ "${refused:-x}" != "x" ] \
   && [ "${demand:-x}" != "x" ] && [ "${drawn:-x}" != "x" ] \
   && [ "${over_budget:-x}" != "x" ] && [ "${pose_unavail:-x}" != "x" ]; then
  if [ $((no_owner + refused + no_mesh + demand)) -eq "$world_renderable" ]; then
    say_ok "B identity worldRenderable = noOwnerBody + templateRefused + noMesh + demand"
  else
    say_fail "B identity broken: $world_renderable != $no_owner + $refused + $no_mesh + $demand"
  fi
  if [ $((drawn + over_budget + pose_unavail)) -eq "$demand" ]; then
    say_ok "B identity demand = drawn + overBudget + poseUnavailable"
  else
    say_fail "B identity broken: $demand != $drawn + $over_budget + $pose_unavail"
  fi
else
  say_fail "B ledger line missing a field: ${on_line:-none}"
fi

# --- B2. basic alias is the same picture ----------------------------------
basic_sha=$(sha_of "$OUT/basic.bmp")
if [ "$basic_rc" -eq 0 ] && [ "$basic_sha" = "$on_sha" ]; then
  say_ok "B --cosmetics basic aliases on ($basic_sha)"
else
  say_fail "B --cosmetics basic differs (rc=$basic_rc sha=${basic_sha:-none} on=$on_sha)"
fi

# --- C. default is ON -----------------------------------------------------
default_sha=$(sha_of "$OUT/default.bmp")
default_ledger=$(grep -ac 'scene: cosmetics' "$OUT/default.trace" 2>/dev/null || true)
default_drawn=$(field "$OUT/default.trace" drawn)
if [ "$default_rc" -eq 0 ] && [ "$default_sha" = "$on_sha" ] \
   && [ "${default_ledger:-0}" -gt 0 ] && [ "${default_drawn:-0}" -gt 0 ]; then
  say_ok "C default run is the ON frame ($default_sha, drawn=$default_drawn)"
else
  say_fail "C default is not ON (rc=$default_rc sha=${default_sha:-none} on=$on_sha ledger=${default_ledger:-0} drawn=${default_drawn:-none})"
fi

# --- D. no old-ini pollution ---------------------------------------------
if [ -f "$POLL_DIR/settings.ini" ] && ! grep -q '^cosmetics=' "$POLL_DIR/settings.ini"; then
  say_ok "D default run left the old ini without a cosmetics key"
else
  say_fail "D default run wrote a cosmetics key into an old ini"
fi

# --- D2. the settings READ path -------------------------------------------
# The --quality arms above let the preset replace RenderSettings, so the file's
# key is not consulted there. These two arms drop --quality: one asks for `off`
# on the command line, the other carries `cosmetics=0` only in the file. They
# must produce the same frame and neither may print the cosmetics ledger.
nq_off_ledger=$(grep -ac 'scene: cosmetics' "$OUT/nq_off.trace" 2>/dev/null || true)
nq_set_ledger=$(grep -ac 'scene: cosmetics' "$OUT/nq_settings_off.trace" 2>/dev/null || true)
nq_off_sha=$(sha_of "$OUT/nq_off.bmp"); nq_set_sha=$(sha_of "$OUT/nq_settings_off.bmp")
if [ "$nq_off_rc" -eq 0 ] && [ "$nq_set_rc" -eq 0 ] \
   && [ "${nq_off_ledger:-1}" -eq 0 ] && [ "${nq_set_ledger:-1}" -eq 0 ] \
   && [ -n "$nq_off_sha" ] && [ "$nq_off_sha" = "$nq_set_sha" ]; then
  say_ok "D2 settings cosmetics=0 is honoured ($nq_set_sha)"
else
  say_fail "D2 settings read failed (rc=$nq_off_rc/$nq_set_rc ledger=${nq_off_ledger:-none}/${nq_set_ledger:-none} sha=${nq_off_sha:-none}/${nq_set_sha:-none})"
fi

# --- E. mutation red ------------------------------------------------------
echo "=== mutation: --cosmetics off assigns the ON value ==="
MUT_BACKUP=$OUT/main.cpp.before-mutation
cp "$MAIN" "$MUT_BACKUP" || { say_fail "E cannot back up main.cpp"; }
if grep -q 'tf2::native::main_internal::g_cliCosmetics = false;' "$MAIN"; then
  sed -i 's/tf2::native::main_internal::g_cliCosmetics = false;/tf2::native::main_internal::g_cliCosmetics = true;/' "$MAIN"
  touch "$MAIN"
  if grep -q 'tf2::native::main_internal::g_cliCosmetics = false;' "$MAIN"; then
    say_fail "E mutation did not change the off assignment"
  fi
  if build_product; then
    run_capture mut_off "$ISO_DIR" --cosmetics off
    run_capture mut_on "$ISO_DIR" --cosmetics on
    mut_px=$(diff_pixels "$OUT/mut_off.bmp" "$OUT/mut_on.bmp")
    mut_ledger=$(grep -ac 'scene: cosmetics' "$OUT/mut_off.trace" 2>/dev/null || true)
    if [ -n "$mut_px" ] && [ "$mut_px" -lt "$MIN_PIXELS" ] && [ "${mut_ledger:-0}" -gt 0 ]; then
      say_ok "E mutation goes red (off vs on delta=${mut_px:-none}, off ledger=$mut_ledger)"
    else
      say_fail "E mutation did not go red (delta=${mut_px:-none} off ledger=${mut_ledger:-0} MIN=$MIN_PIXELS)"
    fi
  else
    say_fail "E mutation build failed rc=$(cat "$OUT/build.rc")"
  fi
else
  say_fail "E the off assignment was not found in main.cpp"
fi
# Restore the source byte-for-byte and rebuild so the tree's binary matches it.
cp "$MUT_BACKUP" "$MAIN" && touch "$MAIN"
if cmp -s "$MUT_BACKUP" "$MAIN"; then
  say_ok "E source restored byte-identically"
else
  say_fail "E source was not restored"
fi
if build_product; then
  say_ok "E restore build rc=0"
else
  say_fail "E restore build rc=$(cat "$OUT/build.rc")"
fi

echo
if [ "$fail" -eq 0 ]; then
  echo "A16-COSMETICS=PASS off=0 on=1 default=on delta=$off_on_px"
  exit 0
fi
echo "A16-COSMETICS=FAIL"
exit 1
