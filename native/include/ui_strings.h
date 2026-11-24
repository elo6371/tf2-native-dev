#pragma once

// UI-10 (2026-11-24): the ONE table of user-facing interface text.
//
// WHY THIS FILE EXISTS
//   docs/UI-SHELL-DESIGN-2026-11-22.md section 5 fixes the UI language as
//   Chinese and requires every interface string to come from one table in
//   native/src/ui_strings.cpp, addressed by UiTextId, so that no shell source
//   file carries its own literal. The same section fixes what does NOT move
//   here: trace lines, command-line switches, key names and ini key names stay
//   English because gates read them, and the D3D bitmap-font overlay stays
//   ASCII/English.
//
// TWO ACCESSORS, ONE TABLE
//   The UI-10 brief named uiText(UiTextId) returning const char*; section 5
//   named const wchar_t* (the shell draws with Direct2D + DirectWrite, and the
//   shipped Win32 controls are Unicode controls). Both are served from the same
//   rows, so there is one copy of the text and no second table to keep in step:
//     - uiText()      UTF-8 bytes of the active language. The bytes are built
//                     once from the table and the returned pointer is stable.
//     - uiTextWide()  UTF-16 of the active language, pointing straight into the
//                     table.
//   Neither allocates per call. This module depends on no renderer, no
//   Windows.h, no ini file and no keybind table: it is data plus lookups.
//
// LANGUAGE
//   Chinese is the default, as section 5 decided. The English column is present
//   and complete so that turning the language on later is only a settings
//   reader, but UiLanguage::En is not selected anywhere yet.
//
// STABILITY
//   UiTextId is append-only: later UI tasks add entries before Count and never
//   renumber an existing one. kUiTextIdCount always names the entry count.

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace tf2::native {

// Row column selector. Zh is the shipped default; En is the column the future
// ui.ini [ui] language= reader selects.
enum class UiLanguage : std::uint8_t { Zh = 0, En = 1 };

// One user-facing string. Grouped by the surface that shows it.
enum class UiTextId : std::uint16_t {
  // Menu bar: the seven top-level menus (design doc section 1/2).
  MenuFile,
  MenuPlay,
  MenuView,
  MenuCamera,
  MenuEffects,
  MenuTools,
  MenuHelp,

  // File menu.
  MenuFileOpen,
  MenuFileRecent,
  MenuFileConfirmImport,
  MenuFileExit,

  // Playback menu.
  MenuPlayPause,
  MenuPlayStepBack,
  MenuPlayStepForward,
  MenuPlaySecondBack,
  MenuPlaySecondForward,
  MenuPlayJumpStart,
  MenuPlayJumpEnd,
  MenuPlayReverse,
  MenuPlaySlower,
  MenuPlayFaster,
  MenuPlayVolumeDown,
  MenuPlayVolumeUp,
  MenuPlayMute,

  // View menu.
  MenuViewFullscreen,
  MenuViewShowHud,
  MenuViewHudPreview,
  MenuViewHudReset,
  MenuViewMinimap,
  MenuViewOutline,
  MenuViewSplit,
  MenuViewPlayerPanel,

  // Camera menu.
  MenuCameraCycle,
  MenuCameraFreeFly,
  MenuCameraResetToPlayer,
  MenuCameraResetView,
  MenuCameraBookmarkJump,
  MenuCameraBookmarkSave,
  MenuCameraBookmarkDelete,
  MenuCameraFollow,
  MenuCameraFollowSticky,

  // Effects menu.
  MenuEffectsMaster,
  MenuEffectsBeam,
  MenuEffectsFlame,
  MenuEffectsUber,
  MenuEffectsCrit,
  MenuEffectsViewmodelGlow,
  MenuEffectsProjectiles,

  // Tools menu.
  MenuToolsSettings,
  MenuToolsDiagnostics,
  MenuToolsExport,
  MenuToolsHudImport,
  MenuToolsResetKeys,

  // Help menu.
  MenuHelpShortcuts,
  MenuHelpAbout,

  // Toolbar (design doc section 1: open / transport / camera / view toggles).
  ToolbarOpen,
  ToolbarPlayPause,
  ToolbarStop,
  ToolbarBack,
  ToolbarForward,
  ToolbarReverse,
  ToolbarSpeed,
  ToolbarCameraMode,
  ToolbarToPlayer,
  ToolbarBookmark,
  ToolbarMinimap,
  ToolbarSplit,
  ToolbarFullscreen,

  // Playback dock / timeline chrome (design doc section 1 and 9.2).
  DockPlay,
  DockPause,
  DockStepBack,
  DockStepForward,
  DockSpeed,
  DockTime,
  DockVolume,
  DockMute,
  DockAddBookmark,
  DockLegendUber,
  DockLegendKill,
  DockLegendBookmark,
  DockTimeline,
  DockSpeedCurve,
  DockPresence,
  DockAnomalyTrack,
  DockTickStrip,
  DockHoverHint,
  DockLayers,
  DockCameraMode,

  // Status bar (design doc section 1: tick / server / speed / camera / effects / frame time).
  StatusBarTick,
  StatusBarServer,
  StatusBarSpeed,
  StatusBarCamera,
  StatusBarEffects,
  StatusBarFrameTime,
  StatusBarPlaying,
  StatusBarPaused,
  StatusBarReverse,
  StatusBarNoDemo,

  // Camera mode names. The trace keeps its English names (cameraModeName); these are the labels.
  CameraFirstPerson,
  CameraThirdPerson,
  CameraFreeLook,

  // Player panel: two team rosters, the anomaly list and its filter (design doc 9.2).
  PanelPlayers,
  PanelTeamRed,
  PanelTeamBlu,
  PanelAnomalies,
  PanelFilter,
  PanelFilterAll,
  PanelKindStall,
  PanelKindTeleport,
  PanelKindSharpTurn,
  PanelColumnName,
  PanelColumnHealth,
  PanelColumnUber,
  PanelColumnClass,
  PanelCollapse,
  PanelExpand,
  PanelNoPlayers,
  PanelNoAnomalies,
  PanelUberCell,
  PanelAnomalyCount,
  PanelDead,
  PanelFollow,

  // Analysis window (design doc 9.1).
  AnalysisTitle,
  AnalysisOpen,
  AnalysisDropHint,
  AnalysisRecent,
  AnalysisStages,
  AnalysisStageRead,
  AnalysisStageParse,
  AnalysisStageIntegrity,
  AnalysisStageMotion,
  AnalysisScanning,
  AnalysisIntegrity,
  AnalysisTabAnomalies,
  AnalysisTabHints,
  AnalysisTabAll,
  AnalysisColumnRange,
  AnalysisColumnDuration,
  AnalysisColumnTime,
  AnalysisColumnKind,
  AnalysisColumnPlayers,
  AnalysisEmpty,
  AnalysisCancel,

  // Review mode (design doc 9.2: the one-at-a-time replay).
  ReviewPosition,
  ReviewKind,
  ReviewPlayer,
  ReviewValue,
  ReviewPrev,
  ReviewReplay,
  ReviewNext,
  ReviewAutoNext,
  ReviewFalsePositive,
  ReviewConfirm,
  ReviewExit,
  ReviewStageSlow,
  ReviewStageCountdown,
  ReviewStageHold,
  ReviewStagePlayback,

  // Dialogs (titles, bodies and the standard buttons).
  DialogOpenDemo,
  DialogOpenDemoFilter,
  DialogImportConfirm,
  DialogError,
  DialogBookmarkName,
  DialogSettings,
  DialogDiagnostics,
  DialogExport,
  DialogHudImport,
  DialogResetKeys,
  DialogResetKeysBody,
  DialogAbout,
  DialogOk,
  DialogCancel,
  DialogClose,
  DialogApply,
  DialogReset,
  DialogYes,
  DialogNo,

  // Generic words and printf-style templates the shell composes with values.
  TextNone,
  TextUnknown,
  TextAll,
  TextOn,
  TextOff,
  TextSpeedFormat,
  TextTickFormat,
  TextFrameMsFormat,
  TextCountFormat,
  TextSecondsFormat,

  Count,
};

constexpr std::size_t kUiTextIdCount = static_cast<std::size_t>(UiTextId::Count);

// Stable ASCII key of an entry ("menu.file"), for trace lines and probes.
// Returns "" for an out-of-range id.
const char* uiTextKey(UiTextId id);

// UTF-8 text of the active language. Never null; an out-of-range id returns "".
const char* uiText(UiTextId id);
const char* uiTextFor(UiTextId id, UiLanguage language);

// UTF-16 text of the active language. Never null; an out-of-range id returns
// the empty wide string.
const wchar_t* uiTextWide(UiTextId id);
const wchar_t* uiTextWideFor(UiTextId id, UiLanguage language);

// Active language. Chinese until the settings reader says otherwise.
UiLanguage uiLanguage();
void setUiLanguage(UiLanguage language);

// "zh" / "en". uiLanguageFromName accepts exactly those two spellings and is
// case-insensitive; anything else leaves the argument untouched and returns
// false, so a hand-edited ini value cannot invent a language.
const char* uiLanguageName(UiLanguage language);
bool uiLanguageFromName(std::string_view name, UiLanguage& language);

}  // namespace tf2::native
