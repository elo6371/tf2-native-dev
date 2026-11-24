#pragma once

// UI-02 (2026-11-24): the Direct2D shell's geometry, as pure functions.
//
// WHY THIS FILE EXISTS
//   Four later tasks read the same four rectangles:
//     UI-03 draws the world and the HUD into the viewport only,
//     UI-04 routes a mouse position to a region,
//     UI-07 puts the transport into the playback dock,
//     UI-15 gates the shell against a capture.
//   If each of them recomputed the rects, they would disagree, and the
//   disagreement would be visible only as a click landing in the letterbox or
//   the picture bleeding under the right panel -- at one DPI, in one window
//   size, in one capture. So the numbers come from one place: this module takes
//   the readings a window already has (client size, DPI scale, panel state) and
//   returns rects. Nothing here opens a window, reads ui.ini, or touches D2D;
//   tools/ui_shell_probe.cpp compiles THIS translation unit (the T69 /
//   minimap_probe arrangement), so a green probe is a statement about the
//   arithmetic the product will link, not about a copy of it.
//
// SIZES, AND WHY THEY ARE DIP
//   The UI-SHELL-D2D-TASKS sheet (the task brief, not checked in) section 2
//   fixes the four sizes in DIP
//   (96-DPI device-independent pixels): menu bar 32, right panel 260, playback
//   dock 84, status bar 22. planShellLayout converts them to PHYSICAL pixels
//   with the window's dpiScale (windowDpi / 96), rounding half up -- the same
//   rule native_ui.cpp's scaleDimension already uses, so a 150% window rounds
//   its shell the way the Win32 shell it replaces rounds its controls.
//
// STACKING (the task sheet fixes the SIZES but not which edges are shared)
//   Measured against docs/UI-SHELL-DESIGN-2026-11-22.md section 1, whose Win32
//   shell had the full-width progress bar below BOTH picture and panel:
//
//     +-------------------------------------------------------------+  y=0
//     | menu bar, 32 DIP, full width                                 |
//     +-------------------------------------------+-----------------+
//     | picture column                            | right panel     |
//     |   (viewport: 16:9 centred, letterboxed)   | 260 DIP (if     |
//     |                                           | shown)          |
//     +-------------------------------------------+-----------------+
//     | playback dock, 84 DIP, full width                            |
//     +-------------------------------------------------------------+
//     | status bar, 22 DIP, full width                               |
//     +-------------------------------------------------------------+  y=H
//
//   The dock spans the full width because UI-07 turns it into the one timeline
//   (section 9.2's bottom stack), and a transport bar needs the width; the
//   panel therefore ends at the dock's top edge instead of reaching the status
//   bar. Every rect is half-open ([x, x+w) x [y, y+h)); the regions tile the
//   client, so two of them may share an edge but never overlap a pixel.
//
// DEGENERATE WINDOWS
//   A 200x150 window still lays out -- sizes clamp down rather than refusing,
//   the rule native_ui.h states for UiLayoutPlan. Only a non-positive client
//   size or an unusable DPI scale makes the plan invalid; a valid plan is
//   guaranteed to place every rect inside the client.

#include <cstdint>

namespace tf2::native {

// ---------------------------------------------------------------------------
// The four sizes, in DIP (task sheet section 2), and the picture's aspect.
// ---------------------------------------------------------------------------
inline constexpr int kShellMenuBarDip = 32;
inline constexpr int kShellRightPanelDip = 260;
inline constexpr int kShellPlaybackDockDip = 84;
inline constexpr int kShellStatusBarDip = 22;

// Section 5.1: default expanded; auto-collapse when the window is narrower than
// this. It is a LOGICAL width (physical / dpiScale), because 1280 was the
// design's 96-DPI window width -- a 1920-physical window at 150% is 1280
// logical and must stay expanded.
inline constexpr float kShellAutoCollapseWidthDip = 1280.0f;

// The picture keeps 16:9 whatever shape the column is; the bars are black.
inline constexpr int kShellPictureAspectWidth = 16;
inline constexpr int kShellPictureAspectHeight = 9;

// ---------------------------------------------------------------------------
// ui.ini keys. UI-13 owns the file I/O; the KEY NAMES and the encoding live
// here so the state machine can be persisted without a second definition, and
// so a file written now is readable by the later reader. Values are integers,
// the same 0/1 convention native_ui.cpp's readUiInt/writeUiInt already use for
// [ui] muted / vsync / standardQuality.
// ---------------------------------------------------------------------------
inline constexpr wchar_t kShellIniSection[] = L"ui";
inline constexpr wchar_t kShellIniPanelCollapsedKey[] = L"shellRightPanelCollapsed";
inline constexpr wchar_t kShellIniPanelUserChosenKey[] = L"shellRightPanelUserChosen";

// ---------------------------------------------------------------------------
// Rects.
// ---------------------------------------------------------------------------
struct ShellRect {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
};

// Half-open [x, x+w) x [y, y+h), and an empty rect (w <= 0 or h <= 0) overlaps
// nothing. Restated here from native_ui.cpp's uiRectsOverlap rather than
// included from it: this module must stay dependency-free so the probe can
// compile it without the UI controller, and the empty-rect guard is a
// deliberate difference (a collapsed panel is a zero-width rect, not a rect at
// the origin).
bool shellRectsOverlap(const ShellRect& a, const ShellRect& b);
bool shellRectContains(const ShellRect& outer, const ShellRect& inner);
bool shellRectContainsPoint(const ShellRect& rect, int x, int y);

// DIP -> physical pixels, rounding half up. A non-positive DIP value gives 0;
// an unusable dpiScale gives 0 (the plan is rejected before it can matter).
int shellDipToPixels(int dip, float dpiScale);

// ---------------------------------------------------------------------------
// Right panel state (task sheet section 5.1):
//   default expanded; auto-collapse below 1280 logical width; Tab toggles
//   manually; once the user has toggled, the user's choice wins and the width
//   NEVER changes it again; the state is written to ui.ini.
// The state is a value, not a controller: the caller owns the instance, hands
// it through planShellPanelState / toggleShellPanel, and persists it through
// the four functions below. No global, no file handle, no hidden "once".
// ---------------------------------------------------------------------------
struct ShellPanelState {
  bool collapsed = false;   // as displayed: true = panel hidden.
  bool userChosen = false;  // true = the user toggled it; auto no longer applies.
};

// Applies section 5.1 to the current width. previous.userChosen wins outright;
// otherwise collapsed becomes "logical width < 1280". A non-positive width or
// unusable dpi leaves the state alone (it cannot be argued either way).
ShellPanelState planShellPanelState(ShellPanelState previous, int clientWidth, float dpiScale);

// Tab. Flips collapsed and latches userChosen.
ShellPanelState toggleShellPanel(ShellPanelState previous);

// ui.ini encoding: one int per key, 0/1, matching the [ui] muted convention.
int shellPanelIniCollapsed(ShellPanelState state);
int shellPanelIniUserChosen(ShellPanelState state);
// Strict decode: only 0 and 1 are accepted; anything else returns false and
// leaves *out untouched, so a corrupt value is rejected rather than guessed.
bool shellPanelStateFromIni(int collapsed, int userChosen, ShellPanelState* out);

// ---------------------------------------------------------------------------
// The plan.
// ---------------------------------------------------------------------------
struct ShellLayout {
  bool valid = false;
  // The state used, after section 5.1 was applied to this client width inside
  // planShellLayout -- so a caller cannot skip the auto rule by passing a raw
  // ini value.
  bool panelCollapsed = false;
  int clientWidth = 0;
  int clientHeight = 0;
  float dpiScale = 1.0f;

  ShellRect menuBar;       // full width, at the top
  ShellRect statusBar;     // full width, at the bottom
  ShellRect playbackDock;  // full width, directly above statusBar
  ShellRect rightPanel;    // right of pictureColumn, above playbackDock;
                           // empty (w == 0) when the panel is collapsed
  ShellRect pictureColumn; // between menuBar and playbackDock, left of
                           // rightPanel; INCLUDES the letterbox bars
  ShellRect viewport;      // centred 16:9 picture inside pictureColumn; the
                           // only rect the world and the HUD may draw into
};

// The whole shell. clientWidth/clientHeight are physical client pixels;
// dpiScale is windowDpi / 96. Applies section 5.1 itself (see
// ShellLayout::panelCollapsed), then clamps every size so the four bands still
// fit: a too-short window shrinks the dock (down to zero) rather than letting
// the status bar overlap it. Returns valid=false, with every rect zero, only
// for a non-positive client size or an unusable dpiScale.
ShellLayout planShellLayout(int clientWidth, int clientHeight, float dpiScale, ShellPanelState panel);

// ---------------------------------------------------------------------------
// Hit routing (UI-04 consumes this; the probe measures it so the region edges
// are facts rather than a second implementation).
// ---------------------------------------------------------------------------
enum class ShellRegion : std::uint8_t {
  None = 0,
  MenuBar,
  RightPanel,
  PlaybackDock,
  StatusBar,
  Picture,    // inside the 16:9 viewport
  Letterbox,  // inside pictureColumn but outside viewport
};

ShellRegion shellRegionAt(const ShellLayout& layout, int x, int y);

// Trace spelling (English, per the UI-10 rule that trace/CLI/ini key names stay
// English): "none", "menu-bar", "right-panel", "playback-dock", "status-bar",
// "picture", "letterbox".
const char* shellRegionName(ShellRegion region);

}  // namespace tf2::native
