#include "ui_shell_layout.h"

#include <cmath>
#include <limits>

namespace tf2::native {
namespace {

int clampInt(int value, int low, int high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

bool usableDpi(float dpiScale) {
  return dpiScale > 0.0f && std::isfinite(dpiScale);
}

}  // namespace

int shellDipToPixels(int dip, float dpiScale) {
  if (dip <= 0) return 0;
  if (!usableDpi(dpiScale)) return 0;
  // Half up, in double so 1.25 * 27.5 does not land on 34.999999 the way a
  // single-precision multiply can. Same rule as native_ui.cpp scaleDimension.
  const double scaled = static_cast<double>(dip) * static_cast<double>(dpiScale) + 0.5;
  if (scaled >= static_cast<double>(std::numeric_limits<int>::max())) {
    return std::numeric_limits<int>::max();
  }
  return static_cast<int>(scaled);
}

bool shellRectsOverlap(const ShellRect& a, const ShellRect& b) {
  if (a.w <= 0 || a.h <= 0 || b.w <= 0 || b.h <= 0) return false;
  return a.x < b.x + b.w && b.x < a.x + a.w &&
         a.y < b.y + b.h && b.y < a.y + a.h;
}

bool shellRectContains(const ShellRect& outer, const ShellRect& inner) {
  if (inner.w < 0 || inner.h < 0) return false;
  return inner.x >= outer.x && inner.y >= outer.y &&
         inner.x + inner.w <= outer.x + outer.w &&
         inner.y + inner.h <= outer.y + outer.h;
}

bool shellRectContainsPoint(const ShellRect& rect, int x, int y) {
  if (rect.w <= 0 || rect.h <= 0) return false;
  return x >= rect.x && x < rect.x + rect.w &&
         y >= rect.y && y < rect.y + rect.h;
}

ShellPanelState planShellPanelState(ShellPanelState previous, int clientWidth, float dpiScale) {
  if (previous.userChosen) return previous;
  if (clientWidth <= 0 || !usableDpi(dpiScale)) return previous;
  const double logicalWidth = static_cast<double>(clientWidth) / static_cast<double>(dpiScale);
  ShellPanelState next;
  // "below 1280" is strict: exactly 1280 logical stays expanded.
  next.collapsed = logicalWidth < static_cast<double>(kShellAutoCollapseWidthDip);
  next.userChosen = false;
  return next;
}

ShellPanelState toggleShellPanel(ShellPanelState previous) {
  ShellPanelState next;
  next.collapsed = !previous.collapsed;
  next.userChosen = true;
  return next;
}

int shellPanelIniCollapsed(ShellPanelState state) {
  return state.collapsed ? 1 : 0;
}

int shellPanelIniUserChosen(ShellPanelState state) {
  return state.userChosen ? 1 : 0;
}

bool shellPanelStateFromIni(int collapsed, int userChosen, ShellPanelState* out) {
  if (out == nullptr) return false;
  if (collapsed != 0 && collapsed != 1) return false;
  if (userChosen != 0 && userChosen != 1) return false;
  out->collapsed = collapsed == 1;
  out->userChosen = userChosen == 1;
  return true;
}

ShellLayout planShellLayout(int clientWidth, int clientHeight, float dpiScale, ShellPanelState panel) {
  ShellLayout layout;
  layout.clientWidth = clientWidth;
  layout.clientHeight = clientHeight;
  layout.dpiScale = dpiScale;
  if (clientWidth <= 0 || clientHeight <= 0 || !usableDpi(dpiScale)) {
    // valid stays false; every rect stays zero. NativeUi's rule is "clamp, not
    // refuse", but a zero-sized client has nothing to clamp to.
    return layout;
  }

  const ShellPanelState resolved = planShellPanelState(panel, clientWidth, dpiScale);
  layout.panelCollapsed = resolved.collapsed;
  layout.valid = true;

  // Vertical bands, clamped so they can always be stacked without overlap: the
  // menu bar first, then the status bar from what is left, then the dock from
  // what is left of the middle band. A 40-pixel-tall window gets a 32-pixel
  // menu bar, an 8-pixel status bar and a zero-height dock rather than three
  // rects fighting over the same rows.
  const int menuH = clampInt(shellDipToPixels(kShellMenuBarDip, dpiScale), 0, clientHeight);
  const int statusH = clampInt(shellDipToPixels(kShellStatusBarDip, dpiScale), 0, clientHeight - menuH);
  const int bandTop = menuH;
  const int bandBottom = clientHeight - statusH;
  const int bandH = bandBottom - bandTop;
  const int dockH = clampInt(shellDipToPixels(kShellPlaybackDockDip, dpiScale), 0, bandH);
  const int dockTop = bandBottom - dockH;
  const int contentH = dockTop - bandTop;

  // Horizontal split of the band above the dock: panel on the right, picture
  // column takes the rest. A collapsed panel is zero width, not an absent rect,
  // so every consumer can read pictureColumn without a null check.
  const int panelW = resolved.collapsed
    ? 0
    : clampInt(shellDipToPixels(kShellRightPanelDip, dpiScale), 0, clientWidth);
  const int pictureW = clientWidth - panelW;

  layout.menuBar = ShellRect{0, 0, clientWidth, menuH};
  layout.statusBar = ShellRect{0, bandBottom, clientWidth, statusH};
  layout.playbackDock = ShellRect{0, dockTop, clientWidth, dockH};
  layout.rightPanel = ShellRect{clientWidth - panelW, bandTop, panelW, contentH};
  layout.pictureColumn = ShellRect{0, bandTop, pictureW, contentH};

  if (pictureW > 0 && contentH > 0) {
    // 16:9 inscribed in the column: the column's width limits the picture when
    // it is wider than 16:9, otherwise the height does. Rounding half up keeps
    // the picture within one pixel of exact 16:9 (the task sheet's +/-1 px).
    long long picW = pictureW;
    long long picH =
      (static_cast<long long>(pictureW) * kShellPictureAspectHeight + kShellPictureAspectWidth / 2) /
      kShellPictureAspectWidth;
    if (picH > contentH) {
      picH = contentH;
      picW =
        (static_cast<long long>(contentH) * kShellPictureAspectWidth + kShellPictureAspectHeight / 2) /
        kShellPictureAspectHeight;
      // Rounding up can only reach the column width here, but clamp so a
      // future change to the aspect constants cannot push the viewport outside
      // pictureColumn.
      if (picW > pictureW) {
        picW = pictureW;
        picH =
          (static_cast<long long>(pictureW) * kShellPictureAspectHeight + kShellPictureAspectWidth / 2) /
          kShellPictureAspectWidth;
      }
    }
    const int centeredX =
      layout.pictureColumn.x + (pictureW - static_cast<int>(picW)) / 2;
    const int centeredY =
      layout.pictureColumn.y + (contentH - static_cast<int>(picH)) / 2;
    layout.viewport = ShellRect{centeredX, centeredY, static_cast<int>(picW), static_cast<int>(picH)};
  }

  return layout;
}

ShellRegion shellRegionAt(const ShellLayout& layout, int x, int y) {
  if (!layout.valid) return ShellRegion::None;
  if (x < 0 || y < 0 || x >= layout.clientWidth || y >= layout.clientHeight) {
    return ShellRegion::None;
  }
  if (shellRectContainsPoint(layout.menuBar, x, y)) return ShellRegion::MenuBar;
  if (shellRectContainsPoint(layout.statusBar, x, y)) return ShellRegion::StatusBar;
  if (shellRectContainsPoint(layout.playbackDock, x, y)) return ShellRegion::PlaybackDock;
  if (shellRectContainsPoint(layout.rightPanel, x, y)) return ShellRegion::RightPanel;
  if (shellRectContainsPoint(layout.viewport, x, y)) return ShellRegion::Picture;
  if (shellRectContainsPoint(layout.pictureColumn, x, y)) return ShellRegion::Letterbox;
  return ShellRegion::None;
}

const char* shellRegionName(ShellRegion region) {
  switch (region) {
    case ShellRegion::None: return "none";
    case ShellRegion::MenuBar: return "menu-bar";
    case ShellRegion::RightPanel: return "right-panel";
    case ShellRegion::PlaybackDock: return "playback-dock";
    case ShellRegion::StatusBar: return "status-bar";
    case ShellRegion::Picture: return "picture";
    case ShellRegion::Letterbox: return "letterbox";
  }
  return "none";
}

}  // namespace tf2::native
