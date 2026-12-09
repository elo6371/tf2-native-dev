#!/usr/bin/env bash
# settings-panel-check.sh -- SET-1 gate: owned Win32 settings dialog, hot-apply
# runtime/INI persistence, "asked" write protection (LIVE_SAME=yes), and
# checkbox-binding mutations.
#
# Usage: bash settings-panel-check.sh
# Exit:  0 = PASS, 1 = assertion failed, 2 = missing input / setup error.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")"
ROOT=$PWD
export LC_ALL=C

. "$ROOT/env-msvc.sh" || { echo "FATAL: cannot enter MSVC environment" >&2; exit 2; }

PRODUCT=${SET1_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
TF=${SET1_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${SET1_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}
OUT=${SET1_OUT:-$ROOT/.scratch/settings-panel}
PY=${SET1_PYTHON:-C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe}
[ -x "$PY" ] || PY="C:/Users/Administrator/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe"
TIMEOUT=${SET1_TIMEOUT:-1200}
SKIP_PRODUCT=${SET1_SKIP_PRODUCT:-0}

mkdir -p "$OUT"
fail=0
say_ok() { echo "  OK   $*"; }
say_fail() { echo "  FAIL $*"; fail=1; }
sha_of() { sha256sum < "$1" 2>/dev/null | cut -d' ' -f1; }

PANEL_CPP="$ROOT/native/src/settings_panel.cpp"
STORE_CPP="$ROOT/native/src/settings_store.cpp"
for path in "$PANEL_CPP" "$STORE_CPP" "$ROOT/native/include/settings_panel.h" \
            "$ROOT/native/include/settings_store.h" "$PY"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-set1-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"

PROBE_SRC="$OUT/settings_panel_probe.cpp"
PROBE_EXE="$OUT/settings_panel_probe.exe"

cat > "$PROBE_SRC" <<'CPP'
#include "settings_panel.h"
#include "settings_store.h"

#include <Windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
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

std::string readBytes(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return {};
  return std::string((std::istreambuf_iterator<char>(in)),
    std::istreambuf_iterator<char>());
}

bool rectInside(const tf2::native::SettingsRect& r, int width, int height) {
  return r.w > 0 && r.h > 0 && r.x >= 0 && r.y >= 0
    && (r.x + r.w) <= width && (r.y + r.h) <= height;
}

bool rectsOverlap(const tf2::native::SettingsRect& a,
    const tf2::native::SettingsRect& b) {
  return a.x < (b.x + b.w) && (a.x + a.w) > b.x
    && a.y < (b.y + b.h) && (a.y + a.h) > b.y;
}

void writeTextFile(const std::filesystem::path& path, const std::string& content) {
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
}

} // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: settings_panel_probe <temp-dir>\n");
    return 2;
  }
  const std::filesystem::path workDir(argv[1]);
  std::error_code ec;
  std::filesystem::create_directories(workDir, ec);

  // 1. Pure DPI-aware layout verification across scales.
  {
    const auto p1 = tf2::native::planSettingsPanelLayout(1.0f);
    const auto p15 = tf2::native::planSettingsPanelLayout(1.5f);
    const auto p2 = tf2::native::planSettingsPanelLayout(2.0f);
    check(p1.valid && p15.valid && p2.valid, "layout-valid");
    check(p15.clientWidth > p1.clientWidth && p2.clientWidth > p15.clientWidth
        && p15.clientHeight > p1.clientHeight && p2.clientHeight > p15.clientHeight,
      "layout-dpi-scales");
    const tf2::native::SettingsRect rects[] = {
      p15.title, p15.firstPersonBundle, p15.switchAnimation,
      p15.bulletTracer, p15.cosmetics, p15.hint,
      p15.resetButton, p15.applyButton, p15.closeButton
    };
    bool inside = true;
    bool noOverlap = true;
    for (std::size_t i = 0; i < std::size(rects); ++i) {
      if (!rectInside(rects[i], p15.clientWidth, p15.clientHeight)) inside = false;
      for (std::size_t j = i + 1; j < std::size(rects); ++j) {
        if (rectsOverlap(rects[i], rects[j])) noOverlap = false;
      }
    }
    check(inside && noOverlap, "layout-contained-nonoverlapping");
  }

  // 2. "Asked" write protection: existing INI without new keys stays byte-identical.
  {
    const auto iniPath = workDir / "untouched.ini";
    tf2::native::setSettingsFileOverride(iniPath);
    tf2::native::PersistentSettings baseline{};
    baseline.render.preset = tf2::native::QualityPreset::Standard;
    baseline.render.skybox = true;
    check(tf2::native::saveSettings(baseline), "untouched-seed-save");
    const std::string beforeBytes = readBytes(iniPath);

    tf2::native::PersistentSettings loaded = tf2::native::loadSettings();
    check(loaded.features.firstPersonBundle && loaded.features.switchAnimation
        && loaded.features.bulletTracer && loaded.features.cosmetics,
      "untouched-defaults-true");
    check(!loaded.firstPersonBundleGiven && !loaded.switchAnimationGiven
        && !loaded.bulletTracerGiven && !loaded.cosmeticsGiven,
      "untouched-given-false");
    check(tf2::native::saveSettings(loaded), "untouched-resave");
    const std::string afterBytes = readBytes(iniPath);
    check(beforeBytes == afterBytes, "untouched-ini-byte-identical");
    check(afterBytes.find("firstPersonBundle") == std::string::npos
        && afterBytes.find("switchAnimation") == std::string::npos
        && afterBytes.find("bulletTracer") == std::string::npos
        && afterBytes.find("cosmetics") == std::string::npos,
      "untouched-no-leaked-keys");
  }

  // 3. Dialog creation + initial checkbox state matching INI + hot-apply toggle.
  {
    const auto iniPath = workDir / "mixed.ini";
    writeTextFile(iniPath,
      "[renderer]\r\n"
      "preset=1\r\n"
      "firstPersonBundle=0\r\n"
      "switchAnimation=1\r\n"
      "bulletTracer=0\r\n"
      "cosmetics=1\r\n");
    tf2::native::setSettingsFileOverride(iniPath);
    tf2::native::PersistentSettings persistent = tf2::native::loadSettings();
    check(!persistent.features.firstPersonBundle
        && persistent.features.switchAnimation
        && !persistent.features.bulletTracer
        && persistent.features.cosmetics,
      "ini-initial-values");
    check(persistent.firstPersonBundleGiven && persistent.switchAnimationGiven
        && persistent.bulletTracerGiven && persistent.cosmeticsGiven,
      "ini-given-flags");

    bool rtFirstPerson = true;
    bool rtGesture = true;
    bool rtFoot = true;
    bool rtSwitch = false;
    bool rtTracer = true;
    bool rtCosmetics = false;
    int cosmeticsCallbackCount = 0;
    bool cosmeticsCallbackLast = false;
    int toggledCount = 0;

    tf2::native::SettingsPanelContext ctx;
    ctx.persistent = &persistent;
    ctx.bindings.firstPerson = &rtFirstPerson;
    ctx.bindings.gestureLayer = &rtGesture;
    ctx.bindings.footOrientation = &rtFoot;
    ctx.bindings.switchAnimation = &rtSwitch;
    ctx.bindings.bulletTracer = &rtTracer;
    ctx.bindings.cosmetics = &rtCosmetics;
    ctx.bindings.onCosmeticsChanged = [&](bool enabled) {
      ++cosmeticsCallbackCount;
      cosmeticsCallbackLast = enabled;
    };
    ctx.bindings.onToggled = [&](const char*, bool, bool saved) {
      if (saved) ++toggledCount;
    };

    tf2::native::applyFeatureSettingsToRuntime(persistent.features, ctx.bindings);
    check(!rtFirstPerson && !rtGesture && !rtFoot
        && rtSwitch && !rtTracer && rtCosmetics
        && cosmeticsCallbackCount == 1 && cosmeticsCallbackLast,
      "runtime-seeded-from-ini");

    HWND dialog = tf2::native::createSettingsPanelWindow(nullptr, nullptr, ctx, false);
    check(dialog != nullptr && IsWindow(dialog) != FALSE, "dialog-created");

    HWND c1 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckFirstPerson);
    HWND c2 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckSwitchAnim);
    HWND c3 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckBulletTracer);
    HWND c4 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckCosmetics);
    HWND btnClose = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsButtonClose);
    check(c1 && c2 && c3 && c4 && btnClose, "controls-created");

    const auto isAutoCheckbox = [](HWND w) {
      return (GetWindowLongPtrW(w, GWL_STYLE) & BS_TYPEMASK) == BS_AUTOCHECKBOX;
    };
    check(isAutoCheckbox(c1) && isAutoCheckbox(c2) && isAutoCheckbox(c3) && isAutoCheckbox(c4),
      "controls-bs-autocheckbox");

    const auto isChecked = [](HWND w) {
      return SendMessageW(w, BM_GETCHECK, 0, 0) == BST_CHECKED;
    };
    check(!isChecked(c1) && isChecked(c2) && !isChecked(c3) && isChecked(c4),
      "checkbox-initial-matches-ini");

    // Toggle 1: firstPersonBundle (false -> true) updates all 3 flags + saves INI while open.
    SendMessageW(c1, BM_CLICK, 0, 0);
    check(isChecked(c1) && persistent.features.firstPersonBundle
        && rtFirstPerson && rtGesture && rtFoot,
      "toggle-first-person-bundle-runtime");
    {
      const auto reloaded = tf2::native::loadSettings();
      check(reloaded.features.firstPersonBundle, "toggle-first-person-bundle-ini");
    }

    // Toggle 2: switchAnimation (true -> false)
    SendMessageW(c2, BM_CLICK, 0, 0);
    check(!isChecked(c2) && !persistent.features.switchAnimation && !rtSwitch,
      "toggle-switch-animation-runtime");
    {
      const auto reloaded = tf2::native::loadSettings();
      check(!reloaded.features.switchAnimation, "toggle-switch-animation-ini");
    }

    // Toggle 3: bulletTracer (false -> true)
    SendMessageW(c3, BM_CLICK, 0, 0);
    check(isChecked(c3) && persistent.features.bulletTracer && rtTracer,
      "toggle-bullet-tracer-runtime");
    {
      const auto reloaded = tf2::native::loadSettings();
      check(reloaded.features.bulletTracer, "toggle-bullet-tracer-ini");
    }

    // Toggle 4: cosmetics (true -> false)
    SendMessageW(c4, BM_CLICK, 0, 0);
    check(!isChecked(c4) && !persistent.features.cosmetics && !rtCosmetics
        && cosmeticsCallbackCount == 2 && !cosmeticsCallbackLast,
      "toggle-cosmetics-runtime");
    {
      const auto reloaded = tf2::native::loadSettings();
      check(!reloaded.features.cosmetics, "toggle-cosmetics-ini");
    }

    check(toggledCount == 4, "hot-apply-saved-count");
    check(IsWindow(dialog) != FALSE, "dialog-still-open-during-hot-apply");
    SendMessageW(btnClose, BM_CLICK, 0, 0);
    check(IsWindow(dialog) == FALSE, "dialog-closed-via-close-button");
  }

  // 4. Toggling ONE key on an un-asked INI writes ONLY that key.
  {
    const auto iniPath = workDir / "single-asked.ini";
    writeTextFile(iniPath, "[renderer]\r\npreset=1\r\n");
    tf2::native::setSettingsFileOverride(iniPath);
    tf2::native::PersistentSettings persistent = tf2::native::loadSettings();
    bool rtTracer = true;
    tf2::native::SettingsPanelContext ctx;
    ctx.persistent = &persistent;
    ctx.bindings.bulletTracer = &rtTracer;
    HWND dialog = tf2::native::createSettingsPanelWindow(nullptr, nullptr, ctx, false);
    HWND c3 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckBulletTracer);
    SendMessageW(c3, BM_CLICK, 0, 0);
    tf2::native::closeSettingsPanel(dialog);
    const std::string saved = readBytes(iniPath);
    check(saved.find("bulletTracer=0") != std::string::npos, "single-asked-writes-toggled");
    check(saved.find("firstPersonBundle") == std::string::npos
        && saved.find("switchAnimation") == std::string::npos
        && saved.find("cosmetics") == std::string::npos,
      "single-asked-leaves-others-absent");
  }

  // 5. applyGivenFeatureSettingsToRuntime & bindSettingsPanelContext.
  {
    tf2::native::PersistentSettings p{};
    p.features.firstPersonBundle = false;
    p.features.cosmetics = false;
    p.firstPersonBundleGiven = true;
    p.cosmeticsGiven = false; // unasked: must NOT overwrite runtime!
    bool rtFp = true, rtGesture = true, rtFoot = true, rtCos = true;
    tf2::native::SettingsRuntimeBindings b;
    b.firstPerson = &rtFp;
    b.gestureLayer = &rtGesture;
    b.footOrientation = &rtFoot;
    b.cosmetics = &rtCos;
    tf2::native::applyGivenFeatureSettingsToRuntime(p, b);
    check(!rtFp && !rtGesture && !rtFoot && rtCos, "apply-given-respects-asked");
    tf2::native::bindSettingsPanelContext(&p, b);
    check(tf2::native::boundSettingsPanelContext() != nullptr
        && tf2::native::boundSettingsPanelContext()->persistent == &p,
      "bind-context-set");
    tf2::native::bindSettingsPanelContext(nullptr, {});
    check(tf2::native::boundSettingsPanelContext() == nullptr, "bind-context-cleared");
  }

  // 6. Reset stages compiled defaults without persisting; Apply/Enter commit
  //    through the same save+hot-apply path a click uses; Esc discards staged
  //    state. Each step asserts both the dialog checks and the INI on disk.
  {
    const auto iniPath = workDir / "reset-apply.ini";
    writeTextFile(iniPath,
      "[renderer]\r\n"
      "preset=1\r\n"
      "firstPersonBundle=0\r\n"
      "switchAnimation=0\r\n"
      "bulletTracer=0\r\n"
      "cosmetics=0\r\n");
    tf2::native::setSettingsFileOverride(iniPath);
    tf2::native::PersistentSettings persistent = tf2::native::loadSettings();
    bool rtFirstPerson = false;
    bool rtGesture = false;
    bool rtFoot = false;
    bool rtSwitch = false;
    bool rtTracer = false;
    bool rtCosmetics = false;
    int toggles = 0;
    const auto isChecked = [](HWND w) {
      return SendMessageW(w, BM_GETCHECK, 0, 0) == BST_CHECKED;
    };
    tf2::native::SettingsPanelContext ctx;
    ctx.persistent = &persistent;
    ctx.bindings.firstPerson = &rtFirstPerson;
    ctx.bindings.gestureLayer = &rtGesture;
    ctx.bindings.footOrientation = &rtFoot;
    ctx.bindings.switchAnimation = &rtSwitch;
    ctx.bindings.bulletTracer = &rtTracer;
    ctx.bindings.cosmetics = &rtCosmetics;
    ctx.bindings.onToggled = [&](const char*, bool, bool saved) {
      if (saved) ++toggles;
    };
    tf2::native::applyFeatureSettingsToRuntime(persistent.features, ctx.bindings);

    HWND dialog = tf2::native::createSettingsPanelWindow(nullptr, nullptr, ctx, false);
    HWND c1 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckFirstPerson);
    HWND c2 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckSwitchAnim);
    HWND c3 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckBulletTracer);
    HWND c4 = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsCheckCosmetics);
    HWND btnReset = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsButtonReset);
    HWND btnApply = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsButtonApply);
    HWND btnClose = tf2::native::settingsPanelControl(dialog, tf2::native::kSettingsButtonClose);
    check(dialog && c1 && c2 && c3 && c4 && btnReset && btnApply && btnClose,
      "reset-apply-controls-created");

    const auto buttonStyle = [](HWND w) {
      return GetWindowLongPtrW(w, GWL_STYLE) & BS_TYPEMASK;
    };
    check(buttonStyle(btnReset) == BS_PUSHBUTTON
        && buttonStyle(btnApply) == BS_DEFPUSHBUTTON
        && buttonStyle(btnClose) == BS_PUSHBUTTON,
      "reset-apply-button-styles");

    // Space activates the focused auto-checkbox (the button class turns the
    // key pair into BN_CLICKED; the dialog must not swallow it).
    SendMessageW(c1, WM_KEYDOWN, VK_SPACE, 0);
    SendMessageW(c1, WM_KEYUP, VK_SPACE, 0);
    check(isChecked(c1) && persistent.features.firstPersonBundle && rtFirstPerson
        && rtGesture && rtFoot, "space-toggles-checkbox");
    SendMessageW(c1, WM_KEYDOWN, VK_SPACE, 0);
    SendMessageW(c1, WM_KEYUP, VK_SPACE, 0);
    check(!isChecked(c1) && !persistent.features.firstPersonBundle && !rtFirstPerson,
      "space-toggles-back");
    check(toggles == 2, "space-toggle-saved-count");

    const std::string beforeReset = readBytes(iniPath);
    SendMessageW(btnReset, BM_CLICK, 0, 0);
    check(isChecked(c1) && isChecked(c2) && isChecked(c3) && isChecked(c4),
      "reset-checks-compiled-defaults");
    check(!persistent.features.firstPersonBundle && !persistent.features.switchAnimation
        && !persistent.features.bulletTracer && !persistent.features.cosmetics,
      "reset-does-not-touch-persistent");
    check(readBytes(iniPath) == beforeReset, "reset-does-not-write-ini");
    check(toggles == 2, "reset-does-not-hot-apply");

    SendMessageW(btnApply, BM_CLICK, 0, 0);
    check(persistent.features.firstPersonBundle && persistent.features.switchAnimation
        && persistent.features.bulletTracer && persistent.features.cosmetics
        && rtFirstPerson && rtGesture && rtFoot && rtSwitch && rtTracer && rtCosmetics,
      "apply-writes-and-hot-applies");
    {
      const auto reloaded = tf2::native::loadSettings();
      check(reloaded.features.firstPersonBundle && reloaded.features.switchAnimation
          && reloaded.features.bulletTracer && reloaded.features.cosmetics,
        "apply-persists-all");
    }
    check(toggles == 6, "apply-saved-count");

    // Enter applies staged state: stage switchAnimation off with BM_SETCHECK
    // (no notification), then press Enter on the dialog.
    SendMessageW(c2, BM_SETCHECK, BST_UNCHECKED, 0);
    SendMessageW(dialog, WM_KEYDOWN, VK_RETURN, 0);
    check(!persistent.features.switchAnimation && !rtSwitch, "enter-applies-staged");
    {
      const auto reloaded = tf2::native::loadSettings();
      check(!reloaded.features.switchAnimation, "enter-applies-ini");
    }
    check(toggles == 7, "enter-saved-count");

    // Esc cancels: stage bulletTracer off, then close; nothing is written.
    SendMessageW(c3, BM_SETCHECK, BST_UNCHECKED, 0);
    const std::string beforeEsc = readBytes(iniPath);
    SendMessageW(dialog, WM_KEYDOWN, VK_ESCAPE, 0);
    check(IsWindow(dialog) == FALSE, "escape-closes-dialog");
    check(persistent.features.bulletTracer && readBytes(iniPath) == beforeEsc,
      "escape-discards-staged");
    check(toggles == 7, "escape-does-not-apply");
  }

  // 7. Keyboard navigation: the pure model wraps in both directions and does
  //    not consume non-traversal keys; the real dialog tab chain reaches every
  //    checkbox and button with no focus trap.
  {
    using namespace tf2::native;
    const int order[] = {
      kSettingsCheckFirstPerson, kSettingsCheckSwitchAnim,
      kSettingsCheckBulletTracer, kSettingsCheckCosmetics,
      kSettingsButtonReset, kSettingsButtonApply, kSettingsButtonClose
    };
    bool forwardOk = true;
    bool backwardOk = true;
    for (int i = 0; i < 7; ++i) {
      forwardOk = forwardOk
        && settingsPanelNavigate(order[i], VK_DOWN, false) == order[(i + 1) % 7]
        && settingsPanelNavigate(order[i], VK_RIGHT, false) == order[(i + 1) % 7]
        && settingsPanelNavigate(order[i], VK_TAB, false) == order[(i + 1) % 7];
      backwardOk = backwardOk
        && settingsPanelNavigate(order[i], VK_UP, false) == order[(i + 6) % 7]
        && settingsPanelNavigate(order[i], VK_LEFT, false) == order[(i + 6) % 7]
        && settingsPanelNavigate(order[i], VK_TAB, true) == order[(i + 6) % 7];
    }
    check(forwardOk, "nav-forward-wraps");
    check(backwardOk, "nav-backward-wraps");
    check(settingsPanelNavigate(order[0], VK_SPACE, false) == 0
        && settingsPanelNavigate(order[0], VK_RETURN, false) == 0,
      "nav-non-traversal-keys");

    const auto iniPath = workDir / "tab-chain.ini";
    writeTextFile(iniPath, "[renderer]\r\npreset=1\r\n");
    setSettingsFileOverride(iniPath);
    PersistentSettings persistent = loadSettings();
    SettingsPanelContext ctx;
    ctx.persistent = &persistent;
    HWND dialog = createSettingsPanelWindow(nullptr, nullptr, ctx, false);
    check(dialog != nullptr, "tab-chain-dialog-created");
    std::vector<HWND> chain;
    HWND first = GetNextDlgTabItem(dialog, nullptr, FALSE);
    if (!first) {
      for (HWND child = GetWindow(dialog, GW_CHILD); child;
           child = GetWindow(child, GW_HWNDNEXT)) {
        if ((GetWindowLongPtrW(child, GWL_STYLE) & WS_TABSTOP) != 0) {
          first = child;
          break;
        }
      }
    }
    HWND current = first;
    for (int i = 0; i < 8 && current; ++i) {
      chain.push_back(current);
      current = GetNextDlgTabItem(dialog, current, FALSE);
      if (current == first) break;
    }
    bool seen[7] = {};
    for (HWND control : chain) {
      const int id = GetDlgCtrlID(control);
      for (int i = 0; i < 7; ++i) {
        if (order[i] == id) seen[i] = true;
      }
    }
    bool allSeen = true;
    for (bool value : seen) allSeen = allSeen && value;
    check(chain.size() == 7 && allSeen, "tab-chain-covers-all-controls");
    closeSettingsPanel(dialog);
  }

  if (g_failures == 0) {
    std::printf("SETTINGS-PANEL-PROBE=PASS\n");
    return 0;
  }
  std::printf("SETTINGS-PANEL-PROBE=FAIL failures=%d\n", g_failures);
  return 1;
}
CPP

compile_probe() {
  local log="$1"
  local probe_win probe_src_win out_win core_lib_win
  probe_win=$(cygpath -w "$PROBE_EXE")
  probe_src_win=$(cygpath -w "$PROBE_SRC")
  out_win=$(cygpath -w "$OUT")
  core_lib_win=$(cygpath -w "$ROOT/native/build-nmake/tf2_core.lib")
  (
    cd "$ROOT" || exit 2
    MSYS_NO_PATHCONV=1 cl /nologo /std:c++17 /MT /W4 /WX /permissive- /EHsc /utf-8 \
      /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN \
      /I native/include \
      /Fo:"$out_win\\" /Fe:"$probe_win" \
      "$probe_src_win" \
      native/src/settings_panel.cpp \
      native/src/settings_store.cpp \
      native/src/native_renderer_settings.cpp \
      "$core_lib_win" \
      /link user32.lib gdi32.lib shell32.lib ole32.lib > "$log" 2>&1
  )
}

echo "=== A: compile & run settings_panel_probe under /W4 /WX ==="
if compile_probe "$OUT/probe-build.log"; then
  say_ok "A probe compiled cleanly under /W4 /WX"
else
  cat "$OUT/probe-build.log"
  say_fail "A probe compile failed"
fi

"$PROBE_EXE" "$(cygpath -w "$ISO_DIR/probe")" > "$OUT/probe-run.log" 2>&1
probe_rc=$?
cat "$OUT/probe-run.log"
if [ "$probe_rc" -eq 0 ] && grep -qa '^SETTINGS-PANEL-PROBE=PASS$' "$OUT/probe-run.log"; then
  say_ok "A settings_panel_probe PASS"
else
  say_fail "A settings_panel_probe failed (rc=$probe_rc)"
fi

echo "=== B: live product: panel open/close LIVE_SAME; checkbox hot-apply ==="
PS_DRIVE="$ROOT/settings-panel-drive.ps1"
if [ "$SKIP_PRODUCT" = "1" ]; then
  say_ok "B live product skipped by SET1_SKIP_PRODUCT=1"
elif [ ! -x "$PRODUCT" ] || [ ! -e "$TF" ] || [ ! -e "$DEMO" ]; then
  say_fail "B missing product/tf/demo ($PRODUCT)"
elif [ ! -e "$PS_DRIVE" ]; then
  say_fail "B missing input: $PS_DRIVE"
else
  LIVE_UI="$ISO_DIR/live-ui.ini"
  : > "$LIVE_UI"
  FIXTURE="$ROOT/native/tests/fixtures/gate-settings.ini"
  TICK=64161

  # B1: control frame and ini from a pristine copy of the fail-closed fixture.
  LIVE_SEED_INI="$ISO_DIR/live-seed-settings.ini"
  cp "$FIXTURE" "$LIVE_SEED_INI"
  timeout "$TIMEOUT" "$PRODUCT" --window-size 1280x720 --quality standard \
    --tf-root "$TF" --hidden-window --audio-disabled \
    --settings-file "$LIVE_SEED_INI" --ui-settings-file "$LIVE_UI" \
    --demo "$DEMO" --capture-tick "$TICK" --playback-speed 8 \
    --capture-frame "$OUT/live-seed.bmp" > "$OUT/live-seed.log" 2>&1
  seed_rc=$?
  seed_sha=$(sha_of "$LIVE_SEED_INI")

  # B2: the same seed, but the panel is opened and closed mid-run through the
  # product's real Ctrl+, hotkey (settings-panel-drive.ps1 posts it with the
  # modifier held until the dialog proves dispatch). The captured frame and the
  # settings file must both stay byte-identical to B1: opening settings cannot
  # move what the user was looking at, and an un-asked ini must not gain keys.
  LIVE_OPEN_INI="$ISO_DIR/live-openclose-settings.ini"
  cp "$FIXTURE" "$LIVE_OPEN_INI"
  OPEN_TRACE="$OUT/live-openclose.trace"
  TF2_NATIVE_TRACE="$(cygpath -w "$OPEN_TRACE")" \
    timeout "$TIMEOUT" "$PRODUCT" --window-size 1280x720 --quality standard \
    --tf-root "$TF" --hidden-window --audio-disabled \
    --settings-file "$LIVE_OPEN_INI" --ui-settings-file "$LIVE_UI" \
    --demo "$DEMO" --capture-tick "$TICK" --playback-speed 8 \
    --capture-frame "$OUT/live-openclose.bmp" > "$OUT/live-openclose.log" 2>&1 &
  open_prod=$!
  MSYS2_ARG_CONV_EXCL='*' powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass \
    -File "$(cygpath -w "$PS_DRIVE")" -ProcessName tf2_demo_native \
    -CommandLineMatch "live-openclose.bmp" \
    -Out "$(cygpath -w "$OUT/live-openclose-drive.txt")" \
    -Controls "" -SettleMs 4000 -TimeoutSeconds 300 \
    > "$OUT/live-openclose-drive.log" 2>&1
  open_drive_rc=$?
  wait "$open_prod"
  open_rc=$?
  open_sha=$(sha_of "$LIVE_OPEN_INI")
  open_leaked=$(grep -cE '^(firstPersonBundle|switchAnimation|bulletTracer|cosmetics)=' "$LIVE_OPEN_INI" || true)
  open_frame_same=0
  cmp -s "$OUT/live-seed.bmp" "$OUT/live-openclose.bmp" && open_frame_same=1
  if [ "$seed_rc" -eq 0 ] && [ "$open_rc" -eq 0 ] && [ "$open_drive_rc" -eq 0 ] \
      && grep -qa '^DRIVE=PASS' "$OUT/live-openclose-drive.txt" \
      && [ "$seed_sha" = "$open_sha" ] && [ "${open_leaked:-0}" -eq 0 ] \
      && [ "$open_frame_same" -eq 1 ] \
      && grep -qa 'settings: panel open' "$OPEN_TRACE" \
      && grep -qa 'settings: panel close ok=1' "$OPEN_TRACE"; then
    echo "  LIVE_SAME=yes sha=$open_sha frame_same=1 panel_open=1 panel_close=1"
    say_ok "B panel open/close left the frame and settings.ini byte-identical (LIVE_SAME=yes)"
  else
    echo "  LIVE_SAME=no seed_rc=$seed_rc open_rc=$open_rc drive_rc=$open_drive_rc before=$seed_sha after=$open_sha leaked=${open_leaked:-0} frame_same=$open_frame_same"
    say_fail "B panel open/close changed the frame or settings.ini"
  fi

  # B3: toggle checkboxes. 4401 is the first-person BUNDLE (one checkbox, three
  # runtime flags: person/gesture/foot) and is clicked twice to prove both
  # directions; 4402/4403 are the A13/A15 placeholders on this branch (settings
  # keys exist, runtime flags do not, so the trace reports switch/tracer=-1);
  # 4404 is cosmetics, which reaches the existing enum through the hook.
  TOGGLE_INI="$ISO_DIR/toggle-settings.ini"
  { cat "$FIXTURE"; printf '\r\nfirstPersonBundle=1\r\nswitchAnimation=1\r\nbulletTracer=1\r\ncosmetics=0\r\n'; } > "$TOGGLE_INI"
  TOGGLE_TRACE="$OUT/toggle.trace"
  TF2_NATIVE_TRACE="$(cygpath -w "$TOGGLE_TRACE")" \
    timeout "$TIMEOUT" "$PRODUCT" --window-size 1280x720 --quality standard \
    --tf-root "$TF" --hidden-window --audio-disabled \
    --settings-file "$TOGGLE_INI" --ui-settings-file "$LIVE_UI" \
    --demo "$DEMO" --playback-speed 8 > "$OUT/toggle.log" 2>&1 &
  toggle_prod=$!
  MSYS2_ARG_CONV_EXCL='*' powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass \
    -File "$(cygpath -w "$PS_DRIVE")" -ProcessName tf2_demo_native \
    -CommandLineMatch "toggle-settings.ini" \
    -Out "$(cygpath -w "$OUT/toggle-drive.txt")" \
    -Controls "4401,4401,4402,4403,4404" -SettleMs 4000 -TimeoutSeconds 300 -QuitMain \
    > "$OUT/toggle-drive.log" 2>&1
  toggle_drive_rc=$?
  wait "$toggle_prod"
  toggle_rc=$?
  toggle_ok=1
  grep -qa '^DRIVE=PASS' "$OUT/toggle-drive.txt" || toggle_ok=0
  # The writer emits CRLF, so these match the key/value and not the line end.
  grep -qa '^firstPersonBundle=1' "$TOGGLE_INI" || toggle_ok=0
  grep -qa '^switchAnimation=0' "$TOGGLE_INI" || toggle_ok=0
  grep -qa '^bulletTracer=0' "$TOGGLE_INI" || toggle_ok=0
  grep -qa '^cosmetics=1' "$TOGGLE_INI" || toggle_ok=0
  grep -qa 'settings: toggle key=firstPersonBundle value=0 saved=1 firstPerson=0 gesture=0 foot=0 switch=1 tracer=1 cosmetics=1' "$TOGGLE_TRACE" || toggle_ok=0
  grep -qa 'settings: toggle key=firstPersonBundle value=1 saved=1 firstPerson=1 gesture=1 foot=1 switch=1 tracer=1 cosmetics=1' "$TOGGLE_TRACE" || toggle_ok=0
  grep -qa 'settings: toggle key=switchAnimation value=0 saved=1 .*switch=0' "$TOGGLE_TRACE" || toggle_ok=0
  grep -qa 'settings: toggle key=bulletTracer value=0 saved=1 .*tracer=0' "$TOGGLE_TRACE" || toggle_ok=0
  grep -qa 'settings: toggle key=cosmetics value=1 saved=1 .*cosmetics=1' "$TOGGLE_TRACE" || toggle_ok=0
  if [ "$toggle_drive_rc" -eq 0 ] && [ "$toggle_rc" -eq 0 ] && [ "$toggle_ok" -eq 1 ]; then
    say_ok "B toggle wrote the ini and hot-applied (bundle=3 flags; A13/A15 pointers live)"
  else
    echo "  TOGGLE=no drive_rc=$toggle_drive_rc product_rc=$toggle_rc ok=$toggle_ok"
    say_fail "B toggle did not write/hot-apply as expected"
  fi

  # B4: Reset then Apply through the real controls, and Esc through the real
  # modal pump. Reset only stages the compiled defaults (no trace, no write);
  # Apply commits all four keys and hot-applies them; Esc closes the dialog.
  B4_INI="$ISO_DIR/reset-apply-settings.ini"
  { cat "$FIXTURE"; printf '\r\nfirstPersonBundle=0\r\nswitchAnimation=0\r\nbulletTracer=0\r\ncosmetics=0\r\n'; } > "$B4_INI"
  B4_TRACE="$OUT/reset-apply.trace"
  TF2_NATIVE_TRACE="$(cygpath -w "$B4_TRACE")" \
    timeout "$TIMEOUT" "$PRODUCT" --window-size 1280x720 --quality standard \
    --tf-root "$TF" --hidden-window --audio-disabled \
    --settings-file "$B4_INI" --ui-settings-file "$LIVE_UI" \
    --demo "$DEMO" --playback-speed 8 > "$OUT/reset-apply.log" 2>&1 &
  b4_prod=$!
  MSYS2_ARG_CONV_EXCL='*' powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass \
    -File "$(cygpath -w "$PS_DRIVE")" -ProcessName tf2_demo_native \
    -CommandLineMatch "reset-apply-settings.ini" \
    -Out "$(cygpath -w "$OUT/reset-apply-drive.txt")" \
    -Controls "4408,4409" -OpenViaMenuCommand -EscapeClose -SettleMs 4000 -TimeoutSeconds 300 -QuitMain \
    > "$OUT/reset-apply-drive.log" 2>&1
  b4_drive_rc=$?
  wait "$b4_prod"
  b4_rc=$?
  b4_ok=1
  grep -qa '^DRIVE=PASS' "$OUT/reset-apply-drive.txt" || b4_ok=0
  grep -qa '^drive.escape=1' "$OUT/reset-apply-drive.txt" || b4_ok=0
  grep -qa '^firstPersonBundle=1' "$B4_INI" || b4_ok=0
  grep -qa '^switchAnimation=1' "$B4_INI" || b4_ok=0
  grep -qa '^bulletTracer=1' "$B4_INI" || b4_ok=0
  grep -qa '^cosmetics=1' "$B4_INI" || b4_ok=0
  b4_toggles=$(grep -ac 'settings: toggle key=' "$B4_TRACE" || true)
  [ "${b4_toggles:-0}" -eq 4 ] || b4_ok=0
  grep -qa 'settings: toggle key=firstPersonBundle value=1 saved=1 firstPerson=1 gesture=1 foot=1' "$B4_TRACE" || b4_ok=0
  grep -qa 'settings: toggle key=switchAnimation value=1 saved=1 .*switch=1' "$B4_TRACE" || b4_ok=0
  grep -qa 'settings: toggle key=bulletTracer value=1 saved=1 .*tracer=1' "$B4_TRACE" || b4_ok=0
  grep -qa 'settings: toggle key=cosmetics value=1 saved=1 .*cosmetics=1' "$B4_TRACE" || b4_ok=0
  if [ "$b4_drive_rc" -eq 0 ] && [ "$b4_rc" -eq 0 ] && [ "$b4_ok" -eq 1 ]; then
    say_ok "B reset staged defaults, apply wrote/hot-applied all four, Esc closed (LIVE)"
  else
    echo "  RESET-APPLY=no drive_rc=$b4_drive_rc product_rc=$b4_rc ok=$b4_ok toggles=${b4_toggles:-0}"
    say_fail "B reset/apply/escape live flow did not behave as expected"
  fi
fi

echo "=== C: mutations must go red ==="
PANEL_BAK="$OUT/settings_panel.cpp.orig"
STORE_BAK="$OUT/settings_store.cpp.orig"
cp "$PANEL_CPP" "$PANEL_BAK"
cp "$STORE_CPP" "$STORE_BAK"
PANEL_ORIG_SHA=$(sha_of "$PANEL_CPP")
STORE_ORIG_SHA=$(sha_of "$STORE_CPP")

restore_sources() {
  cp "$PANEL_BAK" "$PANEL_CPP"
  cp "$STORE_BAK" "$STORE_CPP"
  touch "$PANEL_CPP" "$STORE_CPP"
}
_prev_trap=$(trap -p EXIT)
if [ -n "$_prev_trap" ]; then
  _prev_action=${_prev_trap#trap -- }
  _prev_action=${_prev_action% EXIT}
  case "$_prev_action" in
    \'*\') _prev_action=${_prev_action#\'}; _prev_action=${_prev_action%\'} ;;
  esac
  trap "$_prev_action; restore_sources" EXIT
else
  trap 'restore_sources' EXIT
fi

run_mutation() {
  local name="$1" target_file="$2" old_str="$3" new_str="$4"
  "$PY" -I - "$target_file" "$old_str" "$new_str" <<'PYMUT'
import sys
path, old, new = sys.argv[1], sys.argv[2], sys.argv[3]
text = open(path, encoding="utf-8").read()
if text.count(old) != 1:
    raise SystemExit(f"anchor count={text.count(old)} for {old!r}")
open(path, "w", encoding="utf-8", newline="\n").write(text.replace(old, new, 1))
PYMUT
  if [ $? -ne 0 ]; then
    restore_sources
    say_fail "C mutation $name anchor failed"
    return
  fi
  if ! compile_probe "$OUT/mut-$name-build.log"; then
    restore_sources
    say_fail "C mutation $name failed to compile"
    return
  fi
  "$PROBE_EXE" "$(cygpath -w "$ISO_DIR/mut-$name")" > "$OUT/mut-$name-run.log" 2>&1
  local rc=$?
  restore_sources
  if [ "$rc" -ne 0 ] && grep -qa '^SETTINGS-PANEL-PROBE=FAIL' "$OUT/mut-$name-run.log"; then
    say_ok "C mutation $name went red (rc=$rc)"
  else
    say_fail "C mutation $name did not go red (rc=$rc)"
  fi
}

# M1: break checkbox binding for firstPersonBundle (bundle fails to update runtime flags).
run_mutation "m1-broken-binding" "$PANEL_CPP" \
  "if (bindings.firstPerson) *bindings.firstPerson = checked;" \
  "if (bindings.firstPerson) *bindings.firstPerson = !checked;"

# M2: break "asked" protection in settings_store.cpp (derive asked from default-true value).
run_mutation "m2-asked-leak" "$STORE_CPP" \
  "((settings.bulletTracerGiven || hasKey(file, L\"bulletTracer\"))" \
  "((settings.features.bulletTracer || hasKey(file, L\"bulletTracer\"))"

# M3: break hot-apply INI save on checkbox click.
run_mutation "m3-broken-save" "$PANEL_CPP" \
  "const bool saved = saveSettings(persistent);" \
  "const bool saved = false; (void)persistent;"

# M4: break Reset so it stages nothing; the dialog silently keeps the old
# checkbox states and Apply can never reach the compiled defaults.
run_mutation "m4-broken-reset" "$PANEL_CPP" \
  "      resetSettingsPanelDefaults(hwnd);" \
  "      (void)hwnd;"

# M5: break Apply so it writes the inverse of the staged value; neither the
# persistent settings nor the runtime flags reach the dialog state.
run_mutation "m5-broken-apply" "$PANEL_CPP" \
  "if (applyCheckboxToggle(*state, item.id, value)) ++applied;" \
  "if (applyCheckboxToggle(*state, item.id, !value)) ++applied;"

restore_sources
if [ "$(sha_of "$PANEL_CPP")" = "$PANEL_ORIG_SHA" ] && [ "$(sha_of "$STORE_CPP")" = "$STORE_ORIG_SHA" ]; then
  say_ok "C sources restored byte-identically"
else
  say_fail "C source restore mismatch"
fi

if compile_probe "$OUT/probe-restored-build.log" \
    && "$PROBE_EXE" "$(cygpath -w "$ISO_DIR/restored")" > "$OUT/probe-restored-run.log" 2>&1 \
    && grep -qa '^SETTINGS-PANEL-PROBE=PASS$' "$OUT/probe-restored-run.log"; then
  say_ok "C restored probe PASS"
else
  say_fail "C restored probe failed"
fi

echo
if [ "$fail" -eq 0 ]; then
  echo "SETTINGS-PANEL=PASS"
  exit 0
fi
echo "SETTINGS-PANEL=FAIL"
exit 1
