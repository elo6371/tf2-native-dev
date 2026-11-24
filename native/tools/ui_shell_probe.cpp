// UI-02 (2026-11-24): the probe for the Direct2D shell layout.
//
// WHAT THIS PROVES
//   planShellLayout puts the menu bar, the picture column, the right panel,
//   the playback dock and the status bar on one client without overlap, keeps
//   all of them inside it, keeps the 16:9 picture within one pixel of exact
//   16:9, and applies the section 5.1 panel rule (auto-collapse below 1280
//   logical width, the user's choice wins afterwards, the state decodes from
//   ui.ini). The translation unit under test is src/ui_shell_layout.cpp -- the
//   same one the product will link (the T69 / minimap_probe arrangement), so a
//   green run is a statement about the arithmetic, not about a copy of it.
//
// WHAT THIS DOES NOT PROVE
//   No window, no DPI awareness declaration, no Direct2D, no pixel. UI-01 draws
//   the shell, UI-03 scissors the world into the viewport, UI-15 measures the
//   picture; this probe only measures the numbers they consume. It also does
//   not read or write ui.ini: the interface is exercised (encoding and key
//   names), the file itself is UI-13's.
//
// The six window sizes x four DPI scales are the task sheet's acceptance
// matrix; the other sections are the controls that keep the matrix honest --
// a no-overlap check that cannot fail on a constructed overlap is worthless,
// so the measuring helpers are tested first, and the 1280 boundary is measured
// on both sides plus at two DPI scales.

#include "ui_shell_layout.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

namespace {

using tf2::native::ShellLayout;
using tf2::native::ShellPanelState;
using tf2::native::ShellRect;
using tf2::native::ShellRegion;

int g_checks = 0;
int g_failures = 0;

void check(bool condition, const std::string& label, const std::string& detail = std::string()) {
  ++g_checks;
  if (condition) {
    std::printf("ok %s%s%s\n", label.c_str(), detail.empty() ? "" : " ", detail.c_str());
    return;
  }
  ++g_failures;
  std::printf("FAIL %s%s%s\n", label.c_str(), detail.empty() ? "" : " ", detail.c_str());
}

std::string rectText(const ShellRect& rect) {
  char buffer[80];
  std::snprintf(buffer, sizeof(buffer), "(%d,%d %dx%d)", rect.x, rect.y, rect.w, rect.h);
  return std::string(buffer);
}

bool sameRect(const ShellRect& a, const ShellRect& b) {
  return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

// The probe's OWN overlap formula. The matrix must not be graded by the
// function it is grading, so this is a second implementation of the same
// half-open rule; the two are compared on constructed cases before the matrix
// runs.
bool overlaps(const ShellRect& a, const ShellRect& b) {
  if (a.w <= 0 || a.h <= 0 || b.w <= 0 || b.h <= 0) return false;
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

bool inside(const ShellRect& outer, const ShellRect& inner) {
  if (inner.w < 0 || inner.h < 0) return false;
  return inner.x >= outer.x && inner.y >= outer.y &&
         inner.x + inner.w <= outer.x + outer.w &&
         inner.y + inner.h <= outer.y + outer.h;
}

bool aspectOk(const ShellRect& viewport) {
  if (viewport.w <= 0 || viewport.h <= 0) return true;
  const double byWidth = static_cast<double>(viewport.w) *
    static_cast<double>(tf2::native::kShellPictureAspectHeight) /
    static_cast<double>(tf2::native::kShellPictureAspectWidth);
  const double byHeight = static_cast<double>(viewport.h) *
    static_cast<double>(tf2::native::kShellPictureAspectWidth) /
    static_cast<double>(tf2::native::kShellPictureAspectHeight);
  // The task sheet's "+/- 1 px": never more than a pixel away from 16:9 on
  // either axis.
  return std::fabs(static_cast<double>(viewport.h) - byWidth) <= 1.0 &&
         std::fabs(static_cast<double>(viewport.w) - byHeight) <= 1.0;
}

struct NamedRect {
  const char* name;
  ShellRect rect;
};

void bands(const ShellLayout& layout, NamedRect (&storage)[5]) {
  storage[0] = NamedRect{"menu-bar", layout.menuBar};
  storage[1] = NamedRect{"status-bar", layout.statusBar};
  storage[2] = NamedRect{"playback-dock", layout.playbackDock};
  storage[3] = NamedRect{"right-panel", layout.rightPanel};
  storage[4] = NamedRect{"picture-column", layout.pictureColumn};
}

void checkRectsInsideClient(const ShellLayout& layout, const std::string& tag) {
  const ShellRect client{0, 0, layout.clientWidth, layout.clientHeight};
  NamedRect named[5];
  bands(layout, named);
  std::string offending;
  for (int index = 0; index < 5; ++index) {
    if (!inside(client, named[index].rect)) {
      offending = std::string(named[index].name) + "=" + rectText(named[index].rect);
      break;
    }
  }
  if (offending.empty() && !inside(client, layout.viewport)) {
    offending = std::string("viewport=") + rectText(layout.viewport);
  }
  check(offending.empty(), "every rect inside the client",
        offending.empty() ? tag : tag + " outside: " + offending);
}

void checkNoOverlap(const ShellLayout& layout, const std::string& tag) {
  NamedRect named[5];
  bands(layout, named);
  std::string offending;
  for (int a = 0; a < 5 && offending.empty(); ++a) {
    for (int b = a + 1; b < 5 && offending.empty(); ++b) {
      if (overlaps(named[a].rect, named[b].rect)) {
        offending = std::string(named[a].name) + "=" + rectText(named[a].rect) +
          " vs " + named[b].name + "=" + rectText(named[b].rect);
      }
    }
  }
  // picture-column does not count here: the viewport is INSIDE it by design,
  // so the two are nested, not overlapping. Every other band must be disjoint
  // from the picture, or the world would draw over it.
  for (int index = 0; index < 4 && offending.empty(); ++index) {
    if (overlaps(named[index].rect, layout.viewport)) {
      offending = std::string(named[index].name) + " vs viewport=" + rectText(layout.viewport);
    }
  }
  check(offending.empty(), "no two rects overlap",
        offending.empty() ? tag : tag + " " + offending);
}

void checkTilesClient(const ShellLayout& layout, const std::string& tag) {
  NamedRect named[5];
  bands(layout, named);
  long long covered = 0;
  for (int index = 0; index < 5; ++index) {
    covered += static_cast<long long>(named[index].rect.w) * named[index].rect.h;
  }
  const long long client = static_cast<long long>(layout.clientWidth) * layout.clientHeight;
  char buffer[96];
  std::snprintf(buffer, sizeof(buffer), "covered=%lld client=%lld", covered, client);
  check(covered == client, "bands tile the client", tag + " " + buffer);
}

void checkViewport(const ShellLayout& layout, const std::string& tag) {
  check(inside(layout.pictureColumn, layout.viewport) && aspectOk(layout.viewport),
        "viewport is inside the picture column and within 1 px of 16:9",
        tag + " " + rectText(layout.viewport) + " column=" + rectText(layout.pictureColumn));
}

void printShell(const ShellLayout& layout, const std::string& tag) {
  std::printf("shell %s menu=%s status=%s dock=%s panel=%s column=%s viewport=%s\n",
              tag.c_str(), rectText(layout.menuBar).c_str(), rectText(layout.statusBar).c_str(),
              rectText(layout.playbackDock).c_str(), rectText(layout.rightPanel).c_str(),
              rectText(layout.pictureColumn).c_str(), rectText(layout.viewport).c_str());
}

}  // namespace

int main() {
  using namespace tf2::native;

  // -------------------------------------------------------------------------
  // 0. The measuring tools themselves, on constructed cases.
  // -------------------------------------------------------------------------
  const ShellRect unitA{0, 0, 10, 10};
  const ShellRect unitB{5, 5, 10, 10};
  const ShellRect edgeNeighbour{10, 0, 10, 10};
  const ShellRect emptyRect{5, 5, 0, 0};

  check(overlaps(unitA, unitB), "probe overlap check detects a real overlap", "a=0,0,10x10 b=5,5,10x10");
  check(!overlaps(unitA, edgeNeighbour), "probe overlap check allows edge sharing", "a=0,0,10x10 b=10,0,10x10");
  check(!overlaps(unitA, emptyRect), "probe overlap check ignores an empty rect", "a=0,0,10x10 b=5,5,0x0");
  check(shellRectsOverlap(unitA, unitB) && !shellRectsOverlap(unitA, edgeNeighbour) &&
          !shellRectsOverlap(unitA, emptyRect),
        "module overlap helper agrees on all three", "control");
  check(inside(unitA, ShellRect{0, 0, 10, 10}) && inside(unitA, ShellRect{10, 10, 0, 0}) &&
          !inside(unitA, ShellRect{9, 9, 2, 1}) && !inside(unitA, ShellRect{-1, 0, 5, 5}),
        "probe containment accepts the edge and rejects one pixel past", "a=0,0,10x10");
  check(shellRectContains(unitA, ShellRect{0, 0, 10, 10}) &&
          shellRectContains(unitA, ShellRect{10, 10, 0, 0}) &&
          !shellRectContains(unitA, ShellRect{9, 9, 2, 1}),
        "module containment helper agrees", "control");
  check(shellRectContainsPoint(unitA, 0, 0) && shellRectContainsPoint(unitA, 9, 9) &&
          !shellRectContainsPoint(unitA, 10, 5) && !shellRectContainsPoint(unitA, 5, 10) &&
          !shellRectContainsPoint(emptyRect, 5, 5),
        "point test is half-open on the far edge and empty-safe", "a=0,0,10x10");

  check(shellDipToPixels(kShellStatusBarDip, 1.25f) == 28 &&
          shellDipToPixels(kShellMenuBarDip, 1.5f) == 48 &&
          shellDipToPixels(kShellPlaybackDockDip, 1.0f) == 84 &&
          shellDipToPixels(kShellRightPanelDip, 1.25f) == 325,
        "the four DIP sizes scale and round", "22*1.25=27.5 -> 28, 32*1.5=48, 84*1=84, 260*1.25=325");
  check(shellDipToPixels(27, 1.25f) == 34 && shellDipToPixels(26, 1.25f) == 33,
        "half-up rounding lands on .5 upward", "27*1.25=33.75 -> 34, 26*1.25=32.5 -> 33");
  check(shellDipToPixels(32, 0.0f) == 0 && shellDipToPixels(-5, 1.0f) == 0 &&
          shellDipToPixels(32, std::numeric_limits<float>::quiet_NaN()) == 0,
        "unusable scale or DIP gives zero", "control");

  // -------------------------------------------------------------------------
  // 1. The acceptance matrix: 6 window sizes x 4 DPI scales.
  // -------------------------------------------------------------------------
  struct WindowCase { int width; int height; };
  const WindowCase windows[] = {
    {1024, 768}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160},
  };
  const float scales[] = {1.0f, 1.25f, 1.5f, 2.0f};

  std::printf("matrix: %d window sizes x %d DPI scales\n",
              static_cast<int>(sizeof(windows) / sizeof(windows[0])),
              static_cast<int>(sizeof(scales) / sizeof(scales[0])));
  for (const WindowCase& window : windows) {
    for (const float scale : scales) {
      char tagBuffer[64];
      std::snprintf(tagBuffer, sizeof(tagBuffer), "size=%dx%d dpi=%.2f",
                    window.width, window.height, static_cast<double>(scale));
      const std::string tag(tagBuffer);

      const ShellLayout layout = planShellLayout(window.width, window.height, scale, ShellPanelState{});

      const int expectMenu = shellDipToPixels(kShellMenuBarDip, scale);
      const int expectStatus = shellDipToPixels(kShellStatusBarDip, scale);
      const int expectDock = shellDipToPixels(kShellPlaybackDockDip, scale);
      const int expectPanel = shellDipToPixels(kShellRightPanelDip, scale);
      const double logicalWidth = static_cast<double>(window.width) / static_cast<double>(scale);
      const bool expectCollapsed = logicalWidth < static_cast<double>(kShellAutoCollapseWidthDip);
      const int panelWidth = expectCollapsed ? 0 : expectPanel;

      check(layout.valid, "layout is valid", tag);
      check(layout.panelCollapsed == expectCollapsed &&
              sameRect(layout.menuBar, ShellRect{0, 0, window.width, expectMenu}) &&
              sameRect(layout.statusBar, ShellRect{0, window.height - expectStatus, window.width, expectStatus}) &&
              sameRect(layout.playbackDock,
                       ShellRect{0, window.height - expectStatus - expectDock, window.width, expectDock}) &&
              sameRect(layout.rightPanel, ShellRect{window.width - panelWidth, expectMenu,
                                                    panelWidth, window.height - expectMenu - expectStatus - expectDock}) &&
              sameRect(layout.pictureColumn, ShellRect{0, expectMenu, window.width - panelWidth,
                                                       window.height - expectMenu - expectStatus - expectDock}),
            "bands have the expected DIP sizes and share edges", tag);
      checkRectsInsideClient(layout, tag);
      checkNoOverlap(layout, tag);
      checkTilesClient(layout, tag);
      checkViewport(layout, tag);
      printShell(layout, tag);
    }
  }

  // -------------------------------------------------------------------------
  // 2. Section 5.1 panel rule, on both sides of the threshold.
  // -------------------------------------------------------------------------
  const ShellPanelState fresh;
  check(!planShellPanelState(fresh, 1600, 1.0f).collapsed,
        "default panel is expanded on a wide window", "width=1600 dpi=1.00 logical=1600");
  check(planShellPanelState(fresh, 1024, 1.0f).collapsed,
        "panel auto-collapses on a narrow window", "width=1024 dpi=1.00 logical=1024");
  check(!planShellPanelState(fresh, 1280, 1.0f).collapsed,
        "exactly 1280 logical stays expanded", "width=1280 dpi=1.00");
  check(planShellPanelState(fresh, 1279, 1.0f).collapsed,
        "1279 logical auto-collapses", "width=1279 dpi=1.00");
  check(!planShellPanelState(fresh, 1920, 1.5f).collapsed,
        "the threshold is logical, not physical", "width=1920 dpi=1.50 logical=1280");
  check(planShellPanelState(fresh, 1919, 1.5f).collapsed,
        "one logical pixel below the threshold collapses", "width=1919 dpi=1.50 logical=1279.33");

  const ShellPanelState collapsedByAuto = planShellPanelState(fresh, 1024, 1.0f);
  check(!planShellPanelState(collapsedByAuto, 1600, 1.0f).collapsed,
        "auto-collapse is not a one-way latch", "grew to 1600 without a user choice");

  const ShellPanelState chosenCollapsed = toggleShellPanel(planShellPanelState(fresh, 1600, 1.0f));
  check(chosenCollapsed.collapsed && chosenCollapsed.userChosen,
        "Tab flips the panel and latches the user choice", "1600 expanded -> collapsed");
  check(planShellPanelState(chosenCollapsed, 1024, 1.0f).collapsed &&
          planShellPanelState(chosenCollapsed, 3840, 1.0f).collapsed,
        "a user collapse survives narrow and wide windows", "1024 and 3840 stay collapsed");

  const ShellPanelState chosenExpanded = toggleShellPanel(chosenCollapsed);
  check(!chosenExpanded.collapsed && chosenExpanded.userChosen,
        "a second Tab re-expands and keeps the user choice", "latched expanded");
  check(!planShellPanelState(chosenExpanded, 1024, 1.0f).collapsed &&
          !planShellPanelState(chosenExpanded, 800, 1.0f).collapsed,
        "a user expansion beats auto-collapse", "1024 and 800 stay expanded");

  const ShellPanelState untouched = planShellPanelState(chosenExpanded, 0, 1.0f);
  check(untouched.collapsed == chosenExpanded.collapsed &&
          untouched.userChosen == chosenExpanded.userChosen &&
          !planShellPanelState(fresh, 0, 1.0f).collapsed &&
          !planShellPanelState(fresh, 800, std::numeric_limits<float>::quiet_NaN()).collapsed,
        "an unusable width or DPI leaves the panel state alone", "control: 0 px and NaN dpi");

  // planShellLayout applies the rule itself, so a caller cannot bypass it with
  // a stale auto-collapsed state.
  check(!planShellLayout(1920, 1080, 1.0f, collapsedByAuto).panelCollapsed,
        "planShellLayout re-applies the auto rule to a stale state", "1920x1080 dpi=1.00 arg=collapsed");
  const ShellLayout latched = planShellLayout(1920, 1080, 1.0f, chosenCollapsed);
  check(latched.panelCollapsed && latched.rightPanel.w == 0 && latched.pictureColumn.w == 1920,
        "planShellLayout keeps a latched user collapse on a wide window", "1920x1080 dpi=1.00");

  // -------------------------------------------------------------------------
  // 3. ui.ini encoding (the file itself is UI-13's).
  // -------------------------------------------------------------------------
  const ShellPanelState iniCases[] = {
    ShellPanelState{false, false}, ShellPanelState{true, false},
    ShellPanelState{false, true}, ShellPanelState{true, true},
  };
  for (const ShellPanelState& state : iniCases) {
    ShellPanelState decoded;
    const bool ok = shellPanelStateFromIni(shellPanelIniCollapsed(state), shellPanelIniUserChosen(state), &decoded);
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "collapsed=%d userChosen=%d ini=%d/%d",
                  state.collapsed ? 1 : 0, state.userChosen ? 1 : 0,
                  shellPanelIniCollapsed(state), shellPanelIniUserChosen(state));
    check(ok && decoded.collapsed == state.collapsed && decoded.userChosen == state.userChosen,
          "panel state round-trips through its ini encoding", buffer);
  }
  ShellPanelState rejected{false, false};
  check(!shellPanelStateFromIni(2, 0, &rejected) && !rejected.collapsed && !rejected.userChosen,
        "ini decode rejects a value that is not 0/1", "collapsed=2");
  check(!shellPanelStateFromIni(0, -1, &rejected) && !shellPanelStateFromIni(0, 0, nullptr),
        "ini decode rejects a bad userChosen or a null out", "userChosen=-1, out=null");
  check(kShellIniSection[0] == L'u' && kShellIniPanelCollapsedKey[0] == L's' &&
          kShellIniPanelUserChosenKey[0] == L's',
        "ini key names exist and are English", "section=ui");

  // -------------------------------------------------------------------------
  // 4. Degenerate clients: clamp, do not refuse.
  // -------------------------------------------------------------------------
  const ShellLayout zero = planShellLayout(0, 0, 1.0f, fresh);
  check(!zero.valid && zero.menuBar.w == 0 && zero.statusBar.w == 0 &&
          zero.playbackDock.w == 0 && zero.rightPanel.w == 0 &&
          zero.pictureColumn.w == 0 && zero.viewport.w == 0,
        "a zero-sized client is the only refusal", "0x0 dpi=1.00");
  check(!planShellLayout(-800, 600, 1.0f, fresh).valid &&
          !planShellLayout(800, -600, 1.0f, fresh).valid &&
          !planShellLayout(800, 600, 0.0f, fresh).valid &&
          !planShellLayout(800, 600, std::numeric_limits<float>::quiet_NaN(), fresh).valid &&
          !planShellLayout(800, 600, std::numeric_limits<float>::infinity(), fresh).valid,
        "negative clients and unusable DPI are refused", "control: each refusal tested");
  check(planShellLayout(800, 600, 1.0f, fresh).valid,
        "the same call with usable readings is accepted", "control: 800x600 dpi=1.00");

  const ShellLayout tiny = planShellLayout(1, 1, 1.0f, fresh);
  check(tiny.valid && tiny.menuBar.h == 1 && tiny.statusBar.h == 0 && tiny.playbackDock.h == 0 &&
          tiny.pictureColumn.h == 0 && tiny.viewport.w == 0,
        "a 1x1 client still lays out", "clamped, not refused");
  checkRectsInsideClient(tiny, "size=1x1 dpi=1.00");
  checkNoOverlap(tiny, "size=1x1 dpi=1.00");
  checkTilesClient(tiny, "size=1x1 dpi=1.00");

  const ShellLayout shortWindow = planShellLayout(40, 40, 1.0f, fresh);
  check(shortWindow.valid && shortWindow.menuBar.h == 32 && shortWindow.statusBar.h == 8 &&
          shortWindow.playbackDock.h == 0 && shortWindow.pictureColumn.h == 0,
        "a window shorter than the four bands hands the rows out in order", "40x40 dpi=1.00");
  checkRectsInsideClient(shortWindow, "size=40x40 dpi=1.00");
  checkNoOverlap(shortWindow, "size=40x40 dpi=1.00");
  checkTilesClient(shortWindow, "size=40x40 dpi=1.00");

  const ShellLayout small = planShellLayout(200, 150, 1.0f, fresh);
  check(small.valid && small.panelCollapsed && small.menuBar.h == 32 && small.statusBar.h == 22 &&
          small.playbackDock.h == 84 && small.pictureColumn.h == 12 && small.rightPanel.w == 0 &&
          small.viewport.w == 21 && small.viewport.h == 12,
        "a 200x150 window still lays out", "clamped, not refused");
  checkRectsInsideClient(small, "size=200x150 dpi=1.00");
  checkNoOverlap(small, "size=200x150 dpi=1.00");
  checkTilesClient(small, "size=200x150 dpi=1.00");
  checkViewport(small, "size=200x150 dpi=1.00");
  printShell(small, "size=200x150 dpi=1.00");

  // A user-expanded panel wider than the client clamps to the client: the
  // picture column shrinks to zero instead of the panel overflowing.
  const ShellPanelState forcedPanel = toggleShellPanel(toggleShellPanel(fresh));
  const ShellLayout panelTooWide = planShellLayout(200, 150, 1.0f, forcedPanel);
  check(panelTooWide.valid && !panelTooWide.panelCollapsed &&
          panelTooWide.rightPanel.w == 200 && panelTooWide.pictureColumn.w == 0 &&
          panelTooWide.viewport.w == 0 && panelTooWide.rightPanel.h == 12,
        "an expanded panel wider than the client clamps to the client", "200x150 dpi=1.00");
  checkRectsInsideClient(panelTooWide, "size=200x150 dpi=1.00 panel=expanded");
  checkNoOverlap(panelTooWide, "size=200x150 dpi=1.00 panel=expanded");
  checkTilesClient(panelTooWide, "size=200x150 dpi=1.00 panel=expanded");

  // -------------------------------------------------------------------------
  // 5. Hit routing, measured against the plan the matrix just validated.
  // -------------------------------------------------------------------------
  const ShellLayout wide = planShellLayout(1920, 1080, 1.0f, fresh);
  check(wide.valid && !wide.panelCollapsed, "1920x1080 dpi=1.00 is an expanded shell", "control");
  const int dockProbeY = wide.playbackDock.y + 2;
  const int statusProbeY = wide.statusBar.y + 2;
  const int panelProbeX = wide.rightPanel.x + 2;
  const int viewportCenterX = wide.viewport.x + wide.viewport.w / 2;
  const int viewportCenterY = wide.viewport.y + wide.viewport.h / 2;

  check(shellRegionAt(wide, 10, 10) == ShellRegion::MenuBar, "a point in the menu bar routes to the menu bar", "(10,10)");
  check(shellRegionAt(wide, 10, statusProbeY) == ShellRegion::StatusBar, "a point in the status bar routes to the status bar",
        "(10," + std::to_string(statusProbeY) + ")");
  check(shellRegionAt(wide, 10, dockProbeY) == ShellRegion::PlaybackDock, "a point in the dock routes to the dock",
        "(10," + std::to_string(dockProbeY) + ")");
  check(shellRegionAt(wide, panelProbeX, 40) == ShellRegion::RightPanel, "a point in the panel routes to the panel",
        "(" + std::to_string(panelProbeX) + ",40)");
  check(shellRegionAt(wide, viewportCenterX, viewportCenterY) == ShellRegion::Picture,
        "the centre of the viewport routes to the picture",
        "(" + std::to_string(viewportCenterX) + "," + std::to_string(viewportCenterY) + ")");
  check(wide.viewport.y > wide.pictureColumn.y, "this case has a letterbox bar to hit", "viewport inset vertically");
  check(shellRegionAt(wide, viewportCenterX, wide.pictureColumn.y) == ShellRegion::Letterbox,
        "a point in the top letterbox bar routes to the letterbox",
        "(" + std::to_string(viewportCenterX) + "," + std::to_string(wide.pictureColumn.y) + ")");
  check(shellRegionAt(wide, 0, viewportCenterY) == ShellRegion::Picture &&
          shellRegionAt(wide, wide.viewport.x + wide.viewport.w - 1, viewportCenterY) == ShellRegion::Picture,
        "the viewport's own left and right pixels are picture, not letterbox", "half-open edges");
  check(shellRegionAt(wide, -1, 0) == ShellRegion::None && shellRegionAt(wide, 1920, 0) == ShellRegion::None &&
          shellRegionAt(wide, 0, 1080) == ShellRegion::None,
        "a point outside the client routes nowhere", "(-1,0) (1920,0) (0,1080)");
  check(shellRegionAt(zero, 0, 0) == ShellRegion::None, "an invalid plan routes nowhere", "control: 0x0 plan");

  const ShellLayout wideCollapsed = planShellLayout(1920, 1080, 1.0f, chosenCollapsed);
  check(wideCollapsed.panelCollapsed && shellRegionAt(wideCollapsed, 1900, 40) != ShellRegion::RightPanel,
        "a collapsed panel leaves no right-panel region", "the old panel area is picture");
  check(shellRegionAt(wideCollapsed, 5, 40) == ShellRegion::Letterbox,
        "the collapsed shell keeps its letterbox bar", "viewport centred in the full width");

  check(std::string(shellRegionName(ShellRegion::MenuBar)) == "menu-bar" &&
          std::string(shellRegionName(ShellRegion::Picture)) == "picture" &&
          std::string(shellRegionName(ShellRegion::Letterbox)) == "letterbox" &&
          std::string(shellRegionName(ShellRegion::None)) == "none",
        "region names are the English trace spellings", "control");

  // -------------------------------------------------------------------------
  std::printf("checks=%d failures=%d\n", g_checks, g_failures);
  std::printf("ui_shell_layout: %s\n", g_failures == 0 ? "ok" : "FAIL");
  return g_failures == 0 ? 0 : 1;
}
