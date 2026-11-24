#pragma once
// UI-11 (2026-11-24, docs/UI-SHELL-DESIGN-2026-11-22.md sections 7 and 8): the one
// place a UI colour or a UI font decision is written down.
//
// WHY ONE FILE
//   The palette grew up where it was first needed: the broadcast overlay, the
//   timeline strip, the minimap panel, the review bar. The same handful of ideas
//   -- panel, edge, text, team -- was spelled out four times in four sets of
//   floats, and the frame-comparison gates read every one of them. Changing a
//   colour therefore meant finding every copy first, and two copies could drift
//   apart silently while the gates stayed green on the screens they did not
//   cover. This header is now the only place in the tree where an RGBA value is
//   written down; each module keeps its own name for the token it means.
//
// FROZEN VALUES
//   The legacy tokens below are transcribed from the shipped literals bit for
//   bit (broadcast_hud.cpp, timeline_hud.cpp, timeline_hud.h and main_hud.cpp).
//   They are NOT to be retuned: with --ui-shell off the existing gates compare
//   frames byte for byte, so one ULP of drift is a different picture and a gate
//   failure. ui_theme_probe --self-test pins all of them against a frozen copy,
//   which makes an accidental edit a probe failure instead of a frame diff.
//
// NEW SHELL TOKENS
//   The Shell* row is new. The Direct2D shell (design section 8 row 8) wants the
//   game's own look -- brown-black page, beige text, TF2 red #B8383B and blue
//   #5885A2 -- and nothing draws it yet, so these tokens are defined here so the
//   shell lands with a palette instead of inventing one inline.

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Forward declarations: a caller that wants to create a DirectWrite text format
// for a face needs the two interfaces it was loaded with, and <dwrite.h> is a
// heavy include for a header every HUD translation unit reads for its colours.
struct IDWriteFontCollection;
struct IDWriteFontFace;

namespace tf2::native {

struct AssetRoot;  // asset_root.h; passed by reference so this header stays light

namespace ui {

// ---------------------------------------------------------------------------
// Colour tokens.
// ---------------------------------------------------------------------------

enum class UiColourId : std::size_t {
  // The broadcast overlay (H1). Values from broadcast_hud.cpp.
  HudPanel = 0,
  HudPanelDead,
  HudEdge,
  HudText,
  HudMuted,
  HudDead,
  HudHealthGood,
  HudHealthLow,
  HudHealthOver,
  HudCharge,
  HudChargeReady,
  HudChargeActive,
  HudBarTrack,

  // Team colours. One definition because the minimap rings, the timeline kill
  // marks and the broadcast overlay sit in the same frame and a gate reads all
  // three; two definitions that agree today is how they stop agreeing tomorrow.
  TeamRed,
  TeamBlu,
  TeamNeutral,

  // The minimap panel (main_hud.cpp).
  MinimapBackground,
  MinimapBorder,
  MinimapViewer,
  MinimapFloor,

  // The timeline strip (timeline_hud.cpp).
  TimelineBand,
  TimelineBandAlt,
  TimelineTrackBase,
  TimelineWinGrey,
  TimelineUnknownTeamTick,
  TimelinePlayhead,
  TimelineLabel,
  TimelineAnomalyLane,
  TimelineAnomalyBlock,
  TimelineAnomalyHint,
  TimelineCell,
  TimelinePresenceAlive,
  TimelinePresenceDead,
  TimelineCurve,
  TimelineCurveThreshold,

  // The review bar drawn over the strip (timeline_hud.cpp).
  ReviewBar,
  ReviewBarEdge,
  ReviewText,
  ReviewButton,
  ReviewButtonAuto,
  ReviewButtonExit,
  ReviewButtonHold,

  // The Direct2D shell. NEW in UI-11 and not drawn anywhere yet; see the header
  // comment. Straight sRGB, no alpha blending: the shell paints its own page.
  ShellBackground,
  ShellSurface,
  ShellSurfaceRaised,
  ShellEdge,
  ShellText,
  ShellTextMuted,
  ShellAccentRed,
  ShellAccentBlue,
  ShellFocus,

  Count
};

inline constexpr std::size_t kUiColourCount = static_cast<std::size_t>(UiColourId::Count);

// Rows are {r, g, b, a} in 0..1 sRGB, the same units the HUD primitives take.
inline constexpr std::array<std::array<float, 4>, kUiColourCount> kColourTable = {{
  // Broadcast overlay.
  {{0.055f, 0.065f, 0.085f, 0.78f}},  // HudPanel
  {{0.045f, 0.048f, 0.058f, 0.62f}},  // HudPanelDead
  {{0.38f, 0.42f, 0.50f, 0.85f}},     // HudEdge
  {{0.94f, 0.95f, 0.97f, 1.0f}},      // HudText
  {{0.62f, 0.66f, 0.72f, 0.95f}},     // HudMuted
  {{0.50f, 0.52f, 0.56f, 0.85f}},     // HudDead
  {{0.34f, 0.78f, 0.42f, 1.0f}},      // HudHealthGood
  {{0.95f, 0.62f, 0.20f, 1.0f}},      // HudHealthLow
  {{0.45f, 0.88f, 0.72f, 1.0f}},      // HudHealthOver
  {{0.95f, 0.78f, 0.26f, 1.0f}},      // HudCharge
  {{1.0f, 0.42f, 0.38f, 1.0f}},       // HudChargeReady
  {{1.0f, 1.0f, 1.0f, 1.0f}},         // HudChargeActive
  {{0.10f, 0.11f, 0.14f, 0.90f}},     // HudBarTrack

  // Team.
  {{0.90f, 0.20f, 0.18f, 1.0f}},      // TeamRed
  {{0.20f, 0.42f, 0.95f, 1.0f}},      // TeamBlu
  {{0.92f, 0.90f, 0.85f, 1.0f}},      // TeamNeutral

  // Minimap.
  {{0.05f, 0.06f, 0.08f, 1.0f}},      // MinimapBackground
  {{0.62f, 0.64f, 0.66f, 1.0f}},      // MinimapBorder
  {{0.10f, 1.00f, 0.30f, 1.0f}},      // MinimapViewer
  {{0.30f, 0.34f, 0.38f, 1.0f}},      // MinimapFloor

  // Timeline strip.
  {{0.09f, 0.10f, 0.13f, 0.76f}},     // TimelineBand
  {{0.14f, 0.15f, 0.19f, 0.76f}},     // TimelineBandAlt
  {{0.05f, 0.06f, 0.08f, 0.82f}},     // TimelineTrackBase
  {{0.55f, 0.56f, 0.58f, 1.0f}},      // TimelineWinGrey
  {{0.72f, 0.72f, 0.70f, 0.85f}},     // TimelineUnknownTeamTick
  {{0.98f, 0.98f, 0.96f, 1.0f}},      // TimelinePlayhead
  {{0.86f, 0.86f, 0.84f, 0.95f}},     // TimelineLabel
  {{0.05f, 0.06f, 0.08f, 0.55f}},     // TimelineAnomalyLane
  {{0.94f, 0.26f, 0.22f, 1.0f}},      // TimelineAnomalyBlock
  {{0.72f, 0.58f, 0.34f, 0.90f}},     // TimelineAnomalyHint
  {{0.16f, 0.17f, 0.21f, 0.92f}},     // TimelineCell
  {{0.30f, 0.72f, 0.40f, 0.95f}},     // TimelinePresenceAlive
  {{0.44f, 0.45f, 0.49f, 0.95f}},     // TimelinePresenceDead
  {{0.42f, 0.52f, 0.68f, 1.0f}},      // TimelineCurve
  {{0.60f, 0.58f, 0.52f, 1.0f}},      // TimelineCurveThreshold

  // Review bar.
  {{0.06f, 0.07f, 0.10f, 0.94f}},     // ReviewBar
  {{0.28f, 0.30f, 0.36f, 0.96f}},     // ReviewBarEdge
  {{0.91f, 0.92f, 0.95f, 1.0f}},      // ReviewText
  {{0.16f, 0.18f, 0.23f, 0.96f}},     // ReviewButton
  {{0.22f, 0.46f, 0.30f, 0.96f}},     // ReviewButtonAuto
  {{0.36f, 0.17f, 0.18f, 0.96f}},     // ReviewButtonExit
  {{0.55f, 0.72f, 0.92f, 0.96f}},     // ReviewButtonHold

  // Shell (new; design section 8 row 8). Hexes in the comments are the sRGB
  // values rounded to 8 bits, for the day a designer asks what was picked.
  {{0.118f, 0.094f, 0.078f, 1.0f}},   // ShellBackground   #1E1814
  {{0.157f, 0.125f, 0.098f, 1.0f}},   // ShellSurface      #282019
  {{0.200f, 0.161f, 0.122f, 1.0f}},   // ShellSurfaceRaised #33291F
  {{0.290f, 0.227f, 0.173f, 1.0f}},   // ShellEdge         #4A3A2C
  {{0.910f, 0.863f, 0.780f, 1.0f}},   // ShellText         #E8DCC7
  {{0.659f, 0.596f, 0.502f, 1.0f}},   // ShellTextMuted    #A89880
  {{0.722f, 0.220f, 0.231f, 1.0f}},   // ShellAccentRed    #B8383B
  {{0.345f, 0.522f, 0.635f, 1.0f}},   // ShellAccentBlue   #5885A2
  {{0.886f, 0.702f, 0.329f, 1.0f}},   // ShellFocus        #E2B354
}};

// Names are for traces and for the probe's snapshot, never for lookup: the enum
// is the handle and the index is the array row, so a rename cannot silently
// change a colour.
inline constexpr const char* kColourNames[kUiColourCount] = {
  "hud.panel", "hud.panel-dead", "hud.edge", "hud.text", "hud.muted", "hud.dead",
  "hud.health-good", "hud.health-low", "hud.health-over", "hud.charge",
  "hud.charge-ready", "hud.charge-active", "hud.bar-track",
  "team.red", "team.blu", "team.neutral",
  "minimap.background", "minimap.border", "minimap.viewer", "minimap.floor",
  "timeline.band", "timeline.band-alt", "timeline.track-base", "timeline.win-grey",
  "timeline.unknown-team-tick", "timeline.playhead", "timeline.label",
  "timeline.anomaly-lane", "timeline.anomaly-block", "timeline.anomaly-hint",
  "timeline.cell", "timeline.presence-alive", "timeline.presence-dead",
  "timeline.curve", "timeline.curve-threshold",
  "review.bar", "review.bar-edge", "review.text", "review.button",
  "review.button-auto", "review.button-exit", "review.button-hold",
  "shell.background", "shell.surface", "shell.surface-raised", "shell.edge",
  "shell.text", "shell.text-muted", "shell.accent-red", "shell.accent-blue",
  "shell.focus",
};

inline constexpr const std::array<float, 4>& colour(UiColourId id) noexcept {
  return kColourTable[static_cast<std::size_t>(id)];
}

inline constexpr const float* colourData(UiColourId id) noexcept {
  return kColourTable[static_cast<std::size_t>(id)].data();
}

inline constexpr const char* colourName(UiColourId id) noexcept {
  return kColourNames[static_cast<std::size_t>(id)];
}

static_assert(kColourTable.size() == kUiColourCount, "colour table and enum disagree");
static_assert(kUiColourCount == 51, "adding or removing a token updates ui_theme_probe's snapshot");
static_assert(kColourNames[kUiColourCount - 1] != nullptr, "colour names are complete");

// ---------------------------------------------------------------------------
// Fonts.
// ---------------------------------------------------------------------------

// The shell reads the user's own TF2 installation rather than shipping a face:
// tf2build.ttf is the game's display face and tf2secondary.ttf its body face
// (design section 8 row 8). A stock install keeps both inside tf2_misc_dir.vpk,
// so the loader looks for a loose resource/*.ttf first, then reads the entry out
// of the archive into a content-addressed cache under %LOCALAPPDATA%, then
// falls back to the faces Windows ships (Bahnschrift, Microsoft YaHei). Nothing
// is bundled or redistributed, and a Cyrillic or CJK character the TF2 face
// lacks is still drawn by DirectWrite's own fallback during layout.
enum class UiFontRole : std::uint8_t {
  Display = 0,  // titles, scores: TF2 Build
  Body = 1,     // numbers, labels: TF2 Secondary
};

enum class UiFontSource : std::uint8_t {
  SystemFamily = 0,  // no TF2 file was usable; a Windows family answered
  InstalledFile = 1, // a loose file under the TF2 directory
  VpkCache = 2,      // extracted from a *_dir.vpk into the font cache
};

const char* uiFontRoleName(UiFontRole role) noexcept;
const char* uiFontSourceName(UiFontSource source) noexcept;

struct UiFontFace {
  UiFontSource source = UiFontSource::SystemFamily;
  // Always non-empty after a load: the name a DirectWrite text format has to be
  // asked for. For a file face this is the name reported BY THE FILE, not the
  // name the file is supposed to have -- those differ for a stand-in font, and
  // asking for the wrong one is a silent fallback at draw time.
  std::wstring family;
  std::wstring expectedFamily;   // "TF2 Build" / "TF2 Secondary"
  std::filesystem::path file;    // empty when a system family answered
  std::uint64_t bytes = 0;
  bool trueType = false;
  std::uint16_t glyphCount = 0;
  float ascent = 0.0f;     // font units over em
  float descent = 0.0f;
  float lineGap = 0.0f;
  bool systemFamilyPresent = false;  // the named fallback exists on this Windows
  // Whether a text format asked for family above will actually find it in
  // collection. False means the draw would silently fall back to another face,
  // which is the one failure mode worth checking rather than trusting.
  bool familyRegistered = false;
  // Borrowed, valid until uiThemeUnloadFonts. A text format MUST be created with
  // this collection: the private one for a file face (the family only exists
  // because the file was added to it) and the system collection for a system
  // family. Null when DirectWrite could not be reached at all.
  IDWriteFontCollection* collection = nullptr;
  IDWriteFontFace* fontFace = nullptr;  // borrowed; owned by the loader until unload
  std::string note;  // one line: how it was found, or why it fell back

  bool fromFile() const noexcept { return source != UiFontSource::SystemFamily; }
};

struct UiFontSet {
  // resolved: every role has a family name a text format can use (file or
  // system). directWrite: DirectWrite itself answered, so the difference between
  // "fell back" and "there is no text path at all" is visible in the trace.
  bool resolved = false;
  bool directWrite = false;
  std::wstring tfRoot;  // the root the last load looked at
  std::array<UiFontFace, 2> faces{};  // indexed by UiFontRole
  std::string note;
};

// Idempotent: a second call with the same root answers from the loaded set, so a
// caller may ask from wherever it needs fonts. Returns set().resolved.
bool uiThemeLoadFonts(const std::filesystem::path& tfRoot);
// The product already owns an AssetRoot; passing it in reuses the archive
// directory trees instead of parsing tens of megabytes of VPK index a second
// time.
bool uiThemeLoadFonts(const AssetRoot& root);
void uiThemeUnloadFonts();
const UiFontSet& uiThemeFonts();
const UiFontFace& uiFontFaceFor(UiFontRole role);

// "font role=display source=system-family family=..." lines, one per face plus
// one summary. Callable before a load; then it reports state=not-loaded.
std::vector<std::string> uiFontTraceLines();

// Whether the face that would draw this role has a glyph for codepoint. With a
// system fallback family this asks the family; with a file face it asks the face.
bool uiFontHasGlyph(UiFontRole role, std::uint32_t codepoint);

// The Windows fallback order, most wanted first. Exposed so the probe can assert
// that what the loader picked is one of the candidates it is allowed to pick.
const wchar_t* const* uiFontFallbackFamilies(UiFontRole role, std::size_t* count) noexcept;

}  // namespace ui
}  // namespace tf2::native
