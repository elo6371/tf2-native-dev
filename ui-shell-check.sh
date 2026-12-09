#!/usr/bin/env bash
# ui-shell-check.sh -- S2 gate (--ui-shell on|off): planShellLayout DPI/size
# invariants, Win32 menu/toolbar/statusbar chrome, dynamic hotkey labels,
# --ui-shell on/off CLI & off-mode invariance, and targeted mutations.
#
# Usage: bash ui-shell-check.sh [--unlocked]
# Exit:  0 = PASS, 1 = assertion failed, 2 = missing input / setup error.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")"
ROOT=$PWD
export LC_ALL=C

UNLOCKED=0
for arg in "$@"; do
  if [ "$arg" = "--unlocked" ]; then
    UNLOCKED=1
  fi
done
export TF2_UI_SHELL_UNLOCKED=$UNLOCKED

. "$ROOT/env-msvc.sh" || { echo "FATAL: cannot enter MSVC environment" >&2; exit 2; }

PRODUCT=${UISHELL_PRODUCT:-$ROOT/native/build-nmake/tf2_demo_native.exe}
TF=${UISHELL_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}
DEMO=${UISHELL_DEMO:-D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem}
OUT=${UISHELL_OUT:-$ROOT/.scratch/ui-shell}
PY=${UISHELL_PYTHON:-C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe}
[ -x "$PY" ] || PY="C:/Users/Administrator/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/python.exe"
SKIP_PRODUCT=${UISHELL_SKIP_PRODUCT:-0}

mkdir -p "$OUT"
fail=0
say_ok() { echo "  OK   $*"; }
say_fail() { echo "  FAIL $*"; fail=1; }
sha_of() { sha256sum < "$1" 2>/dev/null | cut -d' ' -f1; }

UI_SHELL_CPP="$ROOT/native/src/ui_shell.cpp"
NATIVE_UI_CPP="$ROOT/native/src/native_ui.cpp"
UI_STRINGS_CPP="$ROOT/native/src/ui_strings.cpp"
CORE_LIB="$ROOT/native/build-nmake/tf2_core.lib"

for path in "$UI_SHELL_CPP" "$NATIVE_UI_CPP" "$UI_STRINGS_CPP" \
            "$ROOT/native/include/ui_shell.h" \
            "$ROOT/native/include/ui_strings.h" \
            "$ROOT/native/include/native_ui.h" \
            "$PY"; do
  [ -e "$path" ] || { echo "FATAL: missing input: $path" >&2; exit 2; }
done

ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-uis2-iso.XXXXXX") || {
  echo "FATAL: cannot create isolated directory" >&2; exit 2; }
. "$ROOT/verify-iso.sh"
iso_chain_exit "$ISO_DIR"

PROBE_SRC="$OUT/ui_shell_probe.cpp"
PROBE_EXE="$OUT/ui_shell_probe.exe"

cat > "$PROBE_SRC" <<'CPP'
#include "keybinds.h"
#include "native_ui.h"
#include "ui_shell.h"
#include "ui_strings.h"

#include <Windows.h>
#include <commctrl.h>

#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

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

bool insideClient(const tf2::native::UiRect& r, int width, int height) {
  return r.x >= 0 && r.y >= 0 && r.w >= 0 && r.h >= 0
    && (r.x + r.w) <= width && (r.y + r.h) <= height;
}

bool rectPositiveValid(const tf2::native::UiShellLayoutPlan& plan) {
  if (!plan.valid) return false;
  constexpr std::size_t count = static_cast<std::size_t>(tf2::native::UiShellRegionId::Count);
  for (std::size_t i = 0; i < count; ++i) {
    if (!insideClient(plan.rects[i], plan.clientWidth, plan.clientHeight)) return false;
    for (std::size_t j = i + 1; j < count; ++j) {
      if (tf2::native::uiRectsOverlap(plan.rects[i], plan.rects[j])) return false;
    }
  }
  const auto& tb = plan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::Toolbar)];
  const auto& vp = plan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::Viewport)];
  const auto& panel = plan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::PlayerPanel)];
  const auto& tl = plan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::Timeline)];
  const auto& sb = plan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::StatusBar)];
  if ((tb.h + vp.h + tl.h + sb.h) != plan.clientHeight) return false;
  if ((vp.w + panel.w) != plan.clientWidth) return false;
  return true;
}

std::wstring menuItemString(HMENU menuBar, UINT id) {
  // S2b: menu items are MF_OWNERDRAW now, so MIIM_STRING no longer sees the
  // label; uiShellMenuItemLabel reads the owner-draw item data.
  return tf2::native::uiShellMenuItemLabel(menuBar, id);
}

ULONG_PTR menuItemData(HMENU menuBar, UINT id) {
  MENUITEMINFOW info{};
  info.cbSize = sizeof(info);
  info.fMask = MIIM_FTYPE | MIIM_DATA;
  if (!GetMenuItemInfoW(menuBar, id, FALSE, &info)) return 0;
  return (info.fType & MF_OWNERDRAW) ? info.dwItemData : 0;
}

// A 256x64 top-down 32bpp DIB so the real WM_DRAWITEM / NM_CUSTOMDRAW code
// paints into a surface the probe can sample. pixelAt converts the DIB's
// 0x00RRGGBB layout back to COLORREF.
struct SampleSurface {
  HDC dc = nullptr;
  HBITMAP bitmap = nullptr;
  HGDIOBJ oldBitmap = nullptr;
  std::uint32_t* bits = nullptr;
  int width = 256;
  int height = 64;

  bool create() {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* raw = nullptr;
    bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &raw, nullptr, 0);
    dc = CreateCompatibleDC(nullptr);
    if (!bitmap || !dc) return false;
    bits = static_cast<std::uint32_t*>(raw);
    oldBitmap = SelectObject(dc, bitmap);
    return true;
  }
  void clear() {
    if (bits) std::memset(bits, 0, static_cast<std::size_t>(width) * height * 4u);
  }
  COLORREF pixelAt(int x, int y) const {
    if (!bits || x < 0 || y < 0 || x >= width || y >= height) return CLR_INVALID;
    const std::uint32_t v = bits[static_cast<std::size_t>(y) * width + x];
    return RGB((v >> 16) & 0xFFu, (v >> 8) & 0xFFu, v & 0xFFu);
  }
  bool hasInk(COLORREF background) const {
    if (!bits) return false;
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        if (pixelAt(x, y) != background) return true;
      }
    }
    return false;
  }
  void destroy() {
    if (dc && oldBitmap) SelectObject(dc, oldBitmap);
    if (bitmap) DeleteObject(bitmap);
    if (dc) DeleteDC(dc);
  }
};

}  // namespace

int main() {
  // 1. Pure layout planner verification across DPI scales x sizes x modes.
  {
    const float dpis[] = {1.0f, 1.25f, 1.5f, 2.0f};
    const int widths[] = {200, 640, 1024, 1280, 1920, 3840};
    const int heights[] = {150, 480, 600, 720, 1080, 2160};
    bool allOk = true;
    int cases = 0;
    for (float dpi : dpis) {
      for (int i = 0; i < 6; ++i) {
        const int w = widths[i];
        const int h = heights[i];
        for (int panel = 0; panel <= 1; ++panel) {
          for (int fs = 0; fs <= 1; ++fs) {
            const auto plan = tf2::native::planShellLayout(w, h, dpi, panel != 0, fs != 0);
            if (!rectPositiveValid(plan)) allOk = false;
            ++cases;
          }
        }
      }
    }
    check(allOk && cases == 96, "shell-layout-96-cases");
    const auto invalidZero = tf2::native::planShellLayout(0, 720, 1.0f);
    const auto invalidDpi = tf2::native::planShellLayout(1280, 720, 0.0f);
    check(!invalidZero.valid && !invalidDpi.valid, "shell-layout-refuses-invalid");

    const auto winPlan = tf2::native::planShellLayout(1280, 720, 1.0f, true, false);
    const auto& vp = winPlan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::Viewport)];
    const auto& panel = winPlan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::PlayerPanel)];
    check(vp.w == 1060 && panel.w == 220 && vp.h == 630, "shell-layout-1280x720-panel");

    const auto fsPlan = tf2::native::planShellLayout(1920, 1080, 1.0f, true, true);
    const auto& fsVp = fsPlan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::Viewport)];
    const auto& fsTb = fsPlan.rects[static_cast<std::size_t>(tf2::native::UiShellRegionId::Toolbar)];
    check(fsVp.w == 1920 && fsVp.h == 1080 && fsTb.h == 0, "shell-layout-fullscreen-collapses-bars");
  }

  // 2. Chinese UI string table integrity.
  {
    bool allNonEmpty = true;
    for (std::size_t i = 0; i < static_cast<std::size_t>(tf2::native::UiTextId::Count); ++i) {
      const wchar_t* text = tf2::native::uiText(static_cast<tf2::native::UiTextId>(i));
      if (!text || text[0] == L'\0') allNonEmpty = false;
    }
    check(allNonEmpty, "ui-strings-all-populated");
  }

  // 3. Hidden Win32 window + menu bar + TOOLBARWINDOW32 + STATUSBAR_CLASSW.
  {
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = instance;
    wc.lpszClassName = L"Tf2UiShellProbeClass";
    RegisterClassExW(&wc);

    HWND host = CreateWindowExW(
      0, wc.lpszClassName, L"probe",
      WS_OVERLAPPEDWINDOW, 0, 0, 1280, 720,
      nullptr, nullptr, instance, nullptr);
    check(host != nullptr, "probe-host-window-created");

    tf2::native::KeyBindTable keybinds = tf2::native::defaultKeyBindings();
    keybinds.registerDefault("hud.overview", tf2::native::parseChord("M"));
    keybinds.registerDefault("hud.toggle", tf2::native::parseChord("Shift+H"));

    tf2::native::UiShellChrome chrome;
    const bool created = tf2::native::createUiShellChrome(host, instance, &keybinds, nullptr,
      chrome, false);
    check(created && chrome.menuBar != nullptr && chrome.toolbar != nullptr
        && chrome.statusBar != nullptr,
      "shell-chrome-created");
    check((GetWindowLongPtrW(host, GWL_STYLE) & WS_CLIPCHILDREN) != 0,
      "dark-parent-clips-children");
    check(GetMenuItemCount(chrome.menuBar) == 7, "menu-bar-has-7-menus");

    // Verify dynamic shortcut reading from KeyBindTable.
    const std::wstring initialLabel = menuItemString(chrome.menuBar, tf2::native::kMenuViewMinimap);
    check(initialLabel.find(L"\tM") != std::wstring::npos, "menu-shortcut-initial");
    const auto outlineBeforeRefresh = menuItemString(chrome.menuBar, tf2::native::kMenuViewOutline);
    keybinds.set("hud.overview", tf2::native::parseChord("Ctrl+K"));
    tf2::native::refreshUiShellMenuShortcuts(chrome.menuBar, &keybinds, nullptr);
    const std::wstring reboundLabel = menuItemString(chrome.menuBar, tf2::native::kMenuViewMinimap);
    check(reboundLabel.find(L"\tCtrl+K") != std::wstring::npos, "menu-shortcut-tracks-rebind");
    const auto outlineAfterRefresh = menuItemString(chrome.menuBar, tf2::native::kMenuViewOutline);
    check(outlineBeforeRefresh.find(L"\tQ") != std::wstring::npos
        && outlineAfterRefresh.find(L"\tQ") != std::wstring::npos, "menu-outline-default-q");
    const std::wstring shortcutHelp = tf2::native::uiText(tf2::native::UiTextId::HelpShortcutsBody);
    check(shortcutHelp.find(L"Shift+H：HUD") != std::wstring::npos
        && shortcutHelp.find(L"Q：透视") != std::wstring::npos, "shortcut-help-hud-and-outline");

    // Verify toolbar buttons & menu check sync & fullscreen hide.
    const LRESULT tbCount = SendMessageW(chrome.toolbar, TB_BUTTONCOUNT, 0, 0);
    check(tbCount >= 12, "toolbar-buttons-populated");

    const auto winPlan = tf2::native::planShellLayout(1280, 720, 1.0f, false, false);
    tf2::native::layoutUiShellChrome(host, chrome, winPlan);
    tf2::native::UiShellStatusFields fields;
    fields.hasDemo = true;
    fields.tick = 1234;
    fields.totalTicks = 5000;
    fields.playing = true;
    fields.speed = 1.0;
    fields.mapName = "cp_snakewater_final1";
    fields.fxEnabled = true;
    tf2::native::updateUiShellStatusBar(chrome, fields, 1280);
    wchar_t part0[128]{};
    SendMessageW(chrome.statusBar, SB_GETTEXTW, 0, reinterpret_cast<LPARAM>(part0));
    check(std::wstring(part0).find(L"1234 / 5000") != std::wstring::npos,
      "statusbar-part0-has-ticks");

    tf2::native::UiShellMenuChecks checks{};
    checks.fullscreen = true;
    checks.cosmetics = true;
    tf2::native::syncUiShellMenuChecks(chrome.menuBar, checks);
    const UINT fsState = GetMenuState(chrome.menuBar, tf2::native::kMenuViewFullscreen, MF_BYCOMMAND);
    check((fsState & MF_CHECKED) != 0, "menu-check-syncs-state");

    const auto fsPlan = tf2::native::planShellLayout(1280, 720, 1.0f, false, true);
    tf2::native::layoutUiShellChrome(host, chrome, fsPlan);
    check(GetMenu(host) == nullptr && IsWindowVisible(chrome.toolbar) == FALSE,
      "fullscreen-detaches-menu-and-hides-toolbar");

    tf2::native::layoutUiShellChrome(host, chrome, winPlan);
    check(GetMenu(host) == chrome.menuBar, "windowed-restores-menu");

    // S3: player panel ListView sorting, 4 columns, and entity lParam lookup.
    std::vector<tf2::native::OverviewPlayer> samplePlayers(3);
    samplePlayers[0].entity = 7;
    samplePlayers[0].team = 3;
    samplePlayers[0].cls = 5;
    samplePlayers[0].name = "BlueMed";
    samplePlayers[0].nameKnown = true;
    samplePlayers[0].health = 150;
    samplePlayers[0].healthKnown = true;
    samplePlayers[0].alive = true;

    samplePlayers[1].entity = 3;
    samplePlayers[1].team = 2;
    samplePlayers[1].cls = 1;
    samplePlayers[1].name = "RedScout";
    samplePlayers[1].nameKnown = true;
    samplePlayers[1].health = 125;
    samplePlayers[1].healthKnown = true;
    samplePlayers[1].alive = true;

    samplePlayers[2].entity = 9;
    samplePlayers[2].team = 0;  // spectator/unassigned ignored
    samplePlayers[2].cls = 1;

    const auto sortedRows = tf2::native::buildUiShellPlayerRows(samplePlayers);
    check(sortedRows.size() == 2 && sortedRows[0].entity == 3 && sortedRows[1].entity == 7,
      "player-panel-sorts-red-then-blu-and-filters");
    const bool updated = tf2::native::updateUiShellPlayerPanel(chrome, sortedRows, 7);
    const LRESULT rowCount = SendMessageW(chrome.playerPanel, LVM_GETITEMCOUNT, 0, 0);
    const auto row0Entity = tf2::native::uiShellPlayerPanelEntityAtRow(chrome, 0);
    const auto row1Entity = tf2::native::uiShellPlayerPanelEntityAtRow(chrome, 1);
    check(updated && chrome.playerPanel != nullptr && rowCount == 2
        && row0Entity == 3 && row1Entity == 7,
      "player-panel-listview-populated-and-entity-lparam");

    const auto panelPlan = tf2::native::planShellLayout(1280, 720, 1.0f, true, false);
    tf2::native::layoutUiShellChrome(host, chrome, panelPlan);
    const bool panelOpenStyle = (GetWindowLongPtrW(chrome.playerPanel, GWL_STYLE) & WS_VISIBLE) != 0;
    tf2::native::layoutUiShellChrome(host, chrome, winPlan);
    const bool panelClosedStyle = (GetWindowLongPtrW(chrome.playerPanel, GWL_STYLE) & WS_VISIBLE) != 0;
    check(panelOpenStyle && !panelClosedStyle, "player-panel-visible-when-open");

    // S4: timeline markers exact count parity (uber edges + kills + bookmarks) & pixel math.
    std::vector<tf2::native::DemoFxChargeEdge> edges(2);
    edges[0].tick = 1100;
    edges[0].ownerTeam = 2;
    edges[0].on = true;
    edges[1].tick = 1600;
    edges[1].ownerTeam = 3;
    edges[1].on = false;
    tf2::native::MatchTimelineReport report;
    report.serverToEntryOffset = 100;
    tf2::native::MatchTimelineKill k0;
    k0.playbackTick = 200;
    k0.attackerTeam = 2;
    tf2::native::MatchTimelineKill k1;
    k1.playbackTick = 900;
    k1.attackerTeam = 3;
    report.kills.push_back(k0);
    report.kills.push_back(k1);
    report.killCount = 2;
    tf2::native::CameraBookmarkStore bmStore;
    tf2::native::CameraPose bmPose;
    bmPose.valid = true;
    bmStore.save(1, "mid", bmPose, "first-person", 500, 90.0f);
    const auto markers = tf2::native::buildUiShellTimelineMarkers(
      edges, report.serverToEntryOffset, report, &bmStore, 2000);
    check(markers.uberCount == 2 && markers.killCount == 2 && markers.bookmarkCount == 1
        && markers.marks.size() == 5
        && markers.marks[0].playbackTick == 1000 && markers.marks[0].team == 2,
      "timeline-markers-exact-counts-and-offset");
    const int xMid = tf2::native::computeUiShellMarkerX(1000, 2000, 100, 500);
    const int xClamp = tf2::native::computeUiShellMarkerX(5000, 2000, 100, 500);
    check(xMid == 300 && xClamp == 500, "timeline-marker-x-clamp");
    HDC hostDc = GetDC(host);
    RECT ctrlRc{0, 0, 600, 32};
    RECT chanRc{10, 8, 590, 24};
    tf2::native::drawUiShellTimelineMarkers(hostDc, ctrlRc, chanRc, markers);
    if (hostDc) ReleaseDC(host, hostDc);

    // S5: fullscreen overlay idle fade, killfeed (max 5, 6s TTL), hit-test, and HUD hide.
    const float a0 = tf2::native::computeUiShellBarAlpha(0, false, false);
    const float a2000 = tf2::native::computeUiShellBarAlpha(2000, false, false);
    const float a2100 = tf2::native::computeUiShellBarAlpha(2100, false, false);
    const float a2200 = tf2::native::computeUiShellBarAlpha(2200, false, false);
    const float aPaused = tf2::native::computeUiShellBarAlpha(5000, true, false);
    const float aPinned = tf2::native::computeUiShellBarAlpha(5000, false, true);
    check(a0 > 0.99f && a2000 > 0.99f && a2100 > 0.45f && a2100 < 0.55f
        && a2200 < 0.001f && aPaused > 0.99f && aPinned > 0.99f,
      "fullscreen-bar-alpha-idle-fade");

    tf2::native::MatchTimelineReport kfReport;
    for (int ki = 0; ki < 7; ++ki) {
      tf2::native::MatchTimelineKill kk;
      kk.playbackTick = 500 + ki * 60;  // 500, 560, 620, 680, 740, 800, 860
      kk.attackerTeam = (ki % 2 == 0) ? 2 : 3;
      kk.attackerName = "Attacker";
      kk.victimName = "Victim";
      kk.weapon = "scattergun";
      kfReport.kills.push_back(kk);
    }
    const auto kfRows = tf2::native::buildUiShellKillfeedRows(kfReport, 900, 66.6667);
    check(kfRows.size() == 5 && kfRows[0].playbackTick == 860 && kfRows[4].playbackTick == 620,
      "fullscreen-killfeed-max5-newest-first");
    const auto kfExpired = tf2::native::buildUiShellKillfeedRows(kfReport, 1400, 66.6667);
    check(kfExpired.empty(), "fullscreen-killfeed-6s-ttl");

    const auto fsBar = tf2::native::layoutUiShellFullscreenBar(1920, 1080);
    const int midTrackX = fsBar.trackX + fsBar.trackW / 2;
    const int midTrackY = fsBar.trackY + fsBar.trackH / 2;
    const auto hitTrack = tf2::native::hitTestUiShellFullscreenBar(fsBar, midTrackX, midTrackY, 2000);
    bool allButtonsHit = fsBar.valid && fsBar.barH == 48 && fsBar.buttons.size() == 6;
    for (const auto& btn : fsBar.buttons) {
      const auto bh = tf2::native::hitTestUiShellFullscreenBar(
        fsBar, btn.x + btn.w / 2, btn.y + btn.h / 2, 2000);
      if (bh.kind != btn.kind) allButtonsHit = false;
    }
    const auto hitMiss = tf2::native::hitTestUiShellFullscreenBar(fsBar, 10, fsBar.barY - 20, 2000);
    check(allButtonsHit && hitTrack.kind == tf2::native::UiShellFullscreenHitKind::Track
        && hitTrack.scrubTick >= 995 && hitTrack.scrubTick <= 1005
        && hitMiss.kind == tf2::native::UiShellFullscreenHitKind::None,
      "fullscreen-bar-hit-test-buttons-and-track");

    tf2::native::UiShellFullscreenOverlayInput fsIn;
    fsIn.clientW = 1920;
    fsIn.clientH = 1080;
    fsIn.hudVisible = true;
    fsIn.broadcastActive = true;
    fsIn.playbackTick = 900;
    fsIn.totalPlaybackTicks = 2000;
    fsIn.playing = true;
    fsIn.speed = 1.0;
    fsIn.barIdleMs = 0;
    fsIn.redScoreKnown = true;
    fsIn.redScore = 3;
    fsIn.bluScoreKnown = true;
    fsIn.bluScore = 2;
    fsIn.timeline = &kfReport;
    fsIn.markers = &markers;
    const auto fsDrawVis = tf2::native::composeUiShellFullscreenOverlay(fsIn);
    fsIn.barIdleMs = 2500;
    const auto fsDrawFaded = tf2::native::composeUiShellFullscreenOverlay(fsIn);
    fsIn.hudVisible = false;
    const auto fsDrawHidden = tf2::native::composeUiShellFullscreenOverlay(fsIn);
    check(!fsDrawVis.shapes.empty() && fsDrawVis.killfeedCount == 5 && fsDrawVis.barAlpha > 0.99f
        && fsDrawFaded.barAlpha < 0.01f && fsDrawFaded.shapes.size() < fsDrawVis.shapes.size()
        && fsDrawHidden.shapes.empty(),
      "fullscreen-overlay-hud-toggle-and-fade");

    // S2b: dark chrome. The menu is owner drawn (MF_OWNERDRAW) and the toolbar
    // and status bar answer NM_CUSTOMDRAW; sample the real paint paths into a
    // DIB and assert the palette, so "the binary contains a dark RGB" cannot
    // pass without the messages actually drawing.
    {
      check(tf2::native::uiShellTeamColour(2) == tf2::native::kUiShellColourRed
          && tf2::native::uiShellTeamColour(3) == tf2::native::kUiShellColourBlue
          && tf2::native::uiShellTeamColour(0) == tf2::native::kUiShellColourTextMuted,
        "dark-team-colour-mapping");

      MENUITEMINFOW ownerdraw{};
      ownerdraw.cbSize = sizeof(ownerdraw);
      ownerdraw.fMask = MIIM_FTYPE | MIIM_DATA;
      const bool haveOwnerdraw = GetMenuItemInfoW(chrome.menuBar,
        tf2::native::kMenuViewMinimap, FALSE, &ownerdraw) != FALSE
        && (ownerdraw.fType & MF_OWNERDRAW) != 0u && ownerdraw.dwItemData != 0;
      check(haveOwnerdraw, "dark-menu-item-owner-draw");

      // The bar titles (File/Play/...) are ownerdraw popup items too; that is
      // the piece that removes the white system menu bar.
      MENUITEMINFOW barItem{};
      barItem.cbSize = sizeof(barItem);
      barItem.fMask = MIIM_FTYPE | MIIM_DATA | MIIM_SUBMENU;
      const bool haveBarOwnerdraw = GetMenuItemInfoW(chrome.menuBar, 0, TRUE, &barItem) != FALSE
        && (barItem.fType & MF_OWNERDRAW) != 0u && barItem.dwItemData != 0
        && barItem.hSubMenu != nullptr;
      check(haveBarOwnerdraw, "dark-menu-bar-owner-draw");

      MEASUREITEMSTRUCT measure{};
      measure.CtlType = ODT_MENU;
      measure.itemData = ownerdraw.dwItemData;
      const LRESULT measured = SendMessageW(host, WM_MEASUREITEM, 0,
        reinterpret_cast<LPARAM>(&measure));
      check(measured == TRUE && measure.itemHeight >= 10 && measure.itemWidth >= 40,
        "dark-menu-measure-item");

      SampleSurface surface;
      check(surface.create(), "dark-probe-dib-created");
      if (surface.dc) {
        DRAWITEMSTRUCT draw{};
        draw.CtlType = ODT_MENU;
        draw.itemID = tf2::native::kMenuViewMinimap;
        draw.itemData = ownerdraw.dwItemData;
        draw.hDC = surface.dc;
        draw.rcItem = RECT{0, 0, 220, 26};
        surface.clear();
        const LRESULT drawn = SendMessageW(host, WM_DRAWITEM, 0,
          reinterpret_cast<LPARAM>(&draw));
        check(drawn == TRUE
            && surface.pixelAt(2, 2) == tf2::native::kUiShellColourPanelMid
            && surface.hasInk(tf2::native::kUiShellColourPanelMid),
          "dark-menu-draw-background-and-text");

        draw.itemState = ODS_SELECTED;
        surface.clear();
        SendMessageW(host, WM_DRAWITEM, 0, reinterpret_cast<LPARAM>(&draw));
        check(surface.pixelAt(2, 2) == tf2::native::kUiShellColourHover,
          "dark-menu-draw-selected-layer");

        MEASUREITEMSTRUCT barMeasure{};
        barMeasure.CtlType = ODT_MENU;
        barMeasure.itemData = barItem.dwItemData;
        const LRESULT barMeasured = SendMessageW(host, WM_MEASUREITEM, 0,
          reinterpret_cast<LPARAM>(&barMeasure));
        DRAWITEMSTRUCT barDraw{};
        barDraw.CtlType = ODT_MENU;
        barDraw.itemData = barItem.dwItemData;
        barDraw.hDC = surface.dc;
        barDraw.rcItem = RECT{0, 0, 120, 24};
        surface.clear();
        const LRESULT barDrawn = SendMessageW(host, WM_DRAWITEM, 0,
          reinterpret_cast<LPARAM>(&barDraw));
        check(barMeasured == TRUE && barMeasure.itemHeight >= 10
            && barDrawn == TRUE
            && surface.pixelAt(2, 2) == tf2::native::kUiShellColourPanelMid
            && surface.hasInk(tf2::native::kUiShellColourPanelMid),
          "dark-menu-bar-draw-background-and-text");

        NMTBCUSTOMDRAW toolbar{};
        toolbar.nmcd.hdr.hwndFrom = chrome.toolbar;
        toolbar.nmcd.hdr.idFrom = static_cast<UINT_PTR>(tf2::native::kUiShellToolbar);
        toolbar.nmcd.hdr.code = NM_CUSTOMDRAW;
        toolbar.nmcd.hdc = surface.dc;
        toolbar.nmcd.rc = RECT{0, 0, 400, 36};
        toolbar.nmcd.dwDrawStage = CDDS_PREPAINT;
        surface.clear();
        const LRESULT tbPre = SendMessageW(host, WM_NOTIFY, 0,
          reinterpret_cast<LPARAM>(&toolbar));
        check(tbPre == CDRF_NOTIFYITEMDRAW
            && surface.pixelAt(1, 1) == tf2::native::kUiShellColourPanelDeep,
          "dark-toolbar-prepaint");

        toolbar.nmcd.dwDrawStage = CDDS_ITEMPREPAINT;
        toolbar.nmcd.dwItemSpec = static_cast<UINT_PTR>(tf2::native::kMenuFileOpen);
        toolbar.nmcd.rc = RECT{0, 0, 80, 36};
        surface.clear();
        const LRESULT tbItem = SendMessageW(host, WM_NOTIFY, 0,
          reinterpret_cast<LPARAM>(&toolbar));
        check(tbItem == CDRF_SKIPDEFAULT
            && surface.pixelAt(2, 2) == tf2::native::kUiShellColourPanelMid,
          "dark-toolbar-item-background");

        NMCUSTOMDRAW status{};
        status.hdr.hwndFrom = chrome.statusBar;
        status.hdr.idFrom = static_cast<UINT_PTR>(tf2::native::kUiShellStatusBar);
        status.hdr.code = NM_CUSTOMDRAW;
        status.hdc = surface.dc;
        status.rc = RECT{0, 0, 400, 22};
        status.dwDrawStage = CDDS_PREPAINT;
        surface.clear();
        const LRESULT sbPre = SendMessageW(host, WM_NOTIFY, 0,
          reinterpret_cast<LPARAM>(&status));
        check(sbPre == CDRF_NOTIFYITEMDRAW
            && surface.pixelAt(1, 1) == tf2::native::kUiShellColourPanelDeep,
          "dark-status-prepaint");

        status.dwDrawStage = CDDS_ITEMPREPAINT;
        status.dwItemSpec = 0;
        status.rc = RECT{0, 0, 140, 22};
        surface.clear();
        const LRESULT sbItem = SendMessageW(host, WM_NOTIFY, 0,
          reinterpret_cast<LPARAM>(&status));
        check(sbItem == CDRF_SKIPDEFAULT
            && surface.pixelAt(2, 6) == tf2::native::kUiShellColourPanelMid,
          "dark-status-item-background");
      }
      surface.destroy();
    }

    tf2::native::destroyUiShellChrome(host, chrome);
    DestroyWindow(host);
    UnregisterClassW(wc.lpszClassName, instance);
  }

  if (g_failures == 0) {
    std::printf("UI-SHELL-PROBE=PASS\n");
    return 0;
  }
  std::printf("UI-SHELL-PROBE=FAIL failures=%d\n", g_failures);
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
      native/src/ui_shell.cpp \
      native/src/ui_strings.cpp \
      native/src/native_ui.cpp \
      "$core_lib_win" \
      /link user32.lib gdi32.lib comctl32.lib > "$log" 2>&1
  )
}

echo "=== A: compile & run ui_shell_probe under /W4 /WX ==="
if [ ! -e "$CORE_LIB" ]; then
  echo "  note: building tf2_core first"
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
if [ "$probe_rc" -eq 0 ] && grep -qa '^UI-SHELL-PROBE=PASS' "$OUT/probe-run.log"; then
  say_ok "A ui_shell_probe PASS"
else
  say_fail "A ui_shell_probe failed (rc=$probe_rc)"
fi

echo "=== B: product --ui-shell bogus / off / on checks ==="
if [ "$SKIP_PRODUCT" = "1" ]; then
  say_ok "B product skipped by UISHELL_SKIP_PRODUCT=1"
else
  if [ ! -x "$PRODUCT" ]; then
    say_fail "B missing product exe: $PRODUCT"
  else
    run_product() {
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
        --capture-tick 64161 --playback-speed 8 \
        --capture-frame "$(cygpath -w "$bmp")" "$@" > "$log" 2>&1
      echo "$?" > "$OUT/$name.rc"
    }

    run_product bogus --ui-shell bogus
    bogus_rc=$(cat "$OUT/bogus.rc" 2>/dev/null || echo 1)
    if [ "$bogus_rc" -eq 13 ]; then
      say_ok "B --ui-shell bogus refused (rc=13)"
    else
      say_fail "B --ui-shell bogus was not refused (rc=$bogus_rc)"
    fi

    run_product default
    run_product on_plain --ui-shell on
    run_product off --ui-shell off
    run_product on --ui-shell on --ui-shell-select-player 0 --analysis-scan
    def_rc=$(cat "$OUT/default.rc" 2>/dev/null || echo 1)
    onp_rc=$(cat "$OUT/on_plain.rc" 2>/dev/null || echo 1)
    off_rc=$(cat "$OUT/off.rc" 2>/dev/null || echo 1)
    on_rc=$(cat "$OUT/on.rc" 2>/dev/null || echo 1)
    def_sha=$(sha_of "$OUT/default.bmp")
    onp_sha=$(sha_of "$OUT/on_plain.bmp")
    off_sha=$(sha_of "$OUT/off.bmp")
    on_sha=$(sha_of "$OUT/on.bmp")

    # Current renderer's --ui-shell off capture, reproduced before the Q label change.
    LEGACY_SHA="865332ea8931ef557ff4fdff618578e0a82aa93fd8d3cd6e1131d38702299856"
    if [ "$def_rc" -eq 0 ] && [ "$onp_rc" -eq 0 ] && [ "$off_rc" -eq 0 ] && [ "$on_rc" -eq 0 ] \
        && [ -n "$def_sha" ] && [ "$def_sha" = "$onp_sha" ] \
        && [ "$off_sha" = "$LEGACY_SHA" ] && [ "$def_sha" != "$off_sha" ]; then
      say_ok "B S6 default matches --ui-shell on ($def_sha), --ui-shell off matches legacy pin ($off_sha)"
    else
      say_fail "B S6 default/on/off mismatch (def=$def_sha onp=$onp_sha off=$off_sha legacy=$LEGACY_SHA rc=$def_rc/$onp_rc/$off_rc/$on_rc)"
    fi

    if grep -qa 'ui: shell active=1 toolbar=1 statusbar=1' "$OUT/default.trace" \
        && grep -qa 'ui: shell active=1 toolbar=1 statusbar=1' "$OUT/on.trace" \
        && ! grep -qa 'ui: shell active=1' "$OUT/off.trace"; then
      say_ok "B trace reports ui: shell active=1 by default & --ui-shell on, absent on --ui-shell off"
    else
      say_fail "B trace missing expected S6 ui: shell active=1 split"
    fi

    if grep -qa 'ui: shell player-panel rows=[1-9]' "$OUT/on.trace" \
        && grep -qa 'ui: shell player-panel select entity=[0-9]* source=player-panel ok=1' "$OUT/on.trace"; then
      say_ok "B S3 player-panel populated and NM_CLICK select queued follow target"
    else
      say_fail "B S3 player-panel roster or NM_CLICK follow missing in on.trace"
    fi

    tm_line=$(grep -a 'ui: shell timeline-markers ' "$OUT/on.trace" | tail -1 || true)
    tm_uber=$(echo "$tm_line" | sed -n 's/.*uber=\([0-9]*\).*/\1/p')
    tm_kills=$(echo "$tm_line" | sed -n 's/.*kills=\([0-9]*\).*/\1/p')
    c_uber=$(echo "$tm_line" | sed -n 's/.*censusUber=\([0-9]*\).*/\1/p')
    c_kills=$(echo "$tm_line" | sed -n 's/.*timelineKills=\([0-9]*\).*/\1/p')
    if [ -n "$tm_line" ] && [ "${tm_uber:-0}" = "${c_uber:-x}" ] \
        && [ "${tm_kills:-0}" = "${c_kills:-x}" ] && [ "${tm_kills:-0}" -ge 1 ]; then
      say_ok "B S4 timeline markers match scan counts (uber=$tm_uber kills=$tm_kills)"
    else
      say_fail "B S4 timeline markers count mismatch ($tm_line)"
    fi

    run_product_fullscreen() {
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
      env -u TF2_NATIVE_WINDOW_SIZE \
      TF2_NATIVE_TRACE="$(cygpath -m "$trace")" \
      "$PRODUCT" \
        --settings-file "$(cygpath -w "$ini")" \
        --ui-settings-file "$(cygpath -w "$ui_ini")" \
        --tf-root "$(cygpath -w "$TF")" \
        --demo "$(cygpath -w "$DEMO")" \
        --fullscreen on \
        --hidden-window --audio-disabled \
        --quality standard \
        --capture-tick 64161 --playback-speed 8 \
        --capture-frame "$(cygpath -w "$bmp")" "$@" > "$log" 2>&1
      echo "$?" > "$OUT/$name.rc"
    }

    run_product_fullscreen fs_off_hudoff --ui-shell off --hud-off
    run_product_fullscreen fs_on_hudoff --ui-shell on --hud-off
    run_product_fullscreen fs_off --ui-shell off
    run_product_fullscreen fs_on --ui-shell on
    fs_off_hudo_rc=$(cat "$OUT/fs_off_hudoff.rc" 2>/dev/null || echo 1)
    fs_on_hudo_rc=$(cat "$OUT/fs_on_hudoff.rc" 2>/dev/null || echo 1)
    fs_off_rc=$(cat "$OUT/fs_off.rc" 2>/dev/null || echo 1)
    fs_on_rc=$(cat "$OUT/fs_on.rc" 2>/dev/null || echo 1)
    if [ "$fs_off_hudo_rc" -eq 0 ] && [ "$fs_on_hudo_rc" -eq 0 ] \
        && [ -f "$OUT/fs_off_hudoff.bmp" ] && [ -f "$OUT/fs_on_hudoff.bmp" ] \
        && [ "$(sha_of "$OUT/fs_off_hudoff.bmp")" = "$(sha_of "$OUT/fs_on_hudoff.bmp")" ]; then
      say_ok "B S5 fullscreen --hud-off byte-identical between --ui-shell off and on"
    else
      say_fail "B S5 fullscreen --hud-off parity failed (rc=$fs_off_hudo_rc/$fs_on_hudo_rc)"
    fi
    fs_trace=$(grep -a 'ui: shell fullscreen-overlay active=1' "$OUT/fs_on.trace" | tail -1 || true)
    if [ "$fs_off_rc" -eq 0 ] && [ "$fs_on_rc" -eq 0 ] \
        && [ -n "$fs_trace" ] \
        && [ "$(sha_of "$OUT/fs_on.bmp")" != "$(sha_of "$OUT/fs_off.bmp")" ] \
        && [ "$(sha_of "$OUT/fs_on.bmp")" != "$(sha_of "$OUT/fs_on_hudoff.bmp")" ]; then
      say_ok "B S5 fullscreen overlay active ($fs_trace)"
    else
      say_fail "B S5 fullscreen overlay missing or unaltered ($fs_trace)"
    fi
  fi
fi

echo "=== C: mutations must go red ==="
SHELL_ORIG_SHA=$(sha_of "$UI_SHELL_CPP")
UI_ORIG_SHA=$(sha_of "$NATIVE_UI_CPP")
SHELL_BAK="$OUT/ui_shell.cpp.orig"
UI_BAK="$OUT/native_ui.cpp.orig"
cp "$UI_SHELL_CPP" "$SHELL_BAK"
cp "$NATIVE_UI_CPP" "$UI_BAK"

restore_sources() {
  [ -f "$SHELL_BAK" ] && cp "$SHELL_BAK" "$UI_SHELL_CPP"
  [ -f "$UI_BAK" ] && cp "$UI_BAK" "$NATIVE_UI_CPP"
}
trap 'restore_sources' EXIT

run_mutation() {
  local name="$1" target="$2" old="$3" new="$4"
  "$PY" -I - "$target" "$old" "$new" <<'PYMUT'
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
  "$PROBE_EXE" > "$OUT/mut-$name-run.log" 2>&1
  local rc=$?
  restore_sources
  if [ "$rc" -ne 0 ] && grep -qa '^UI-SHELL-PROBE=FAIL' "$OUT/mut-$name-run.log"; then
    say_ok "C mutation $name went red (rc=$rc)"
  else
    say_fail "C mutation $name did not go red (rc=$rc)"
  fi
}

run_mutation "m1-overlap-layout" "$NATIVE_UI_CPP" \
  "const int tlY = tbH + (remAfterSb - tlH);" \
  "const int tlY = sbY;"

run_mutation "m2-drop-menu" "$UI_SHELL_CPP" \
  "appendPopupItem(bar, helpMenu, UiTextId::MenuHelp);" \
  "(void)helpMenu;"

run_mutation "m3-stale-shortcut" "$UI_SHELL_CPP" \
  "actionShortcut(keybinds, secondaryKeybinds, binding.actionName, binding.staticShortcut)" \
  "((void)keybinds, (void)secondaryKeybinds, std::string(binding.staticShortcut ? binding.staticShortcut : \"\"))"

run_mutation "m4-broken-panel-entity" "$UI_SHELL_CPP" \
  "item.lParam = static_cast<LPARAM>(r.entity);" \
  "item.lParam = static_cast<LPARAM>(-1); (void)r.entity;"

run_mutation "m5-drop-timeline-kills" "$UI_SHELL_CPP" \
  "table.killCount = timeline.kills.size();" \
  "table.killCount = 0; (void)timeline;"

run_mutation "m6-drop-fullscreen-overlay" "$UI_SHELL_CPP" \
  "if (!input.hudVisible || input.clientW < 320 || input.clientH < 240) {" \
  "if (true) { (void)input;"

# S2b: the palette must be load-bearing. These two mutations change the drawn
# colour (not a data-only constant), so the probe's DIB samples / team mapping
# go red only when WM_DRAWITEM / NM_CUSTOMDRAW actually paint.
run_mutation "m7-dark-panel-colour" "$UI_SHELL_CPP" \
  "fillSolid(draw->hDC, draw->rcItem, selected ? kUiShellColourHover : kUiShellColourPanelMid);" \
  "fillSolid(draw->hDC, draw->rcItem, selected ? kUiShellColourHover : kUiShellColourPanelHigh);"

run_mutation "m8-team-colour-swap" "$UI_SHELL_CPP" \
  "if (team == 2) return kUiShellColourRed;" \
  "if (team == 2) return kUiShellColourBlue;"

restore_sources
if [ "$(sha_of "$UI_SHELL_CPP")" = "$SHELL_ORIG_SHA" ] \
    && [ "$(sha_of "$NATIVE_UI_CPP")" = "$UI_ORIG_SHA" ]; then
  say_ok "C sources restored byte-identically"
else
  say_fail "C source restore sha mismatch"
fi

if compile_probe "$OUT/restored-build.log" && "$PROBE_EXE" > "$OUT/restored-run.log" 2>&1 \
    && grep -qa '^UI-SHELL-PROBE=PASS' "$OUT/restored-run.log"; then
  say_ok "C restored probe PASS"
else
  say_fail "C restored probe failed"
fi

if [ "$fail" -eq 0 ]; then
  echo "UI-SHELL=PASS"
  exit 0
fi
echo "UI-SHELL=FAIL"
exit 1
