#pragma once
// Owner ruling 2026-12-03 (task list item 16, plan B): the Direct2D self-drawn
// shell. Step 2 is the infrastructure plus the 940x640 startup window from
// docs/design-previews/09-1; the workspace and the analysis-list binding are
// later steps.
//
// This header carries two layers:
//
//   * Pure values and arithmetic -- palette, layout, recent-list model, mode
//     gating, hit testing, status text. No D2D/D3D type appears here, so
//     d2d_shell_probe --self-test can assert them at 96/144/192 DPI on a machine
//     with no device.
//   * D2dShellRuntime -- the device-bound part. Implemented behind a PIMPL so a
//     translation unit that only wants the pure functions does not have to see
//     d2d1.h. It binds D2D to the renderer's existing D3D11 device and DXGI swap
//     chain; it never creates a second device or a second window.
//
// Fonts: the user's TF2 install is read at run time (tf/resource/tf2build.ttf
// and tf2secondary.ttf) and built into a private DirectWrite font collection.
// Nothing is bundled or redistributed. Bahnschrift / Segoe UI are the fallbacks.

#include <Windows.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "native_ui.h"

struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;

namespace tf2::native {

// ---------------------------------------------------------------------------
// Mode gating (owner ruling: --ui-shell-d2d on|off, default off; the Win32 shell
// stays reachable with --ui-shell-legacy during the transition).
// ---------------------------------------------------------------------------
enum class ShellMode { LegacyWin32 = 0, D2D = 1 };

struct ShellModeRequest {
  bool d2dOn = false;
  bool legacyOn = false;
  bool hiddenWindow = false;   // --hidden-window: scripted capture path
  bool capturePath = false;    // any --capture-* switch
};

struct ShellModeDecision {
  ShellMode mode = ShellMode::LegacyWin32;
  bool valid = true;
  // Stable names gates can parse: "default", "d2d", "legacy", "scripted",
  // "conflict".
  const char* reason = "default";
};

// D2D is opt-in. A scripted run (hidden window or any capture switch) never
// enters D2D, because those paths are the existing byte-pinned ones. Asking for
// both D2D and legacy is a refusal, not a precedence rule.
ShellModeDecision resolveShellMode(const ShellModeRequest& request);
const char* shellModeName(ShellMode mode);

// ---------------------------------------------------------------------------
// Palette -- the preview's values, which the owner asked to match exactly
// (docs/reports/D2D-UI-INFRASTRUCTURE-DESIGN-2026-12-03.md section 4).
// ---------------------------------------------------------------------------
enum class UiPalette {
  Background = 0,  // #2B2725
  Panel,           // #36302C
  Highlight,       // #463E38
  Text,            // #EBE2CA
  Red,             // #BD3B3B
  Blu,             // #5B7A8C
  Accent,          // #CF6A32
  Bad,             // #FF4B3E
  Muted,           // #8F8576 (preview ink ramp, not one of the eight decisions)
  Line,            // #5A5048 (preview hairline)
  Count
};

struct UiColor {
  float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;
  // 0xRRGGBB, so a reading can be compared with the design's hex.
  std::uint32_t rgb() const;
};

UiColor uiPaletteColor(UiPalette token);
std::uint32_t uiPaletteRgb(UiPalette token);

// ---------------------------------------------------------------------------
// Layout -- 940x640 logical (DIPs). computeStartupLayout scales every rectangle
// by dpiScale (96 -> 1.0, 144 -> 1.5, 192 -> 2.0) and returns physical pixels,
// which is what D2D draws because the context is left at 96 DPI.
// ---------------------------------------------------------------------------
struct UiRectF {
  float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
  float right() const { return x + w; }
  float bottom() const { return y + h; }
  bool valid() const { return w > 0.0f && h > 0.0f; }
  bool contains(float px, float py) const {
    return px >= x && py >= y && px < right() && py < bottom();
  }
  bool inside(const UiRectF& outer) const {
    return x >= outer.x - 0.01f && y >= outer.y - 0.01f
      && right() <= outer.right() + 0.01f && bottom() <= outer.bottom() + 0.01f;
  }
};

constexpr float kStartupDesignWidth = 940.0f;
constexpr float kStartupDesignHeight = 640.0f;
constexpr std::size_t kStartupMaxRecent = 8;

struct StartupLayout {
  bool valid = false;
  float scale = 1.0f;
  UiRectF background;
  UiRectF brand;
  UiRectF tagline;
  UiRectF dropZone;
  UiRectF dropText;
  UiRectF openButton;
  UiRectF recentLabel;
  UiRectF recentList;
  UiRectF footer;
  UiRectF leftColumn;
  UiRectF rightColumn;
  UiRectF selectedTitle;
  UiRectF statusPanel;
  UiRectF progressBar;
  UiRectF anomalyPanel;
  std::vector<UiRectF> recentRows;
};

// recentCount is clamped to kStartupMaxRecent; the returned recentRows has one
// slot per row that has a model entry, so hit testing and drawing share it.
StartupLayout computeStartupLayout(unsigned clientWidth, unsigned clientHeight,
  float dpiScale, std::size_t recentCount);

// ---------------------------------------------------------------------------
// Recent-demos model -- ui.ini recentDemo0..7 through NativeUiController.
// ---------------------------------------------------------------------------
struct StartupRecentRow {
  std::filesystem::path path;
  std::wstring name;    // file name
  std::wstring detail;  // containing directory (or "-")
  bool exists = false;
  bool analyzed = false;  // no sha256 cache yet: true only for the demo open now
  std::wstring status;    // "已分析" / "未分析"
};

std::vector<StartupRecentRow> buildStartupRecentRows(
  const std::vector<std::filesystem::path>& paths,
  std::size_t maxRows = kStartupMaxRecent);

struct StartupStatus {
  std::wstring phase;      // one line, e.g. "正在分析 / Analysing"
  std::wstring detail;     // the phase's own reading
  std::wstring integrity;  // the integrity line (placeholder until step 3)
  std::wstring error;      // non-empty on UiScreen::Error / ImportStatus::Failed
  float progress = 0.0f;   // 0..1
  bool active = false;
  bool complete = false;
};

StartupStatus buildStartupStatus(const UiSnapshot& snapshot);

struct StartupView {
  std::wstring brand;
  std::wstring tagline;
  std::vector<StartupRecentRow> recent;
  int selectedRecent = -1;
  std::wstring selectedTitle;
  std::wstring mapLine;
  std::wstring typeLine;
  std::wstring lengthLine;
  std::wstring pathLine;
  StartupStatus status;
  bool hasAnalysis = false;
  std::size_t stalls = 0;
  std::size_t teleports = 0;
  std::size_t sharpTurns = 0;
  std::wstring anomalySummary;
  std::wstring tfRootLine;
  bool tfRootAvailable = false;
};

// buildStartupView consumes the snapshot the controller already publishes: no
// second copy of recentDemos, screen or motion analysis.
StartupView buildStartupView(const UiSnapshot& snapshot, int selectedRecent);

// ---------------------------------------------------------------------------
// Hit testing (physical pixels, the same rectangles drawing uses).
// ---------------------------------------------------------------------------
enum class StartupHitKind {
  None = 0,
  OpenButton,
  DropZone,
  RecentRow,
  StatusPanel,
  AnomalyPanel,
};

struct StartupHit {
  StartupHitKind kind = StartupHitKind::None;
  int index = -1;  // RecentRow: row index
};

StartupHit hitTestStartup(const StartupLayout& layout, std::size_t recentCount,
  float x, float y);

struct StartupInteraction {
  int hoverRecent = -1;
  bool hoverOpen = false;
  bool hoverDrop = false;
  int pressRecent = -1;
  bool pressOpen = false;
};

// ---------------------------------------------------------------------------
// The device-bound runtime.
// ---------------------------------------------------------------------------
struct D2dRuntimeCallbacks {
  void* user = nullptr;
  UiSnapshot (*snapshot)(void* user) = nullptr;
  // Existing product paths: chooseDemoFile + openDemo; openRecentDemo; and the
  // controller's cancelImport. closeWindow posts WM_CLOSE.
  void (*openFile)(void* user) = nullptr;
  void (*openRecent)(void* user, std::size_t index) = nullptr;
  void (*cancelImport)(void* user) = nullptr;
  void (*closeWindow)(void* user) = nullptr;
};

class D2dShellRuntime {
public:
  D2dShellRuntime();
  ~D2dShellRuntime();
  D2dShellRuntime(const D2dShellRuntime&) = delete;
  D2dShellRuntime& operator=(const D2dShellRuntime&) = delete;

  // The runtime is inert until enable() is called. With no callbacks it never
  // draws and never consumes a message, which is what keeps the default path
  // byte-identical.
  bool enable(const D2dRuntimeCallbacks& callbacks, HWND window);
  void disable();
  bool enabled() const;

  // Pre-present hook body: bind to the renderer's device/swap chain on first
  // use, draw the startup chrome when the controller is not in the player
  // screen, and release the D2D target before the caller Presents.
  void render(ID3D11Device* device, ID3D11DeviceContext* context,
    IDXGISwapChain* swapChain, unsigned width, unsigned height);

  // Consumes only the messages the startup chrome owns. Returns true when the
  // caller must not process the message further.
  bool handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

  int selectedRecent() const;
  void setSelectedRecent(int index);
  std::wstring lastError() const;
  unsigned frameCount() const;
  unsigned drawErrorCount() const;

private:
  struct Impl;
  Impl* impl_;
};

}  // namespace tf2::native
