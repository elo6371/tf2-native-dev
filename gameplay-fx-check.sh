#!/usr/bin/env bash
# gameplay-fx-check.sh -- P4 default-on gate (--gameplay-fx default ON,
# --gameplay-fx off inert, --gameplay-fx bogus rc=13): verifies readGameplayFx /
# buildGameplayFx / tint / FP overlay in a /W4 /WX probe, real product pixels
# & traces on koth_bagel_rc11, and mutations on m_bHealing, m_iWeaponState, and
# Renderer::drawGameplayFxPass going red.
#
# Usage: bash gameplay-fx-check.sh [--unlocked]
# Exit:  0 = PASS, 1 = assertion failed, 2 = missing input / setup error.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")" || exit 2
ROOT=$PWD
export LC_ALL=C

UNLOCKED=0
for arg in "$@"; do
  if [ "$arg" = "--unlocked" ]; then
    UNLOCKED=1
  fi
done
if [ "$UNLOCKED" -ne 1 ] && [ "${TF2_VERIFY_ALL_LOCK:-0}" != "1" ]; then
  exec bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh gameplay-fx -- \
    bash "$ROOT/gameplay-fx-check.sh" --unlocked
fi

. "$ROOT/env-msvc.sh" || { echo "FATAL: cannot enter MSVC environment" >&2; exit 2; }

PRODUCT=${GAMEPLAY_FX_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
TF=${GAMEPLAY_FX_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${GAMEPLAY_FX_DEMO:-D:/TF2_Demo_Player/testdata/demos/dfbce608c80a4d72a390c70c597f0377_match-20261101-1959-koth_bagel_rc11.dem}
OUT=${GAMEPLAY_FX_OUT:-$ROOT/.scratch/gameplay-fx}
PY=${GAMEPLAY_FX_PYTHON:-C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe}
[ -x "$PY" ] || PY="C:/Users/Administrator/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe"
SKIP_PRODUCT=${GAMEPLAY_FX_SKIP_PRODUCT:-0}

FX_CPP="$ROOT/native/src/gameplay_effects.cpp"
RENDERER_OVERLAY_CPP="$ROOT/native/src/native_renderer_overlay.cpp"
CORE_LIB="$ROOT/native/build-nmake/tf2_core.lib"

for path in "$FX_CPP" "$RENDERER_OVERLAY_CPP" "$ROOT/native/include/gameplay_effects.h" \
            "$DEMO" "$TF/tf2_misc_dir.vpk" "$PY"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

mkdir -p "$OUT"
fail=0
say_ok() { echo "  OK   $*"; }
say_fail() { echo "  FAIL $*"; fail=1; }
sha_of() { sha256sum < "$1" 2>/dev/null | cut -d' ' -f1; }

ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-p4fx-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"

PROBE_SRC="$OUT/gameplay_fx_probe.cpp"
PROBE_EXE="$OUT/gameplay_fx_probe.exe"

cat > "$PROBE_SRC" <<'CPP'
#include "gameplay_effects.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int g_failures = 0;

void check(bool condition, const char* label) {
  if (condition) {
    std::printf("PASS %s\n", label);
  } else {
    std::printf("FAIL %s\n", label);
    ++g_failures;
  }
}

void setIntProp(tf2::native::EntityState& state, const char* name, std::int64_t v) {
  tf2::native::EntityPropertyValue pv;
  pv.type = tf2::native::SendPropType::Int;
  pv.intValue = v;
  state.properties[name] = pv;
}

void setFloatProp(tf2::native::EntityState& state, const char* name, float v) {
  tf2::native::EntityPropertyValue pv;
  pv.type = tf2::native::SendPropType::Float;
  pv.x = v;
  state.properties[name] = pv;
}

void setVecProp(tf2::native::EntityState& state, const char* name, float x, float y, float z) {
  tf2::native::EntityPropertyValue pv;
  pv.type = tf2::native::SendPropType::Vector;
  pv.x = x;
  pv.y = y;
  pv.z = z;
  state.properties[name] = pv;
}

}  // namespace

int main() {
  tf2::native::DemoNetworkSummary summary;
  summary.serverClassNames = {
    "CTFPlayer",
    "CWeaponMedigun",
    "CTFFlameThrower",
    "CTFMinigun",
  };

  std::vector<tf2::native::EntityState> states(14);
  // Entity 1: RED Medic
  states[1].classId = 0;
  setVecProp(states[1], "m_vecOrigin", 100.0f, 200.0f, 300.0f);
  setIntProp(states[1], "m_iTeamNum", 2);
  setIntProp(states[1], "m_hActiveWeapon", 5);

  // Entity 2: RED Heavy (healed & ubered target)
  states[2].classId = 0;
  setVecProp(states[2], "m_vecOrigin", 240.0f, 200.0f, 300.0f);
  setIntProp(states[2], "m_iTeamNum", 2);
  setIntProp(states[2], "m_hActiveWeapon", 13);

  // Entity 3: BLU Pyro (firing flamethrower)
  states[3].classId = 0;
  setVecProp(states[3], "m_vecOrigin", 400.0f, 100.0f, 300.0f);
  setIntProp(states[3], "m_iTeamNum", 3);
  setIntProp(states[3], "m_hActiveWeapon", 6);

  // Entity 5: CWeaponMedigun owned by 1, healing 2, charge released
  states[5].classId = 1;
  setIntProp(states[5], "m_hOwnerEntity", 1);
  setIntProp(states[5], "m_bHealing", 1);
  setIntProp(states[5], "m_hHealingTarget", 2);
  setIntProp(states[5], "m_bChargeRelease", 1);
  setFloatProp(states[5], "m_flChargeLevel", 0.95f);

  // Entity 6: CTFFlameThrower owned by 3, firing (weaponState=2)
  states[6].classId = 2;
  setIntProp(states[6], "m_hOwnerEntity", 3);
  setIntProp(states[6], "m_iWeaponState", 2);

  // Entity 13: CTFMinigun held by Heavy 2, spinning up (m_iWeaponState=1,
  // AC_STATE_STARTFIRING per [S] tf_weapon_minigun.h:27-35).
  states[13].classId = 3;
  setIntProp(states[13], "m_hOwnerEntity", 2);
  setIntProp(states[13], "m_iWeaponState", 1);

  // Entity 14: an idle minigun owned by Pyro 3, who is holding a flamethrower:
  // it must be read, and must not be attributed.
  states[14].classId = 3;
  setIntProp(states[14], "m_hOwnerEntity", 3);
  setIntProp(states[14], "m_iWeaponState", 0);

  const tf2::native::GameplayFxReading reading = tf2::native::readGameplayFx(
    states, summary, 500, tf2::native::FxUberSource::Medigun);
  check(reading.players.size() == 3 && reading.mediguns.size() == 1
      && reading.flamethrowers.size() == 1,
    "read-entities");
  check(reading.healingBeams == 1 && reading.chargesReleased == 1
      && reading.flamesFiring == 1 && reading.uberPlayers == 2,
    "read-beam-flame-uber");

  check(reading.miniguns.size() == 2 && reading.minigunWindups == 1,
    "read-minigun-windup");
  {
    const tf2::native::FxPlayer* heavy = reading.player(2);
    const tf2::native::FxMinigun* held = reading.minigunForPlayer(2);
    check(heavy != nullptr && heavy->minigunWindup && held != nullptr
        && held->windingUp() && held->ownerActive,
      "minigun-windup-attributed");
  }
  {
    const tf2::native::FxPlayer* pyro = reading.player(3);
    const tf2::native::FxMinigun* other = reading.minigunForPlayer(3);
    check(pyro != nullptr && !pyro->minigunWindup && other != nullptr
        && !other->windingUp(),
      "minigun-idle-read-but-not-attributed");
  }

  tf2::native::FxBuildOptions allOpts;
  allOpts.beam = true;
  allOpts.flame = true;
  allOpts.kritz = true;
  allOpts.uberAura = true;
  const tf2::native::GameplayFxDrawList list = tf2::native::buildGameplayFxDrawList(reading, 500, allOpts);
  check(list.beams == 1 && list.flames == 1 && list.auras == 2
      && !list.ribbons.empty() && !list.sprites.empty(),
    "build-fx-drawlist");

  tf2::native::FxBuildOptions offOpts;
  offOpts.beam = false;
  offOpts.flame = false;
  offOpts.kritz = false;
  offOpts.uberAura = false;
  const tf2::native::GameplayFxDrawList emptyList = tf2::native::buildGameplayFxDrawList(reading, 500, offOpts);
  check(emptyList.sprites.empty() && emptyList.ribbons.empty(),
    "build-fx-disabled-empty");

  const tf2::native::FxPlayer* p1 = reading.player(1);
  check(p1 != nullptr && tf2::native::uberBodyTint(*p1, 500).active, "uber-body-tint-active");

  float arms[4]{};
  float weapon[4]{};
  check(p1 != nullptr && tf2::native::firstPersonFxOverlay(*p1, 500, arms, weapon)
      && arms[3] > 0.4f && weapon[3] > 0.4f,
    "first-person-overlay-active");

  if (g_failures == 0) {
    std::printf("GAMEPLAY-FX-PROBE=PASS\n");
    return 0;
  }
  std::printf("GAMEPLAY-FX-PROBE=FAIL failures=%d\n", g_failures);
  return 1;
}
CPP

compile_probe() {
  local log="$1"
  local probe_win probe_src_win out_win core_lib_win
  probe_win=$(cygpath -w "$PROBE_EXE")
  probe_src_win=$(cygpath -w "$PROBE_SRC")
  out_win=$(cygpath -w "$OUT")
  core_lib_win=$(cygpath -w "$CORE_LIB")
  (
    cd "$ROOT" || exit 2
    MSYS_NO_PATHCONV=1 cl /nologo /std:c++17 /MT /W4 /WX /permissive- /EHsc /utf-8 \
      /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN \
      /I native/include \
      /Fo:"$out_win\\" /Fe:"$probe_win" \
      "$probe_src_win" \
      native/src/gameplay_effects.cpp \
      "$core_lib_win" > "$log" 2>&1
  )
}

echo "=== A: compile & run gameplay_fx_probe under /W4 /WX ==="
if [ ! -e "$CORE_LIB" ]; then
  bash "$ROOT/build-target.sh" tf2_core > "$OUT/tf2-core-build.log" 2>&1 || {
    echo "FAIL A tf2_core build failed"
    exit 2
  }
fi
if compile_probe "$OUT/probe-build.log"; then
  say_ok "A probe compiled cleanly under /W4 /WX"
else
  cat "$OUT/probe-build.log"
  say_fail "A probe compile failed"
fi

"$PROBE_EXE" > "$OUT/probe-run.log" 2>&1
probe_rc=$?
cat "$OUT/probe-run.log"
if [ "$probe_rc" -eq 0 ] && grep -qa '^GAMEPLAY-FX-PROBE=PASS' "$OUT/probe-run.log"; then
  say_ok "A gameplay_fx_probe PASS"
else
  say_fail "A gameplay_fx_probe failed (rc=$probe_rc)"
fi

run_bagel_product() {
  local name="$1"
  shift
  local trace="$OUT/$name.trace"
  local log="$OUT/$name.log"
  local ini="$ISO_DIR/$name-settings.ini"
  local ui_ini="$ISO_DIR/$name-ui.ini"
  local bmp="$OUT/$name.bmp"
  rm -f "$trace" "$bmp" "$log"
  cp "$ROOT/native/tests/fixtures/gate-settings.ini" "$ini"
  : > "$ui_ini"
  TF2_NATIVE_TRACE="$(cygpath -m "$trace")" \
  TF2_NATIVE_WINDOW_SIZE=1280x720 \
  "$PRODUCT" \
    --settings-file "$(cygpath -w "$ini")" \
    --ui-settings-file "$(cygpath -w "$ui_ini")" \
    --tf-root "$(cygpath -w "$TF")" \
    --demo "$(cygpath -w "$DEMO")" \
    --window-size 1280x720 \
    --hidden-window --audio-disabled \
    --quality standard \
    --playback-speed 8 \
    --capture-tick 5298 \
    --capture-frame "$(cygpath -w "$bmp")" \
    --debug-camera 210.59 -188.53 332.03 8 180 \
    "$@" > "$log" 2>&1
  echo "$?" > "$OUT/$name.rc"
}

echo "=== B: product --gameplay-fx bogus / off / default / on checks ==="
if [ "$SKIP_PRODUCT" = "1" ]; then
  say_ok "B product skipped by GAMEPLAY_FX_SKIP_PRODUCT=1"
else
  if [ ! -x "$PRODUCT" ]; then
    say_fail "B missing product exe: $PRODUCT"
  else
    run_bagel_product bogus --gameplay-fx bogus
    bogus_rc=$(cat "$OUT/bogus.rc" 2>/dev/null || echo 1)
    if [ "$bogus_rc" -eq 13 ]; then
      say_ok "B --gameplay-fx bogus refused (rc=13)"
    else
      say_fail "B --gameplay-fx bogus not refused (rc=$bogus_rc)"
    fi

    run_bagel_product off --gameplay-fx off
    run_bagel_product def
    run_bagel_product on --gameplay-fx on

    off_rc=$(cat "$OUT/off.rc" 2>/dev/null || echo 1)
    def_rc=$(cat "$OUT/def.rc" 2>/dev/null || echo 1)
    on_rc=$(cat "$OUT/on.rc" 2>/dev/null || echo 1)
    off_sha=$(sha_of "$OUT/off.bmp")
    def_sha=$(sha_of "$OUT/def.bmp")
    on_sha=$(sha_of "$OUT/on.bmp")

    if [ "$off_rc" -eq 0 ] && [ "$def_rc" -eq 0 ] && [ "$on_rc" -eq 0 ] \
        && [ -n "$def_sha" ] && [ "$def_sha" = "$on_sha" ] && [ "$def_sha" != "$off_sha" ]; then
      say_ok "B default matches --gameplay-fx on ($def_sha), differs from --gameplay-fx off ($off_sha)"
    else
      say_fail "B default/on/off bmp parity check failed (rc=$off_rc/$def_rc/$on_rc def=$def_sha on=$on_sha off=$off_sha)"
    fi

    off_fx_lines=$(grep -ac '^.* fx: ' "$OUT/off.trace" 2>/dev/null || true)
    def_reading=$(grep -a 'fx: reading ' "$OUT/def.trace" | tail -1 || true)
    def_list=$(grep -a 'fx: list ' "$OUT/def.trace" | tail -1 || true)
    def_aura=$(grep -ac 'fx: list .*auras=[1-9]' "$OUT/def.trace" 2>/dev/null || true)
    if [ "${off_fx_lines:-1}" -eq 0 ] && [ -n "$def_reading" ] && [ -n "$def_list" ] && [ "${def_aura:-0}" -ge 1 ]; then
      say_ok "B off.trace inert (fx lines=0) & default emitted fx ($def_list)"
    else
      say_fail "B trace check failed (off_fx=$off_fx_lines aura=$def_aura list=$def_list)"
    fi

    cmp -l "$OUT/off.bmp" "$OUT/def.bmp" > "$OUT/diffbytes.txt" 2>/dev/null || true
    diff_bytes=$(wc -l < "$OUT/diffbytes.txt" 2>/dev/null || echo 0)
    if [ "$diff_bytes" -ge 1000 ]; then
      say_ok "B pixel delta off vs default verified ($diff_bytes differing bytes >= 1000)"
    else
      say_fail "B pixel delta too small ($diff_bytes differing bytes)"
    fi
  fi
fi

echo "=== C: mutations must go red ==="
FX_ORIG_SHA=$(sha_of "$FX_CPP")
RO_ORIG_SHA=$(sha_of "$RENDERER_OVERLAY_CPP")
FX_BAK="$OUT/gameplay_effects.cpp.orig"
RO_BAK="$OUT/native_renderer_overlay.cpp.orig"
cp "$FX_CPP" "$FX_BAK"
cp "$RENDERER_OVERLAY_CPP" "$RO_BAK"

restore_sources() {
  [ -f "$FX_BAK" ] && cp "$FX_BAK" "$FX_CPP"
  [ -f "$RO_BAK" ] && cp "$RO_BAK" "$RENDERER_OVERLAY_CPP"
}
trap 'restore_sources' EXIT

patch_file() {
  local target="$1" old="$2" new="$3"
  "$PY" -I - "$target" "$old" "$new" <<'PYMUT'
import sys
path, old, new = sys.argv[1], sys.argv[2], sys.argv[3]
text = open(path, encoding="utf-8").read()
if text.count(old) != 1:
    raise SystemExit(f"anchor count={text.count(old)} for {old!r}")
open(path, "w", encoding="utf-8", newline="\n").write(text.replace(old, new, 1))
PYMUT
}

run_probe_mutation() {
  local name="$1" old="$2" new="$3"
  if ! patch_file "$FX_CPP" "$old" "$new"; then
    restore_sources
    say_fail "C mutation $name anchor failed"
    return
  fi
  if ! compile_probe "$OUT/mut-$name-build.log"; then
    restore_sources
    say_fail "C mutation $name compile failed"
    return
  fi
  "$PROBE_EXE" > "$OUT/mut-$name-run.log" 2>&1
  local rc=$?
  restore_sources
  if [ "$rc" -ne 0 ] && grep -qa '^GAMEPLAY-FX-PROBE=FAIL' "$OUT/mut-$name-run.log"; then
    say_ok "C mutation $name went red (rc=$rc)"
  else
    say_fail "C mutation $name did not go red (rc=$rc)"
  fi
}

run_probe_mutation "m1-drop-m_bHealing" \
  'if (readInt(state, "m_bHealing", value)) gun.healing = value != 0;' \
  'if (readInt(state, "m_bHealing", value)) gun.healing = false; (void)value;'

run_probe_mutation "m2-drop-m_iWeaponState" \
  'if (readInt(state, "m_iWeaponState", value)) gun.weaponState = value;' \
  'if (readInt(state, "m_iWeaponState", value)) gun.weaponState = 0; (void)value;'

# m4 (\u00a719.3): the CTFMinigun branch stops publishing its state, so the windup
# never reaches the player flag. The probe's read-minigun-windup assertion goes red.
run_probe_mutation "m4-drop-minigun-m_iWeaponState" \
  '        gun.hasWeaponState = true;' \
  '        gun.hasWeaponState = false;'

if [ "$SKIP_PRODUCT" != "1" ] && [ -x "$PRODUCT" ]; then
  if patch_file "$RENDERER_OVERLAY_CPP" \
      'if (!gameplayFxList_.enabled) return false;' \
      'gameplayFxList_.enabled = false; if (!gameplayFxList_.enabled) return false;'; then
    if bash "$ROOT/build-target.sh" tf2_demo_native > "$OUT/mut-m3-build.log" 2>&1; then
      run_bagel_product mut_m3
      m3_sha=$(sha_of "$OUT/mut_m3.bmp")
      restore_sources
      bash "$ROOT/build-target.sh" tf2_demo_native > "$OUT/mut-m3-restore-build.log" 2>&1
      if [ -n "$m3_sha" ] && [ -n "${off_sha:-}" ] && [ "$m3_sha" != "${def_sha:-}" ]; then
        say_ok "C mutation m3-drop-drawGameplayFxPass went red (bmp diverged from default: $m3_sha)"
      else
        say_fail "C mutation m3-drop-drawGameplayFxPass did not alter rendered frame ($m3_sha)"
      fi
    else
      restore_sources
      say_fail "C mutation m3-drop-drawGameplayFxPass product rebuild failed"
    fi
  else
    restore_sources
    say_fail "C mutation m3-drop-drawGameplayFxPass anchor failed"
  fi
fi

restore_sources
if [ "$(sha_of "$FX_CPP")" = "$FX_ORIG_SHA" ] \
    && [ "$(sha_of "$RENDERER_OVERLAY_CPP")" = "$RO_ORIG_SHA" ]; then
  say_ok "C sources restored byte-identically"
else
  say_fail "C source restore sha mismatch"
fi

if compile_probe "$OUT/restored-build.log" && "$PROBE_EXE" > "$OUT/restored-run.log" 2>&1 \
    && grep -qa '^GAMEPLAY-FX-PROBE=PASS' "$OUT/restored-run.log"; then
  say_ok "C restored probe PASS"
else
  say_fail "C restored probe failed"
fi

if [ "$fail" -eq 0 ]; then
  echo "GAMEPLAY-FX=PASS"
  exit 0
fi
echo "GAMEPLAY-FX=FAIL"
exit 1
