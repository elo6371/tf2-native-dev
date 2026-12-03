#pragma once

#include <string>

namespace tf2::native {

// S2 (docs/UI-SHELL-DESIGN-2026-11-22.md section 5): Chinese UI string IDs.
// All human-visible chrome labels (menus, tooltips, toolbar labels, status bar)
// read from uiText() rather than scattering wide literals. Trace lines, CLI
// flags, keybind names and ini keys stay English.
enum class UiTextId {
  MenuFile = 0,
  MenuFileOpen,
  MenuFileConfirm,
  MenuFileExit,

  MenuPlayback,
  MenuPlayPause,
  MenuPlayStop,
  MenuPlayStepBack,
  MenuPlayStepForward,
  MenuPlaySecBack,
  MenuPlaySecForward,
  MenuPlayJumpStart,
  MenuPlayJumpEnd,
  MenuPlayReverse,
  MenuPlaySlower,
  MenuPlayFaster,
  MenuPlayVolumeDown,
  MenuPlayVolumeUp,
  MenuPlayMute,

  MenuView,
  MenuViewFullscreen,
  MenuViewHudToggle,
  MenuViewHudPreview,
  MenuViewHudReset,
  MenuViewMinimap,
  MenuViewOutline,
  MenuViewPaneSplit,
  MenuViewPlayerPanel,

  MenuCamera,
  MenuCameraModeCycle,
  MenuCameraFreeFly,
  MenuCameraResetToPlayer,
  MenuCameraResetView,
  MenuCameraBookmarkSave,
  MenuCameraBookmarkDelete,

  MenuEffects,
  MenuFxGameplay,
  MenuFxProjectile,
  MenuFxBulletTracer,
  MenuFxCosmetics,

  MenuTools,
  MenuToolsSettings,
  MenuToolsHudImport,
  MenuToolsHudReset,
  MenuToolsKeybindReset,

  MenuHelp,
  MenuHelpShortcuts,
  HelpShortcutsBody,

  ToolOpen,
  ToolPlayPause,
  ToolStop,
  ToolBack,
  ToolForward,
  ToolReverse,
  ToolCamera,
  ToolToPlayer,
  ToolMinimap,
  ToolSplit,
  ToolFullscreen,
  ToolSettings,

  StatusNoDemo,
  StatusPlaying,
  StatusPaused,
  StatusReverse,
  StatusCamFirstPerson,
  StatusCamThirdPerson,
  StatusCamFreeLook,
  StatusCamFreeFlySuffix,
  StatusFxOn,
  StatusFxOff,
  StatusHintDefault,

  PanelColTeam,
  PanelColPlayer,
  PanelColClass,
  PanelColHealth,
  PanelTeamRed,
  PanelTeamBlu,
  PanelClassUnknown,
  PanelClassScout,
  PanelClassSoldier,
  PanelClassPyro,
  PanelClassDemoman,
  PanelClassHeavy,
  PanelClassEngineer,
  PanelClassMedic,
  PanelClassSniper,
  PanelClassSpy,
  PanelStatusDead,

  OverlayExitFullscreen,
  OverlayShortcutHint,
  OverlayKillLabel,
  OverlayUberLabel,
  OverlayHpLabel,

  Count,
};

// Returns the localized Chinese label for `id`. Never returns null or empty.
const wchar_t* uiText(UiTextId id);

// Converts `uiText(id)` to UTF-8 for D3D HUD rendering without duplicating tables.
std::string uiTextUtf8(UiTextId id);

// Appends "\t<shortcut>" to `uiText(labelId)` when `shortcut` is non-empty,
// so Win32 menu items always show live rebound hotkeys on the right column.
std::wstring formatMenuItemLabel(UiTextId labelId, const std::string& shortcut);

}  // namespace tf2::native
