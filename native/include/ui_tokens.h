#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "ui_theme.h"

namespace tf2::native {

struct UiRgba {
  std::uint32_t rgb = 0;  // 0xRRGGBB
  float alpha = 1.0f;
};

struct UiThemeTokens {
  // 4-level Surface ramp
  std::uint32_t surfaceSunken;    // S0: recessed input / groove
  std::uint32_t surfaceBase;      // S1: window bg & DWM caption (= UiPalette::Background)
  std::uint32_t surfaceCard;      // S2: panels & cards (= UiPalette::Panel)
  std::uint32_t surfaceElevated;  // S3: popovers, menus, tooltips
  std::uint32_t surfaceSelected;  // active row / chip (= UiPalette::Highlight)

  // Borders & interaction overlays
  std::uint32_t borderSubtle;
  std::uint32_t borderDefault;    // (= UiPalette::Line)
  std::uint32_t borderStrong;
  UiRgba innerHighlight;
  UiRgba hoverOverlay;
  UiRgba pressOverlay;

  // Typography ink
  std::uint32_t textPrimary;      // (= UiPalette::Text)
  std::uint32_t textSecondary;
  std::uint32_t textMuted;        // (= UiPalette::Muted)
  std::uint32_t textDisabled;

  // Brand & semantic
  std::uint32_t accent;
  std::uint32_t accentHover;
  std::uint32_t accentText;
  std::uint32_t success;
  std::uint32_t warning;
  std::uint32_t danger;
  std::uint32_t teamRed;
  std::uint32_t teamBlu;

  // Win11 DWM chrome sync
  std::uint32_t dwmCaption;
  std::uint32_t dwmBorder;
};

struct UiRadiusTokens {
  static constexpr float kNone = 0.0f;
  static constexpr float kXs   = 3.0f;
  static constexpr float kSm   = 5.0f;
  static constexpr float kMd   = 8.0f;
  static constexpr float kLg   = 10.0f;
  static constexpr float scaled(float dip, float dpiScale) noexcept {
    return dip * (dpiScale > 0.0f ? dpiScale : 1.0f);
  }
  static constexpr float pill(float heightPx) noexcept { return heightPx * 0.5f; }
};

struct UiSpaceTokens {
  static constexpr float kXs = 4.0f;
  static constexpr float kSm = 8.0f;
  static constexpr float kMd = 12.0f;
  static constexpr float kLg = 16.0f;
  static constexpr float kXl = 24.0f;
};

struct UiMotionTokens {
  static constexpr float kLambdaSnap     = 32.0f;
  static constexpr float kLambdaHover    = 22.0f;
  static constexpr float kLambdaZoom     = 20.0f;
  static constexpr float kLambdaScroll   = 18.0f;
  static constexpr float kLambdaPanel    = 16.0f;
  static constexpr float kLambdaProgress = 14.0f;
  static constexpr std::uint32_t kTooltipDelayMs = 350u;
  static constexpr std::uint32_t kTooltipChainMs = 500u;
  static constexpr std::uint32_t kSaveDebounceMs = 500u;
  static constexpr std::uint32_t kToastDurationMs = 2200u;
};

struct UiAnimValue {
  float current = 0.0f;
  float target  = 0.0f;

  // Returns true while still animating (caller should request next repaint).
  bool step(float dtSec, float lambda, float epsilon = 0.003f, bool instant = false) noexcept {
    if (instant || std::fabs(target - current) <= epsilon) {
      const bool moved = (current != target);
      current = target;
      return moved;
    }
    const float dt = std::clamp(dtSec, 0.0005f, 0.05f);
    current += (target - current) * (1.0f - std::exp(-lambda * dt));
    if (std::fabs(target - current) <= epsilon) {
      current = target;
      return false;
    }
    return true;
  }
};

enum class UiIconId : std::uint16_t {
  FolderOpen = 0, FolderScan, DropUpload, Search, CloseClear, FilterFunnel,
  TrashSweep, PlayTriangle, SparkAnalyze, PaletteTheme,
  ArrowBack, Play, Pause, StepPrev, StepNext, BroadcastHud, Minimap,
  SplitPane, SettingsGear, ChartStats, Camera1P, Camera3P, CameraFree,
  VolumeHigh, VolumeLow, VolumeMute, OutlineGlow, DamageStack,
  LayersTimeline, CrosshairCenter,
  AnomalyStutter, AnomalyTeleport, AnomalyTurn, StarHighlight,
  ClassScout, ClassSniper, ClassSoldier, ClassDemoman, ClassMedic,
  ClassHeavy, ClassPyro, ClassSpy, ClassEngineer, UberBolt, SkullDead,
  Count
};

// Pure lookup implemented in ui_theme.cpp (no D2D dependency).
UiThemeTokens uiThemeTokens(UiTheme theme) noexcept;

}  // namespace tf2::native
