#include "native_renderer.h"
#include "launcher_surface.h"
#include "main_launcher_import.h"
#include "frame_pacing.h"
#include <deque>
#include <limits>
#include "asset_root.h"
#include "map_lookup.h"
#include "map_catalog.h"
#include "map_audit.h"
#include "settings_store.h"
#include "vpk_archive.h"
#include "asset_lookup.h"
#include "vtf_texture.h"
#include "world_material.h"
#include "world_material_features.h"
#include "world_lighting.h"
#include "vmt_material.h"
#include "bsp_map.h"
#include "collision_world.h"
#include "demo_header.h"
#include "demo_motion_detect.h"
#include "demo_match_timeline.h"
#include "demo_tick_audit.h"
#include "audio_player.h"
#include "effects_timeline.h"
#include "bullet_tracer.h"
#include "gameplay_effects.h"
#include "playback_hud.h"
#include "model_loader.h"
// T60: the one material-slot resolver the audit probe also calls, so the pixels
// and the published reading cannot disagree.
#include "material_slot_resolution.h"
#include "viewmodel.h"
#include "viewmodel_switch.h"
#include "entity_model.h"
#include "entity_dormant.h"
#include "entity_interp_view.h"
#include "entity_transform_track.h"
#include "entity_overlay.h"
// T61.1 review 2, P1: the id->colour mapping and its 255 ceiling live in one
// place so the product and the gate cannot disagree about the encoding.
#include "entity_id_color.h"
// T53: the trajectory overlay builder and its retained-row query.
#include "projectile_track.h"
#include "projectile_overlay.h"
#include "animation_binding.h"
// pose_upright.h has a helper named `near`; minwindef.h (reached through the
// Windows headers) defines `near` as an empty legacy macro that would mangle
// that declaration. Give the header its name for this TU only and restore the
// host macro state afterwards, so nothing else in the file changes meaning.
#pragma push_macro("near")
#undef near
#include "pose_upright.h"
#pragma pop_macro("near")
#include "animation_sequence_match.h"
#include "player_air_animation.h"
// T61: the pure animation clock. In the product rather than inlined because the
// probe and the gate drive the same arithmetic (see animation_clock.h).
#include "animation_clock.h"
// §17.4: the workspace free camera's step arithmetic, shared by both panes. The
// numbers were moved out of the WM_MOUSEMOVE handler and the per-frame free
// camera block below (see the header's provenance note); the probe and the gate
// drive the same lines, and pane 0 alone is behaviourally unchanged.
#include "free_camera_step.h"
#include "freecam_mouse_lock.h"
#include "popout_dual_pane.h"
#include "world_trace_diag.h"
#include "frame_trace_diag.h"
#include "dynamic_brush_pose.h"
#include "map_prepare.h"
#include "camera_eye_resolve.h"
#include "animation_blend.h"
#include "animation_gesture.h"
#include "player_action_resolve.h"
#include "animation_foot_yaw.h"
#include "animation_move_blend.h"
#include "animation_pose_family.h"
// D84-1: stable per-instance digest for the default-off --trace-instance-digest
// capture-frame diagnostic.
#include "instance_digest.h"
// D84-3/X1: the tick-pure animation phase. Default off; when armed the cycle is a
// pure function of the tick instead of an accumulator over the ticks that were drawn.
#include "animation_phase_tick_pure.h"
// D-26: the runtime phase track shared with the phase-seek gate. Used only when
// --tick-phase-pure is armed; the OFF path keeps the legacy clock above.
#include "animation_phase_for_tick.h"
#include "item_schema.h"
#include "wearable_instance.h"
#include "wearable_pose.h"
#include "grenade_barrel.h"
#include "native_ui.h"
#include "pane_input.h"
// T70: the request/landing ledger. Pure logic (no Win32/D3D) so the probe
// that checks the transport rules links the same translation unit the product
// runs.
#include "playback_control.h"
#include "hud_import.h"
#include "hud_state.h"
#include "map_basemap.h"
#include "map_overview.h"
#include "hud_panel.h"
// wideToUtf8 / utf8ToWide: the narrow/wide bridge the HUD document path needs,
// shared with T50's settings layer rather than re-implemented here.
#include "ini_section.h"
#include "keybinds.h"
#include "install_lifecycle.h"
// T50: the camera contract. The director owns the freeze rule and the camera
// operations, the store owns the named bookmarks, the table owns every key the
// product binds. All three are in the product (not only in the probe) for the
// same reason the rest of this file's collaborators are: a probe with its own
// copy would only prove that two copies agree.
#include "camera_director.h"
#include "chase_camera.h"
// T66: the SourceTV relay camera -- who is being watched, when a death hands the
// view over, and which dead bodies must not be drawn. Pure logic, no D3D.
#include "spectate_target.h"
#include "camera_bookmarks.h"
#include "keybinds.h"
// T50: wideToUtf8, so a name typed into the bookmark field reaches the store in
// the same encoding the settings file uses.
#include "ini_section.h"
#include "logstf_panel.h"
#include "logstf_viewer.h"
// T71/T72: the review workspace + bookmark session, so the product (not only a
// probe) can open a workspace, remember the camera and list bookmarks.
#include "review_session.h"
#include "ui_shell.h"
#include "ui_strings.h"
// D2D step 2 (owner 2026-12-03): the startup shell's pure model and its
// device-bound runtime. The wiring below is the only main.cpp surface it needs.
#include "ui_d2d.h"
#include "ui_theme.h"

// T76 (2026-10-29): the T37 installer lifecycle and the TF2_NATIVE_TRACE
// channel moved out of this file -- src/main_lifecycle.cpp and
// src/main_trace.cpp respectively. Their declarations are in main_internal.h,
// and the using-directive below keeps every call site spelled exactly as it
// was: this was a move, not a rewrite.
#include "main_internal.h"
#include "player_resources.h"
#include "player_bodygroups.h"
#include "main_frame_wait.h"
#include "main_entity_snapshot.h"
#include "main_world_textures.h"
#include "main_world_visibility.h"
#include "main_static_props.h"
#include "main_mesh_staging.h"
#include "main_cli.h"
#include "playback_state.h"
#include "main_hud.h"
#include "main_viewmodel.h"
#include "crosshair_overlay.h"
#include "target_identity.h"
// SET-1 (wiring for F): the owned settings panel and its runtime bindings.
#include "settings_panel.h"
// E9: the minimap panel's tables, projection and frame hand-off. Header-only by
// design -- the product does not link src/minimap.cpp (that object belongs to the
// probe target), so the drawing half calls the inline rules the header carries.
#include "minimap.h"
#include "main_camera.h"
// T76 stage 4 (2026-11-13): the camera-script driver is a second translation
// unit now (src/camera_script.cpp). Declarations only; the using-directive
// below keeps every call site in this file spelled exactly as it was.
#include "camera_script.h"

using namespace tf2::native::main_internal;

#include <Windows.h>
#include <Psapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <bcrypt.h>
#include <dxgi.h>
#include <psapi.h>
#include <algorithm>
#include <charconv>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <exception>
#include <fstream>
#include <future>
#include <mutex>
#include <shellapi.h>
// T51: SHBrowseForFolderW / SHGetPathFromIDListW. The folder picker is a shell
// dialog, not a common-item one: GetOpenFileNameW cannot return a directory, and
// a HUD is a directory.
#include <shlobj.h>
#include <new>
#include <string>
#include <sstream>
#include <thread>
#include <tuple>
#include <vector>
#include <memory>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

// T76 (2026-10-29): the renderer pointer, the HUD tray handles and the T50/T51
// shared key table live in tf2::native::main_internal, not in the anonymous
// namespace below. src/main_hud.cpp is a second translation unit now and the HUD
// layer reads these same objects; an anonymous-namespace definition has no name
// another file could declare, so these five are defined here instead.
namespace tf2::native::main_internal {
tf2::native::Renderer* g_renderer = nullptr;
HWND g_uiHudPreview = nullptr;
HWND g_uiHudScale = nullptr;
HWND g_uiHudStatus = nullptr;
tf2::native::KeyBindTable g_keybinds;
// T76 stage 3 (2026-11-02): the window-control handles and the two flags that
// describe them, moved out of the anonymous namespace so src/main_ui.cpp can
// reach the same objects. Definitions stay in this translation unit, which
// keeps the initialisation order main.cpp already had; only the linkage
// changes, and the declarations live in main_internal.h.
tf2::native::NativeUiController* g_nativeUi = nullptr;
// D2D step 2 (owner 2026-12-03): inert on the scripted paths, which the mode
// gate keeps out of D2D. The mode is resolved before the window is sized, and
// since owner 2026-12-04 (D2D default) the resolved reason rides along so the
// trace can say whether a run asked for D2D or simply got it.
tf2::native::D2dShellRuntime g_d2dRuntime;
bool g_d2dShellMode = false;
const char* g_d2dShellModeReason = "d2d-default";
// D2D step 3 (owner 2026-12-03): the session the startup window re-opens into.
// Set once the product's DemoSession exists in wWinMain; the callbacks below
// only run after the window is shown, so the pointer is live by then. The roots
// are copies because the request's references must outlive the click.
DemoSession* g_d2dDemoSession = nullptr;
bool g_d2dRelaunchAudioDisabled = false;
bool g_d2dRelaunchLowMemory = false;
bool g_d2dBroadcastEnabled = false;
std::string g_demoBroadcaster;
std::vector<std::filesystem::path> g_d2dTfCandidates;
std::filesystem::path g_d2dRequestedTfRoot;
std::filesystem::path g_d2dFallbackTfRoot;
std::string g_resolvedMapName;
bool g_mapUsedFallbackVersion = false;
HWND g_uiStatus = nullptr;
HWND g_uiOpen = nullptr;
HWND g_uiCancel = nullptr;
HWND g_uiConfirm = nullptr;
HWND g_uiPlay = nullptr;
HWND g_uiStop = nullptr;
HWND g_uiBack = nullptr;
HWND g_uiForward = nullptr;
HWND g_uiReverse = nullptr;
HWND g_uiTimeline = nullptr;
// T50: the camera controls (contract section 3).
HWND g_uiCameraMode = nullptr;
HWND g_uiFreeFly = nullptr;
HWND g_uiResetToPlayer = nullptr;
HWND g_uiResetView = nullptr;
HWND g_uiBookmarkSave = nullptr;
HWND g_uiBookmarkName = nullptr;
HWND g_uiBookmarkDelete = nullptr;
HWND g_uiBookmarkList = nullptr;
HWND g_uiKeybindReset = nullptr;
// T51: the custom HUD row. Its own ids and its own planner (see native_ui.h);
// nothing here touches a rect the base planner produced.
HWND g_uiHudImport = nullptr;
HWND g_uiHudReset = nullptr;
// I3c (2026-11-24): the analysis result list. Defined here rather than as a local in
// main() because the window procedure answers a double-click in it, and the frame loop
// is where a queued click turns into a seek.
HWND g_uiResultsList = nullptr;
std::vector<tf2::native::UiResultRow> g_analysisResultRows;
int g_resultsSelectPending = -1;
int g_uiListClickCli = -1;
// Which bookmark slot the controls act on. 1-based, matching the store and the
// settings keys; the cycler walks 1..8 and wraps.
std::size_t g_uiBookmarkSlot = 1;
// T50/T51 shared hotkey table (native/include/keybinds.h, contract 1.2). T51
// registers its three actions into the ONE table rather than building a second
// one; at merge time T50's camera actions register into the same object. The
// table is a global because there is one window and one settings file.
// T76: the OBJECT is defined near the top of this file (namespace
// tf2::native::main_internal, declared in main_hud.h) so src/main_hud.cpp can
// reach the same table; only the loader stays here.
bool g_keybindsLoaded = false;
// True while a text field has focus. Set by the bookmark-name edit control's
// EN_SETFOCUS/EN_KILLFOCUS; read by shouldDispatchHotkey before every key.
bool g_textFieldFocused = false;
// T76 stage 4 (2026-11-13): the T50 camera-script driver moved to
// src/camera_script.cpp, and it names the key table, the pause controller, the
// review session and the hotkey dispatcher. As in stage 3 the objects and the
// two dispatchers stay DEFINED in this translation unit -- the same objects, in
// the same order among themselves -- and only their linkage changed; the
// declarations are in main_internal.h, following the pattern above.
//
// g_keyBinds stays here rather than moving into the camera module: the window
// procedure's key arm and registerKeybinds own it, and hud-check.sh's
// mutation-3 deletes a line out of registerKeybinds in THIS file.
tf2::native::PauseKeyController g_pauseKey;
tf2::native::KeyBindTable g_keyBinds = tf2::native::defaultKeyBindings();
// Which action a key edge dispatched, last one only. Reported in the summary so
// a run that pressed nothing and a run whose press found no binding are
// different readings.
std::string g_lastDispatchedAction;
std::uint32_t g_hotkeySuppressedByFocus = 0;
// The one session for this process. A global because the scripted step executor
// (runCameraScriptStep) and the window procedure both reach it, and because its
// lifetime must outlive the loop -- finish() is what closes the file.
std::unique_ptr<tf2::native::ReviewSession> g_reviewSession;

// One key edge, already classified by the window procedure. The action id drives
// the work, so a rebound key does the same thing as the default key.
bool handleCameraAction(const std::string& action, std::string& reason) {
  using namespace tf2::native;
  reason = "ok";
  if (action == camera_actions::kFreeFly) {
    // Free-fly is a MODE, not a one-shot: it leaves whatever feeds the camera
    // and holds the orbit where the user put it (CameraMode::FreeLook).
    const bool enabling = g_cameraMode.mode() != CameraMode::FreeLook;
    g_cameraMode.setMode(enabling ? CameraMode::FreeLook : CameraMode::FirstPerson);
    g_lastAppliedCameraMode = g_cameraMode.mode();
    g_cameraDirector.setFreeFly(enabling);
    if (g_renderer && enabling) g_renderer->clearObserverDemoView();
    reason = enabling ? "free-fly-on" : "free-fly-off";
    return true;
  }
  if (action == camera_actions::kResetToPlayer) {
    // "Back to the player": first-person, and the demo eye is adopted at the
    // next scene tick (the eye belongs to the tick, so applying it here would
    // be overwritten immediately).
    g_cameraMode.setMode(CameraMode::FirstPerson);
    g_lastAppliedCameraMode = CameraMode::FirstPerson;
    g_cameraDirector.setFreeFly(false);
    g_cameraDirector.requestResetToPlayer();
    reason = "reset-to-player";
    return true;
  }
  if (action == camera_actions::kResetView) {
    g_cameraDirector.resetView();
    syncDirectorPoseToRenderer(CameraMoveSource::Reset);
    reason = "reset-view";
    return true;
  }
  for (std::size_t slot = 1; slot <= kCameraBookmarkSlots; ++slot) {
    if (action == camera_actions::jumpBookmark(slot)) {
      std::string jumpReason;
      const bool ok = jumpToCameraBookmark(slot, jumpReason);
      reason = jumpReason;
      return ok;
    }
    if (action == camera_actions::saveBookmark(slot)) {
      const bool ok = saveCameraBookmark(slot, std::string());
      reason = ok ? "saved" : "refused";
      return ok;
    }
    if (action == camera_actions::deleteBookmark(slot)) {
      const bool ok = g_cameraBookmarks.remove(slot);
      reason = ok ? "deleted" : "empty";
      if (ok && g_renderer) g_renderer->clearCameraPreset(slot - 1);
      return ok;
    }
  }
  reason = "unhandled";
  return false;
}

// One key edge, from the window procedure or the acceptance driver. The focus
// rule is consulted FIRST, before the table: a text field owns every keystroke
// while it has focus, including keys that are also bound.
bool dispatchHotkey(unsigned vk, bool ctrl, bool alt, bool shift, bool character,
    std::string& action, std::string& result) {
  if (!tf2::native::shouldDispatchHotkey(g_textFieldFocused, character)) {
    ++g_hotkeySuppressedByFocus;
    // Both the product counter and the table's own count move, so the summary
    // line and the table cannot disagree about how often focus won.
    g_keyBinds.noteSuppressedByFocus();
    action.clear();
    // The message names the rule, not just the failure: a user who wonders why
    // F1 did nothing inside the name field gets "suppressed-by-focus" in the
    // trace rather than silence.
    result = "suppressed-by-focus";
    return false;
  }
  tf2::native::KeyChord chord;
  chord.vk = vk;
  chord.ctrl = ctrl;
  chord.alt = alt;
  chord.shift = shift;
  const auto dispatched = g_keyBinds.dispatch(chord);
  if (dispatched.result != tf2::native::KeyDispatchResult::Ok) {
    action.clear();
    // "unbound" is a legal state and is reported as one: there is no fallback
    // key table behind this, by design.
    result = "unbound";
    return false;
  }
  action = dispatched.action;
  g_lastDispatchedAction = action;
  std::string reason;
  handleCameraAction(action, reason);
  result = "ok:" + reason;
  return true;
}
}  // namespace tf2::native::main_internal

// T6.16: the free-camera viewport clip helper (computeViewportScreenRect, in the
// anonymous namespace below) reads the launcher's skip-analysis choice when it
// computes the workspace viewport. Declared here -- above that anonymous
// namespace -- so the helper can see it; the launcher import callbacks further
// down keep using this same object.
static LauncherImportState g_launcherImport;

#include "main_runtime_support.h"

namespace tf2::native::main_internal {
// ---------------------------------------------------------------------------
// T76 (2026-10-29): the T51 HUD block -- its state, the folder picker, the
// layout push and every hud: reading -- moved to src/main_hud.cpp. The hotkey
// table below stays here on purpose: hud-check.sh's mutation-3 deletes the
// registerDefault("hud.toggle", ...) line out of THIS file.



void registerKeybinds(const std::filesystem::path& settingsFile) {
  if (g_keybindsLoaded) return;
  // Camera bookmarks use g_keyBinds. The workspace offers match statistics
  // on F8 before dispatch reaches that camera table.
  g_keybinds.registerDefault("hud.toggle", tf2::native::parseChord("Shift+H"));
  g_keybinds.registerDefault("hud.outline", tf2::native::parseChord("Q"));
  g_keybinds.registerDefault("hud.preview", tf2::native::parseChord("Ctrl+P"));
  g_keybinds.registerDefault("hud.reset", tf2::native::parseChord("Ctrl+Shift+H"));
  // E11: the map-overview show/hide. 2026-11-17 用户拍板：小地图占 M，静音让位。
  // (The first choice for mute was F9 per the lead's earlier note, but F9 is the
  // camera free-fly default -- keybinds.cpp:399 -- and camera-ui-check pins it;
  // the ranked fallback table then picked Ctrl+M. F9 was never touched.)
  // Bare M now reaches this table and the dispatch above returns before the mute
  // branch, so one press cannot do both: this line is the only owner of bare M.
  g_keybinds.registerDefault("hud.overview", tf2::native::parseChord("M"));
  g_keybinds.registerDefault("hud.broadcast", tf2::native::parseChord("E"));
  g_keybinds.registerDefault("ui.matchStats", tf2::native::parseChord("F8"));
  g_keybinds.registerDefault("playback.slower", tf2::native::parseChord("Z"));
  g_keybinds.registerDefault("playback.resetSpeed", tf2::native::parseChord("C"));
  g_keybinds.registerDefault("playback.faster", tf2::native::parseChord("X"));
  // The user's file is applied ON TOP of the defaults, so an action absent from it
  // keeps its default and an action present with an empty value is unbound.
  if (!settingsFile.empty()) g_keybinds.loadFromSettings(settingsFile);
  g_keybindsLoaded = true;
  for (const char* action : {"hud.toggle", "hud.preview", "hud.reset", "hud.overview",
      "hud.outline", "hud.broadcast", "ui.matchStats"}) {
    const auto chord = g_keybinds.actionKey(action);
    traceFmt("hud: keys action=%s chord=%s bound=%d", action,
      tf2::native::formatChord(chord).c_str(), chord.bound() ? 1 : 0);
  }
  // The permanent reading of the 2026-11-17 key decision. It is a trace line and
  // not a help panel on purpose: the product has no user-visible key help for
  // these actions, and inventing one here would ship a text nobody asked for.
  traceFmt("hud: keys minimap=M mute=ctrl+m (mute moved off M 2026-11-17 by user)");
  // Why ctrl+m and not a lone key, as a reading rather than a comment only: the
  // lead's ranked table was walked in order and the first free entry won. Repo
  // search covered native/, tools, *.sh and docs (keys are also written as
  // parseChord("...") strings, which is how F9 was missed the first time):
  //   ctrl+m    chosen -- no reference anywhere before this change
  //   F9        camera.freeFly, keybinds.cpp:399; camera-ui-check pins it
  //   VK_OEM_5  free
  //   VK_PAUSE  free
  //   VK_INSERT name table only (keybinds.cpp:35), never bound
  //   VK_HOME   playback arm in this file (main.cpp:2570)
  //   VK_END    playback arm in this file (main.cpp:2581)
  //   VK_PRIOR  name table only (keybinds.cpp:37), never bound
  //   VK_NEXT   name table only (keybinds.cpp:37), never bound
  //   VK_DELETE reserved for the N16 splitview contract
  //             (docs/N16-SPLITVIEW-CONTRACT-2026-11-16.md:303), unbound on purpose
  traceFmt("hud: keys mute-candidates ctrl+m=chosen f9=camera.freeFly oem5=free "
      "pause=free insert=unused home=playback end=playback prior=unused next=unused "
      "delete=reserved-n16");
}

// I1 (2026-11-23): one request to watch the next / previous player, from the
// mouse (left = next, right = previous, as in TF2 spectating and CS2) or from a
// camera script. It reuses the N13 follow queue -- FollowAction::Next/Prev, the
// same validator, the same director hand-off and the same follow: trace lines
// --follow-action next|prev already produces -- so a click and a command-line
// action cannot disagree about who is "next". Refused, with the reason traced, in
// free-look / free-fly (the camera is the user's there, as agreed), while the map
// overview owns the mouse, and with no demo playing.
std::uint32_t g_playerSwitchRequests = 0;
std::uint32_t g_playerSwitchRefused = 0;

bool requestPlayerSwitch(bool next, const char* source, std::string* reasonOut) {
  using tf2::native::CameraMode;
  const char* reason = "queued";
  bool accepted = false;
  const CameraMode mode = (g_paneSplit && g_activePane == 1u) ? g_pane1CameraMode.mode() : g_cameraMode.mode();
  const std::uint32_t switchPane = (g_paneSplit && g_activePane == 1u) ? 1u : 0u;
  if (!g_playback.enabled) {
    reason = "no-demo";
  } else if (mode == CameraMode::FreeLook) {
    reason = "free-look";
  } else if (g_cameraDirector.freeFly()) {
    reason = "free-fly";
  } else if (tf2::native::mapOverviewOpen()) {
    reason = "overview-open";
  } else if (!followQueuePush(next ? tf2::native::FollowAction::Next : tf2::native::FollowAction::Prev, -1,
      static_cast<std::int32_t>(switchPane))) {
    reason = "queue-full";
  } else {
    accepted = true;
  }
  if (accepted) ++g_playerSwitchRequests; else ++g_playerSwitchRefused;
  traceFmt("input: player-switch dir=%s source=%s mode=%s pane=%u result=%s reason=%s requests=%u refused=%u",
    next ? "next" : "prev", source ? source : "-", tf2::native::cameraModeName(mode),
    switchPane, accepted ? "ok" : "refused", reason,
    static_cast<unsigned>(g_playerSwitchRequests), static_cast<unsigned>(g_playerSwitchRefused));
  if (reasonOut) *reasonOut = reason;
  return accepted;
}

bool requestFollowPlayerEntity(std::int32_t entity, const char* source) {
  bool ok = false;
  if (g_playback.enabled && entity >= 0) {
    ok = followQueuePush(tf2::native::FollowAction::Select, entity,
      static_cast<std::int32_t>((g_paneSplit && g_activePane == 1u) ? 1u : 0u));
  }
  traceFmt("ui: shell player-panel select entity=%d source=%s ok=%d",
    static_cast<int>(entity), source ? source : "-", ok ? 1 : 0);
  return ok;
}
}  // namespace tf2::native::main_internal

#include "main_d2d_callbacks.h"

namespace tf2::native::main_internal {

bool toggleProductFullscreen(const char* source) {
  if (!g_productWindow) return false;
  // Owner 2026-12-03: the launcher (D2D startup) stage does not support
  // fullscreen -- F11/Alt+Enter/menu must be ignored there. Fullscreen stays a
  // workspace/playback action (S1). The arm is central so every caller obeys it.
  if (g_d2dShellMode && g_d2dRuntime.enabled()
      && g_d2dRuntime.stage() == tf2::native::ShellStage::Startup) {
    traceFmt("window: fullscreen refused source=%s reason=launcher",
      source ? source : "-");
    return false;
  }
  const bool wanted = !windowFullscreen();
  const bool applied = setWindowFullscreen(g_productWindow, wanted, g_windowSizePinned, source);
  if (applied && !wanted) releaseFullscreenFreeCapture(g_productWindow);
  // The reading the gate pins: what was asked, whether it happened, and the state
  // the product is in now. A refused toggle and a toggle that happened stay
  // different lines even though both leave the window in the same place.
  traceFmt("window: fullscreen toggle source=%s wanted=%d applied=%d fullscreen=%d",
    source ? source : "-", wanted ? 1 : 0, applied ? 1 : 0, windowFullscreen() ? 1 : 0);
  return applied;
}

// N16 (2026-11-23): picture in picture's layout, scriptable for the same reason
// the fullscreen toggle above is -- a gate has to prove the inset rectangles
// without a synthetic mouse click. --pane-layout and the camera script's
// 'pane-layout' step both end here, so the value the renderer holds is written in
// exactly one place and the trace names which source set it.
bool setPaneLayoutNamed(const char* name, const char* source, std::string* applied) {
  if (!name || !name[0]) return false;
  PaneLayout layout = PaneLayout::Split;
  if (std::strcmp(name, "pip") == 0) {
    layout = PaneLayout::Pip;
  } else if (std::strcmp(name, "split") != 0 && std::strcmp(name, "side") != 0) {
    return false;
  }
  if (!g_renderer) return false;
  g_renderer->setPaneLayout(layout);
  const std::string now = paneLayoutName(g_renderer->paneLayout());
  if (applied) *applied = now;
  // Reported in the state the product is in, and with whether a split is
  // composing two panes at all: a layout on a single-pane run changes no pixel,
  // and the line says so instead of implying the inset exists.
  traceFmt("paneLayout: layout=%s source=%s split=%d",
    now.c_str(), source ? source : "-", g_paneSplit ? 1 : 0);
  return true;
}

}  // namespace tf2::native::main_internal

#include "main_window_proc.h"

int WINAPI wWinMain(HINSTANCE processInstance, HINSTANCE, PWSTR, int showCommand) {
  openTrace();
  // Keep the render surface in physical pixels on mixed-DPI desktop setups.
  if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
    SetProcessDPIAware();
  }
  const wchar_t* className = L"TF2DemoNativeRenderer";
  WNDCLASSW windowClass{};
  windowClass.style = CS_DBLCLKS;
  windowClass.hInstance = processInstance;
  windowClass.lpfnWndProc = windowProc;
  windowClass.lpszClassName = className;
  windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  windowClass.hIcon = LoadIconW(processInstance, MAKEINTRESOURCEW(IDI_TF2_DEMO_PLAYER));
  if (!RegisterClassW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return 10;

  // --window-size W x H pins the OUTER window rect -- what CreateWindowExW
  // receives, so the client rect and every captured pixel stay a constant of the
  // run. It has to be known before the window exists, so it is pre-scanned here,
  // the same reason --settings-file is pre-scanned just below: parsed later, it
  // would arrive after the thing it configures had already happened.
  //
  // W1 (2026-11-23): the default window is 1920x1080 (outer rect), centred on the
  // primary monitor's work area and shrunk to fit it when the work area is
  // smaller. A 1920x1080 frame does not fit a 1080p screen once the taskbar is
  // taken out, and a window the system has to squeeze or push off-screen is a
  // window whose size nobody chose. A size that is ASKED for is never clamped:
  // --window-size first, then the TF2_NATIVE_WINDOW_SIZE environment variable
  // (every gate exports 1280x720, the size its pixel pins were measured at, so
  // no launch line has to name it). Both pin the size for the run and both keep
  // CW_USEDEFAULT placement, so a pinned run creates exactly the window it
  // created before this change -- only the unpinned default moved.
  constexpr int kDefaultWindowWidth = 1920;
  constexpr int kDefaultWindowHeight = 1080;
  int windowWidth = kDefaultWindowWidth;
  int windowHeight = kDefaultWindowHeight;
  int windowX = CW_USEDEFAULT;
  int windowY = CW_USEDEFAULT;
  const char* windowSizeSource = "default";
  RECT windowWorkArea{};
  bool windowWorkAreaKnown = false;
  bool windowClamped = false;
  // One parser for both spellings, so the flag and the variable cannot disagree
  // on what a valid size is.
  auto parseWindowSize = [](const wchar_t* text, int& parsedWidth, int& parsedHeight) {
    unsigned widthValue = 0;
    unsigned heightValue = 0;
    if (!text || swscanf_s(text, L"%ux%u", &widthValue, &heightValue) != 2 ||
        widthValue < 320u || heightValue < 240u ||
        widthValue > 8192u || heightValue > 8192u) {
      return false;
    }
    parsedWidth = static_cast<int>(widthValue);
    parsedHeight = static_cast<int>(heightValue);
    return true;
  };
  {
    int preCount = 0;
    LPWSTR* preArguments = CommandLineToArgvW(GetCommandLineW(), &preCount);
    for (int i = 1; preArguments && i + 1 < preCount; ++i) {
      if (wcscmp(preArguments[i], L"--window-size") != 0) continue;
      if (!parseWindowSize(preArguments[i + 1], windowWidth, windowHeight)) {
        // Refuse, do not guess: a run that asked for a size and silently got
        // another one would make its captures incomparable without saying so.
        LocalFree(preArguments);
        OutputDebugStringW(L"TF2 Demo Player: --window-size wants WxH (e.g. 1280x720); refusing to guess.\n");
        return 13;
      }
      g_windowSizePinned = true;
      windowSizeSource = "arg";
    }
    if (preArguments) LocalFree(preArguments);
  }
  if (!g_windowSizePinned) {
    // An empty or unset variable is "not asked"; a set one that does not parse is
    // refused exactly like a bad --window-size (exit 13), for the same reason.
    wchar_t envValue[64]{};
    const DWORD envLength = GetEnvironmentVariableW(L"TF2_NATIVE_WINDOW_SIZE", envValue, 64);
    if (envLength > 0) {
      if (envLength >= 64 || !parseWindowSize(envValue, windowWidth, windowHeight)) {
        OutputDebugStringW(L"TF2 Demo Player: TF2_NATIVE_WINDOW_SIZE wants WxH (e.g. 1280x720); refusing to guess.\n");
        return 13;
      }
      g_windowSizePinned = true;
      windowSizeSource = "env";
    }
  }
  if (!g_windowSizePinned) {
    // The process is per-monitor-v2 aware (above), so rcWork is in the same
    // physical pixels CreateWindowExW takes. The primary monitor is where
    // CW_USEDEFAULT would have put the window too.
    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    const POINT primaryOrigin{0, 0};
    HMONITOR primaryMonitor = MonitorFromPoint(primaryOrigin, MONITOR_DEFAULTTOPRIMARY);
    if (primaryMonitor && GetMonitorInfoW(primaryMonitor, &monitorInfo)) {
      windowWorkArea = monitorInfo.rcWork;
      const int workWidth = windowWorkArea.right - windowWorkArea.left;
      const int workHeight = windowWorkArea.bottom - windowWorkArea.top;
      // A work area below the --window-size floor is not believed; the window
      // then keeps 1920x1080 at CW_USEDEFAULT and the trace says why.
      if (workWidth >= 320 && workHeight >= 240) {
        windowWorkAreaKnown = true;
        if (windowWidth > workWidth) { windowWidth = workWidth; windowClamped = true; }
        if (windowHeight > workHeight) { windowHeight = workHeight; windowClamped = true; }
        windowX = windowWorkArea.left + (workWidth - windowWidth) / 2;
        windowY = windowWorkArea.top + (workHeight - windowHeight) / 2;
        if (windowClamped) windowSizeSource = "default-clamped";
      }
    }
  }
  // D2D step 2 (owner 2026-12-03): the shell mode and the startup size have to
  // be known before the window exists, exactly like --window-size above. This
  // pre-scan only answers "does this run ask for D2D" and "is it a scripted
  // capture"; the main argument loop parses the same switch again.
  tf2::native::ShellModeRequest::D2dAsk d2dAsk =
    tf2::native::ShellModeRequest::D2dAsk::Unstated;
  bool legacyRequested = false;
  bool scriptedWindow = false;
  bool scriptedCapture = false;
  {
    int preCount = 0;
    LPWSTR* preArguments = CommandLineToArgvW(GetCommandLineW(), &preCount);
    for (int i = 1; preArguments && i < preCount; ++i) {
      const std::wstring argument = preArguments[i];
      if (argument == L"--hidden-window") scriptedWindow = true;
      if (argument.rfind(L"--capture", 0) == 0) scriptedCapture = true;
      if (argument == L"--ui-shell-legacy") legacyRequested = true;
      if (argument != L"--ui-shell-d2d") continue;
      if (i + 1 >= preCount) {
        LocalFree(preArguments);
        OutputDebugStringW(L"TF2 Demo Player: --ui-shell-d2d needs on or off.\n");
        return 13;
      }
      const std::wstring value = preArguments[i + 1];
      if (value == L"on") {
        d2dAsk = tf2::native::ShellModeRequest::D2dAsk::On;
        ++i;
      } else if (value == L"off") {
        d2dAsk = tf2::native::ShellModeRequest::D2dAsk::Off;
        ++i;
      } else {
        LocalFree(preArguments);
        OutputDebugStringW(L"TF2 Demo Player: --ui-shell-d2d takes on or off and nothing else.\n");
        return 13;
      }
    }
    if (preArguments) LocalFree(preArguments);
  }
  const tf2::native::ShellModeDecision shellMode = tf2::native::resolveShellMode(
    tf2::native::ShellModeRequest{d2dAsk, legacyRequested,
      scriptedWindow, scriptedCapture});
  if (!shellMode.valid) {
    OutputDebugStringW(L"TF2 Demo Player: --ui-shell-d2d and --ui-shell-legacy cannot both be on.\n");
    return 13;
  }
  g_d2dShellMode = shellMode.mode == tf2::native::ShellMode::D2D;
  g_d2dShellModeReason = shellMode.reason;
  HWND window = CreateWindowExW(
    0, className, L"TF2 Demo Player - Native D3D11",
    WS_OVERLAPPEDWINDOW, windowX, windowY, windowWidth, windowHeight,
    nullptr, nullptr, processInstance, nullptr);
  if (!window) return 11;
  g_productWindow = window;
  {
    RAWINPUTDEVICE rawMouse{0x01u, 0x02u, 0u, nullptr};
    RegisterRawInputDevices(&rawMouse, 1u, sizeof(rawMouse));
  }
  if (g_d2dShellMode) applyD2dStartupWindowSize(window);
  {
    RECT createdClient{};
    GetClientRect(window, &createdClient);
    // This line is byte-for-byte what it was before W1; the size's provenance is
    // the separate line below, so no gate parsing "window: created" sees a change.
    traceFmt("window: created outer=%dx%d client=%ldx%ld dpi=%u pinned=%d",
      windowWidth, windowHeight, createdClient.right, createdClient.bottom,
      GetDpiForWindow(window), g_windowSizePinned ? 1 : 0);
    traceFmt("window: size src=%s default=%dx%d work=%ldx%ld clamped=%d placed=%s",
      windowSizeSource, kDefaultWindowWidth, kDefaultWindowHeight,
      windowWorkAreaKnown ? windowWorkArea.right - windowWorkArea.left : 0L,
      windowWorkAreaKnown ? windowWorkArea.bottom - windowWorkArea.top : 0L,
      windowClamped ? 1 : 0, windowX == CW_USEDEFAULT ? "system" : "centred");
  }

  tf2::native::Renderer renderer;
  g_renderer = &renderer;
  // Which settings file to read has to be known *before* it is read, and the main
  // argument loop below runs after that read. So `--settings-file` is taken from a
  // pre-scan here; parsed down there it would arrive after the file had been loaded
  // and would silently do nothing.
  int argumentCount = 0;
  LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
  // T37: the installer lifecycle answers and exits before the settings file is
  // read, before the window exists and before any GPU state is created. An
  // uninstall must not depend on a working adapter, and --version must not
  // depend on a saved tf root.
  if (arguments) {
    LifecycleRequest lifecycle;
    if (parseLifecycleRequest(argumentCount, arguments, &lifecycle)) {
      LocalFree(arguments);
      return runLifecycle(lifecycle);
    }
  }
  if (arguments) {
    for (int i = 1; i < argumentCount; ++i) {
      if (wcscmp(arguments[i], L"--settings-file") == 0) {
        // A flag with no value is refused rather than ignored: falling back to the
        // user's real settings file would make a run that asked to be hermetic read
        // the machine, and nothing in the trace would say so.
        if (i + 1 >= argumentCount) {
          OutputDebugStringW(L"TF2 Demo Player: --settings-file needs a path; refusing to guess.\n");
          return 13;
        }
        tf2::native::setSettingsFileOverride(std::filesystem::path(arguments[++i]));
      } else if (wcscmp(arguments[i], L"--ui-settings-file") == 0) {
        // T51: the same hermeticity rule for ui.ini, which is where [hud] lives.
        // Taken in the same pre-scan and for the same reason: the controller
        // reads it during construction, which happens before the main loop parses
        // arguments.
        if (i + 1 >= argumentCount) {
          OutputDebugStringW(L"TF2 Demo Player: --ui-settings-file needs a path; refusing to guess.\n");
          return 13;
        }
        tf2::native::setUiSettingsFileOverride(std::filesystem::path(arguments[++i]));
      }
    }
  }
  // F0-c: --renderer-resize-selftest answers here, before the settings file is
  // read and before anything needs a tf root or a demo. It reuses the window and
  // the renderer this function already made, so it exercises the same surface a
  // product run does; it does not exercise the product's load path (see the note
  // on runRendererSelftest above).
  if (arguments) {
    bool resizeSelftest = false;
    std::string faultSpec;
    for (int i = 1; i < argumentCount; ++i) {
      if (wcscmp(arguments[i], L"--renderer-resize-selftest") == 0) {
        resizeSelftest = true;
      } else if (wcscmp(arguments[i], L"--renderer-fault") == 0 && i + 1 < argumentCount) {
        faultSpec = narrowAscii(arguments[++i]);
      }
    }
    if (resizeSelftest) {
      // The self-test arms its own surfaces; a fault spec handed to it would be
      // silently dropped, so it is reported as ignored instead.
      const int selftestResult = runRendererSelftest(renderer, window, !faultSpec.empty());
      LocalFree(arguments);
      DestroyWindow(window);
      return selftestResult;
    }
  }
  tf2::native::setUiEnglish(tf2::native::loadUiEnglish());
  tf2::native::setUiTheme(tf2::native::loadUiTheme());
  tf2::native::applyWindowThemeChrome(window, tf2::native::uiTheme());
  auto persistent = tf2::native::loadSettings();
  // AUTOCFG: settings.ini lives beside the executable when that directory is
  // writable, so a portable package keeps its configuration in the software
  // folder. The fallback to %LOCALAPPDATA% is recorded here (the trace is the
  // only place a double-click run can say it).
  traceFmt("settings: path=%s storage=%s",
    tf2::native::settingsPath().u8string().c_str(),
    tf2::native::settingsStorageName(tf2::native::settingsStorage()));
  // SET-1 (wiring for F): an ini that asked for the first-person bundle seeds
  // the runtime here, before the argument loop below -- a flag passed on the
  // command line therefore still wins over the stored value, and a legacy file
  // that never carried the key leaves the compiled default alone.
  {
    tf2::native::SettingsRuntimeBindings settingsStartup;
    settingsStartup.firstPerson = &tf2::native::main_internal::g_cliFirstPerson;
    settingsStartup.gestureLayer = &tf2::native::main_internal::g_cliGestureLayer;
    settingsStartup.footOrientation = &tf2::native::main_internal::g_cliFootOrientation;
    settingsStartup.switchAnimation = &tf2::native::main_internal::g_cliSwitchAnimation;
    settingsStartup.bulletTracer = &tf2::native::main_internal::g_cliBulletTracer;
    tf2::native::applyGivenFeatureSettingsToRuntime(persistent, settingsStartup);
  }
  // T50: the durable camera state, read from the same file. A settings file that
  // does not exist leaves both at their compiled defaults -- which is what makes
  // "--settings-file <new path>" a hermetic run with no bookmarks and the shipped
  // keys, rather than a run that inherits whatever the machine had.
  g_cameraBookmarks.loadFromSettings(tf2::native::settingsPath());
  g_keyBinds.loadFromSettings(tf2::native::settingsPath());
  registerKeybinds(tf2::native::settingsPath());
  tf2::native::NativeUiController nativeUi;
  nativeUi.setTfRoot(persistent.tfRoot);
  g_nativeUi = &nativeUi;
  DragAcceptFiles(window, TRUE);
  // D2D step 2: in D2D mode the legacy controls are not created at all, which is
  // the owner's "retire createNativeUiControls" decision. D2D has been the default
  // since the owner's 2026-12-04 request; --ui-shell-d2d off selects the legacy
  // shell, which still keeps every control it had.
  tf2::native::D2dRuntimeCallbacks d2dCallbacks;
  if (!g_d2dShellMode) {
    createNativeUiControls(window, processInstance);
  } else {
    auto& callbacks = d2dCallbacks;
    callbacks.user = nullptr;
    callbacks.snapshot = &d2dSnapshotCallback;
    callbacks.openFile = &d2dOpenFileCallback;
    callbacks.openRecent = &d2dOpenRecentCallback;
    callbacks.selectRecent = &d2dSelectRecentCallback;
    callbacks.analyzeDemo = &d2dAnalyzeDemoCallback;
    callbacks.toggleMatchAnalysis = [](void*) {
      if (g_launcherImport.load == LauncherLoad::Preparing) return;
      g_launcherImport.analyzeMatch = !g_launcherImport.analyzeMatch;
      if (g_launcherImport.load == LauncherLoad::Results) {
        g_launcherImport.matchStats = g_launcherImport.analyzeMatch && g_d2dDemoSession
          ? tf2::native::buildDemoMatchStats(g_d2dDemoSession->networkSummary)
          : tf2::native::DemoMatchStats{};
      }
    };
    callbacks.matchStats = [](void*) -> const tf2::native::DemoMatchStats* {
      return g_launcherImport.matchStats.valid ? &g_launcherImport.matchStats : nullptr;
    };
    callbacks.matchClassIcon = &tf2::native::mapOverviewClassChip;
    callbacks.cancelImport = &d2dCancelImportCallback;
    callbacks.closeWindow = &d2dCloseWindowCallback;
    callbacks.activateRow = &d2dActivateRowCallback;
    callbacks.playDemo = &d2dPlayDemoCallback;
    // Step 4: the workspace's tracks, banner and player column read their data and
    // write their actions through these five; the shell owns no playback state.
    callbacks.workspaceData = &d2dWorkspaceDataCallback;
    callbacks.seekTick = &d2dSeekTickCallback;
    const auto timelineSettings = tf2::native::settingsPath();
    callbacks.timelineFollow = GetPrivateProfileIntW(L"timeline", L"follow", 1, timelineSettings.c_str()) != 0;
    callbacks.timelineWindowTicks = static_cast<std::int32_t>(
      GetPrivateProfileIntW(L"timeline", L"windowTicks", 0, timelineSettings.c_str()));
    callbacks.setTimelineState = [](void*, bool follow, std::int32_t ticks) {
      const auto file = tf2::native::settingsPath();
      if (file.empty()) return;
      std::error_code error;
      std::filesystem::create_directories(file.parent_path(), error);
      WritePrivateProfileStringW(L"timeline", L"follow", follow ? L"1" : L"0", file.c_str());
      WritePrivateProfileStringW(L"timeline", L"windowTicks", std::to_wstring(ticks).c_str(), file.c_str());
    };
    callbacks.followEntity = &d2dFollowEntityCallback;
    callbacks.reviewAction = &d2dReviewActionCallback;
    callbacks.toggleReview = &d2dToggleReviewCallback;
    callbacks.togglePlayback = &d2dTogglePlaybackCallback;
    callbacks.returnToPlayer = [](HWND playerWindow) {
      if (g_windowSizePinned) return;
      if (IsZoomed(playerWindow)) ShowWindow(playerWindow, SW_RESTORE);
      applyD2dStartupWindowSize(playerWindow);
    };
    callbacks.changeVolume = &d2dChangeVolumeCallback;
    // Task 7: the workspace speed row (slower/faster) is a second caller of the
    // transport's SetSpeed path, not a second source of truth.
    callbacks.changePlaybackSpeed = &d2dChangePlaybackSpeedCallback;
    callbacks.setCameraMode = &d2dSetCameraModeCallback;
    callbacks.toggleOutline = &d2dToggleOutlineCallback;
    callbacks.toggleBroadcast = [](void*) { g_d2dBroadcastEnabled = !g_d2dBroadcastEnabled; };
    callbacks.toggleMap = [](void*) { tf2::native::mapOverviewToggle(); };
    callbacks.toggleSplit = [](void*) {
      if (g_paneSplit) {
        closePopoutWindow(false);
      } else {
        openPopoutWindow(g_productWindow);
      }
    };
    callbacks.openSplitMenu = [](void*, HWND owner) {
      openSplitModeMenu(owner);
    };
    callbacks.openWorkspaceDisplay = [](void*, HWND owner) {
      int deathMode = static_cast<int>(g_workspaceDeathView);
      tf2::native::openWorkspaceDisplayPanel(owner, g_renderer, deathMode, g_stackDamageNumbers);
      if (deathMode >= 1 && deathMode <= 3) {
        g_workspaceDeathView = static_cast<WorkspaceDeathView>(deathMode);
      }
    };
    callbacks.isMatchStatsKey = [](void*, WPARAM key) {
      return hudActionForKey(key) == "ui.matchStats";
    };
    callbacks.openWorkspaceSettings = [](void*, HWND owner) {
      tf2::native::openShortcutSettings(owner, g_keybinds, g_keyBinds, g_renderer, g_nativeUi);
    };
    callbacks.activateAnomaly = &d2dActivateWorkspaceAnomaly;
    callbacks.getEnglish = [](void*) {
      return tf2::native::uiEnglish();
    };
    callbacks.backToPov = [](void*) {
      followQueuePush(tf2::native::FollowAction::BackToPov, -1, g_activePane);
    };
    callbacks.setEnglish = [](void*, bool english) {
      tf2::native::saveUiEnglish(english);
    };
    callbacks.getTheme = [](void*) {
      return tf2::native::uiTheme();
    };
    callbacks.setTheme = [](void*, tf2::native::UiTheme theme) {
      tf2::native::setUiTheme(theme);
      tf2::native::saveUiTheme(theme);
      tf2::native::applyWindowThemeChrome(g_productWindow, theme);
      if (g_popout.window && IsWindow(g_popout.window)) {
        tf2::native::applyWindowThemeChrome(g_popout.window, theme);
      }
    };
    callbacks.openThemeMenu = [](void*, HWND owner) {
      HMENU menu = CreatePopupMenu();
      if (!menu) return;
      const auto current = tf2::native::uiTheme();
      const bool en = tf2::native::uiEnglish();
      for (int i = 0; i < static_cast<int>(tf2::native::UiTheme::Count); ++i) {
        const auto t = static_cast<tf2::native::UiTheme>(i);
        UINT flags = MF_STRING | (t == current ? MF_CHECKED : 0u);
        AppendMenuW(menu, flags, static_cast<UINT_PTR>(100 + i), tf2::native::uiThemeName(t, en));
      }
      POINT pt{};
      GetCursorPos(&pt);
      const UINT picked = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, owner, nullptr);
      DestroyMenu(menu);
      if (picked >= 100u && picked < 100u + static_cast<UINT>(tf2::native::UiTheme::Count)) {
        const auto next = static_cast<tf2::native::UiTheme>(picked - 100u);
        tf2::native::setUiTheme(next);
        tf2::native::saveUiTheme(next);
        tf2::native::applyWindowThemeChrome(g_productWindow, next);
        if (g_popout.window && IsWindow(g_popout.window)) {
          tf2::native::applyWindowThemeChrome(g_popout.window, next);
        }
      }
    };
    g_d2dRuntime.enable(callbacks, window);
  }
  // T54: the logs panel is attached AFTER the argument loop, not here. Attached
  // here it copied the options as they stood -- defaults -- because the loop that
  // fills g_logsPanelOptions runs four hundred lines below: every scripted run
  // reported state=closed script=- and never opened the panel. The first gate run
  // found it (2026-10-22), which is also the first time this tree met a compiler.
  std::filesystem::path commandTfRoot;
  std::filesystem::path commandDemo;
  std::filesystem::path commandModel;
  UINT audioDevice = WAVE_MAPPER;
  bool audioDeviceRejected = false;
  // N21(a2): the distance model the mixer applies. false keeps the shipped
  // (1 - d/2048) curve; true selects the reference 36 u inverse one. A local
  // flag, applied once after the scheduler exists, so the shipped path is a
  // boolean that stays false rather than a different code path.
  bool audioSpatialReference = false;
  bool audioSpatialRejected = false;
  // Test-only capture modes, off by default so the product path keeps the
  // window and the audio device exactly as before:
  //   --hidden-window   create the window and render normally, never show it
  //   --audio-disabled  never call waveOutOpen; events are counted and skipped
  bool hiddenWindow = false;
  bool captureWarp = false;
  bool audioDisabled = false;
  bool startPaused = false;
  bool launcherImport = false;
  bool primaryPaneThirdRequested = false;
  // A capture harness pays for every tick it has to play THROUGH to reach the one
  // it wants: this recording is about 64000 ticks at 66.7 ticks/second, so a
  // frame pinned near the end costs sixteen minutes of wall clock at 1x, and a
  // gate that takes ten of them never finishes. The multiplier changes only how
  // fast the cursor travels -- the captured frame is unchanged, because the
  // cursor is held AT the requested tick and the scene is resolved from the
  // recording rather than accumulated frame by frame.
  double playbackSpeed = 0.0;
  bool playbackSpeedRejected = false;
  std::filesystem::path metricsPath;
  std::filesystem::path captureFramePath;
  // Optional second artefact of the same capture: the frame's world depth as a
  // 16-bit PGM. Its own flag because the picture alone is what most callers
  // want, and a depth plane is two bytes a pixel of extra output.
  std::filesystem::path captureDepthPath;
  bool captureDepthRejected = false;
  // R1: per-pass depth readback. The prefix names the family of PGMs written for
  // ONE capture frame (\<prefix\>-\<index\>-\<pass\>.pgm); it needs --capture-frame
  // for the same reason --capture-depth does, and it never changes the picture.
  std::filesystem::path capturePassDepthPrefix;
  bool capturePassDepthRejected = false;
  // R1b (2026-11-16): the per-range depth probe. Same family shape as the pass
  // probe: a prefix that names the output, a window that keeps the readback small
  // enough to run per draw, and a skip index used only as a negative control.
  std::filesystem::path captureRangeDepthPrefix;
  bool captureRangeRejected = false;
  unsigned captureRangeWindow[4] = {0, 0, 0, 0};
  int captureRangeSkip = -1;
  // T51 acceptance surface. The HUD is a user feature with a picker, but a gate
  // cannot click one, so the same code path is reachable from the command line:
  //   --hud-root DIR          the folder the picker would have returned
  //   --hud-layout REL        the document inside it (discovered when omitted)
  //   --hud-scale N           the scale slider's value, 50..200
  //   --hud-on / --hud-off    the preview checkbox
  //   --hud-reset             the reset button, applied before the frame is drawn
  //   --hud-apply             import and enable, the shape a gate uses
  // A flag with no value is refused with exit 13 rather than defaulted, for the
  // reason the other flags are: a run that asked for one thing and measured
  // another is worse than a run that refused.
  std::filesystem::path hudRoot;
  std::string hudLayout;
  int hudScale = 100;
  bool hudScaleGiven = false;
  bool hudOnGiven = false, hudOn = false;
  bool hudResetRequested = false;
  bool hudApplyRequested = false;
  bool hudArgumentRejected = false;
  bool hudConfigRequested = false;
  // T97: the live readout's two switches, parsed like every other flag so that
  // --strict-args can reject a misspelling and D-23's unrecognized counter sees
  // them. --hud-off is ALSO handled above (it drives the preview checkbox); the
  // boolean here is the one the readout gates on, so "off" means off for both.
  bool hudOffCli = false;
  bool hudLiveCli = false;
  // E9: --hud-minimap. Off in every run that does not pass it, which is every run
  // the pixel gates make: the panel is a new thing to draw, so it must be asked for.
  bool hudMinimapCli = false;
  // H1 (2026-11-23, UI shell design section 7): --hud-broadcast. Same rule: the
  // overlay is new pixels, so a run asks for them or gets none.
  bool hudBroadcastCli = false;
  std::filesystem::path dumpEntityMaterialsPath;
  // D78: -1 is 'not requested'; 0 is the first tick and is a legal request.
  std::int64_t captureTick = -1;
  bool captureTickRejected = false;
  // N27 (2026-11-23): "--capture-sequence <dir> <startTick> <count>" writes one
  // BMP per CONSECUTIVE tick. It reuses the T27 tick hold below: after a frame is
  // requested the playback cursor is pinned to that tick, the capture lands on the
  // following frame, and only then is the next tick armed -- so the sequence is
  // exact ticks and does not depend on machine load. The output is what
  // mf_export_probe --encode-from-disk encodes.
  std::filesystem::path captureSequenceDir;
  std::int64_t captureSequenceStartTick = -1;
  std::int64_t captureSequenceCount = 0;
  std::int64_t captureSequenceIndex = 0;
  bool captureSequenceRejected = false;
  // T50 acceptance driver: a file of camera steps, executed in order. Empty in
  // every ordinary run, which is why the default product path never sees it.
  std::filesystem::path cameraScriptPath;
  bool cameraScriptRejected = false;
  std::optional<bool> cameraInterpOverride;
  bool cameraInterpRejected = false;
  // T71/T72: the review workspace file for this run. Empty in every ordinary
  // run, which is why the default product path never touches one.
  std::filesystem::path workspacePath;
  bool workspaceRejected = false;
  // T52: the outline overlay's command-line state. `--outline on|off` is the
  // toggle the one key press also drives; `--outline-depth xray|tested` is the
  // CONTROL the depth-awareness mutation needs, and it is a separate argument
  // because a run that asked for depth-tested and drew x-ray would otherwise
  // read as a pass.
  bool outlineRequested = false;
  bool outlineGiven = false;
  tf2::native::OverlayDepthMode outlineDepthMode = tf2::native::OverlayDepthMode::XRay;
  bool outlineArgumentRejected = false;
  bool outlineDepthGiven = false;
// T52 (2026-10-23): publish each silhouette's region from the vertices the draw
// consumes instead of from the entity AABB. Off by default: it transforms every
// vertex of every silhouette every frame, which no normal run needs. The gate turns
// it on for the runs whose regions it measures, and asserts extent=1 on the lines.
bool outlineVertexExtent = false;
  // Standalone `--model` skinning contract. The single-model path is a separate
  // contract from the entity-instance path: it uploads one skeleton to b1, so
  // it can and must enable the skinning branch explicitly. Three knobs:
  //   --model-sequence <n>  sample that sequence instead of the identity pose
  //   --model-tick <n>      the tick the standalone model samples at
  //   --model-skinning <0|1> 0 is the control: same matrices, branch disabled
  // The control exists so "bind pose does not deform" is a byte comparison
  // between two runs that differ only in the shader branch, not an assertion.
  std::int32_t modelSequence = -1;
  std::int64_t modelTick = 0;
  bool modelSkinningEnabled = true;
  bool modelArgumentRejected = false;
  // First-person ViewModel. The request is built once, at startup, and cached:
  // the plan forbids rescanning the VPK or re-parsing the MDL per frame.
  //   --viewmodel <path>        a `v_*.mdl`, loose or inside a VPK
  //   --viewmodel-hand <r|l>    which hand's attachment table to prefer
  //   --viewmodel-fov <n>       clamped to 40..120; omitted means the stored
  //                             setting, and the compiled default (90) when there
  //                             is no stored value. `--settings-file` (read by the
  //                             pre-scan near the top of wWinMain) is what makes
  //                             "no stored value" reachable from a gate.
  //   --viewmodel-identity-bones  a diagnostic, not a feature: upload one
  //                             identity matrix per bone so the pass takes its
  //                             skinning branch with a transform that must leave
  //                             the bind pose exactly where it was. Same shape as
  //                             T1's `--model-skinning` pair, and it is the only
  //                             way to show the ViewModel skinning branch runs
  //                             without deforming, since nothing else supplies a
  //                             bone table to this pass.
  //   --viewmodel-render <which> companion (the default) draws the model the
  //                             ViewModel entity's own m_nModelIndex names;
  //                             command draws exactly `--viewmodel` instead.
  //   --viewmodel-weapon-body <on|off>  the static weapon body, the second half
  //                             of the first-person composite: the model the
  //                             weapon entity's own m_iWorldModelIndex names,
  //                             drawn as its own draw request next to the arms.
  //                             `on` is the product default -- drawing it is
  //                             what this round adds; `off` renders the arms
  //                             alone and exists so the two frames can be
  //                             subtracted, which is what makes "the body
  //                             changed the picture" a measurement.
  //   --player-weapon-attach <on|off>  third-person weapon attach: draw each
  //                             player's own held weapon (m_hActiveWeapon ->
  //                             weapon entity -> m_iWorldModelIndex) on that
  //                             player model's weapon_bone attachment, using
  //                             the pose bone frames the animation pass already
  //                             produced. `off` is the product default and the
  //                             A/B baseline: the world pass keeps drawing each
  //                             weapon entity where the demo says it sits, which
  //                             is the frame every existing gate was captured on.
  //                             `on` replaces that standalone instance with the
  //                             held one -- never both, which is why the two
  //                             frames differ by a weapon that moved into a hand.
  //   --viewmodel-weapon-flat-color  draws the weapon body's ranges with no
  //                             texture. It is the body's own control, separate
  //                             from `--viewmodel-flat-color`: the material claim
  //                             is about the body's region, and a control that
  //                             also flattened the hands could not show that the
  //                             hands did not move. Same state as a range whose
  //                             slot failed to resolve, so a fallback and the
  //                             control produce the same picture on purpose.
  //   --viewmodel-weapon-model <path.mdl>  draw this model as the weapon body
  //                             instead of the one the weapon entity names. An
  //                             input override, reported as `override=` on the
  //                             body's material line: the recording's own body
  //                             has two slots on one atlas, so the per-range
  //                             binding claim needs a body whose slots differ.
  //   --viewmodel-weapon-material-slot <n>  bind slot n for EVERY body range,
  //                             mirroring `--viewmodel-material-slot` for the
  //                             arms. It is the body's own input override, and it
  //                             exists because the arms' claim ("each range is
  //                             painted by its own albedo") was only ever made
  //                             about the arms: the body's equivalent was a
  //                             count of the keys it *asked* for. Forcing slot 0
  //                             and slot 1 in turn partitions the body's pixels
  //                             into the ranges that natively use the other slot,
  //                             which is a picture claim instead of a request.
  //                             Reported as `slotOverride=` on the body's
  //                             material line, so an overridden run cannot be
  //                             read as a natural one, and it must move nothing
  //                             outside the body's own coverage.
  //   --viewmodel-weapon-attach <attachment|bone>  where the static weapon body
  //                             rides. `attachment` (the default, and therefore
  //                             the baseline every existing gate was captured on)
  //                             pins the body's own attachment anchor to the arms'
  //                             grip; `bone` ignores that anchor and places the
  //                             body on the arms' `weapon_bone` world frame -- the
  //                             same rigid transform the third-person attach path
  //                             uses. An A/B switch only: the two runs differ by
  //                             that transform and nothing else. The `=` spelling
  //                             is accepted too. A model with no such bone keeps
  //                             the attachment placement and says
  //                             `attachMode=bone-missing`, instead of quietly
  //                             drawing the body at the model origin.
  //   --viewmodel-sequence <n>  an input OVERRIDE, not a feature: use sequence n
  //                             in place of the entity's own m_nSequence. It
  //                             exists because on both pinned recordings the
  //                             ViewModel entity carries sequences 1, 29 and 30
  //                             while the model it names can pose sequence 0 and
  //                             nothing else, so the accepted-pose branch cannot
  //                             be reached by waiting for a tick. Every reading
  //                             line reports `sequenceOverride=`, so an
  //                             overridden run cannot be read as a natural one.
  std::filesystem::path commandViewModel;
  bool viewModelLeftHand = false;
  float viewModelFov = 0.0f;
  bool viewModelFovGiven = false;
  // C2 (2026-11-18): the world FOV used to be reachable only through
  // settings.ini's [renderer] worldFov. --world-fov is the explicit override.
  float worldFovCli = 0.0f;
  bool worldFovGiven = false;
  bool viewModelIdentityBones = false;
  // Off by default, and the default is the point. This flag exists so the
  // accepted-pose path is reachable end to end and a gate can prove it moves the
  // picture; a natural run applies nothing and only reports what it refused.
  //
  // On both pinned recordings, turning it on changes nothing measurable: the
  // entity's sequences (1, 29, 30) are all inside the entity's own model's table
  // but none of them reaches an animation descriptor, so every frame is still
  // refused as `missing` and the bind pose is what gets drawn. Reaching a pose at
  // all on this input needs `--viewmodel-sequence` above.
  bool viewModelApplyAnimation = false;
  // T61: third-person player animation. ON by default since 2026-11-18.
  //
  // The demos this product can play carry no per-player m_nSequence or m_flCycle
  // -- a CTFPlayer entity's animation properties are absent -- so a player body
  // can never pose from server data. What it does instead is pose from its own
  // origin speed through the animation clock, which is what makes a standing
  // Scout breathe and a running one run. The bind pose is not a neutral default:
  // it is a visibly broken body, and the same-tick comparison that decided this
  // (docs/N17-ANIMATION-DEFAULT-2026-11-18.md) shows every visible player in the
  // frame changing pose.
  //
  // `--player-animation off` keeps the old, undriven picture byte for byte, which
  // is what the pre-flip gate baselines and any A/B need. A bare
  // `--player-animation` still means on, because the gates that already spell it
  // that way pass it without a value, and a default change must not silently
  // rewrite what they measure.
  bool playerAnimationEnabled = true;
  // T84: the server-data-driven LAYER on top of T61's idle/moving drive.
  // legacy (the default) keeps the T61 pick and therefore the pre-T84 picture
  // byte for byte; states reads the player entity's own crouch and health
  // properties and layers crouch / crouch-walk / flinch over the movement pick.
  // Kept separate from playerAnimationEnabled so a legacy run can still be
  // traced, and so "the flag is absent" and "the flag says legacy" read the
  // same, which is what makes the byte-identical claim testable.
  bool animationDriveStates = false;
  bool captureAirAnimation = false;
  bool animationDriveArgumentRejected = false;
  // T105-n17 Step 2/3: which sampler the player body uses. Legacy keeps the
  // pre-grid sample, so the default run stays byte-identical; posegrid opts
  // into the bilinear grid sample and the per-bone weight_list gate. Refused
  // rather than defaulted on a typo, for the same reason as --animation-drive.
  tf2::native::AnimationBlendMode animationBlendMode = tf2::native::AnimationBlendMode::Legacy;
  bool animationBlendModeSpecified = false;
  bool animationBlendArgumentRejected = false;
  // T83: third-person weapon attach, OFF by default. Two reasons, and the
  // second decides it. (1) A held weapon REPLACES the standalone instance of the
  // same weapon entity, so switching this on changes the picture of every armed
  // player -- not something a default should do silently. (2) The flag is the
  // A/B control: `off` has to be the frame the existing gates were captured on,
  // or "the two frames differ" measures a default change instead of the attach.
  // Owner 2026-12-03: a third-person player carries a third-person weapon; the
  // attach path is the feature that puts it in the hand, so it is on by default.
  // --player-weapon-attach off stays the A/B baseline for the pixel gates.
  bool playerWeaponAttachEnabled = true;
  bool playerWeaponAttachArgumentRejected = false;
  // A16 (2026-12-02): player cosmetics, ON by default per the owner ruling.
  // The switch lives in main_cli.h as g_cliCosmetics so the draw site, this
  // parser and the startup settings read agree on one value. `--cosmetics on`
  // is an alias of the historical `basic`; `--cosmetics off` keeps the pre-A16
  // picture. `cosmeticsCliGiven` separates "the command line asked" from "the
  // settings file supplied the value" -- only the former makes the exit-save
  // write the key (settings_store.cpp's asked rule).
  // The OFF path enters no cosmetic pre-pass, prints no ledger line, allocates
  // no bone matrix and pushes no draw: the switch is tested at every entry.
  bool cosmeticsCliGiven = false;
  bool cosmeticsArgumentRejected = false;
  std::size_t viewModelBoneLimit = 0;   // 0 = upload the whole table
  // Which model the first-person pass draws.
  //
  // `companion` is the correct path this round exists to build: the model the
  // ViewModel entity's own `m_nModelIndex` names, which on every shipped
  // first-person composite is `models/weapons/c_models/c_<class>_arms.mdl`. That
  // model's own sequence table is what the entity's `m_nSequence` indexes, so
  // drawing it is what makes an accepted sequence a correct pose rather than a
  // coincidence (see viewmodel.h).
  //
  // `command` keeps T2's behaviour -- exactly the `--viewmodel` path -- and is
  // not a legacy switch. It is the product-side negative case: with it the pass
  // draws a model the entity did not name, and the contract must report
  // `modelMismatch` on every such frame. A run under `command` that reported
  // `ok` would mean the proof is not wired, which is a reading no fixture can
  // give because a fixture never reaches the draw path.
  bool viewModelRenderCompanion = true;
  // Negative = "use what the entity said", which is the only value a natural run
  // has. See the `--viewmodel-sequence` parse site for why the override exists.
  std::int32_t viewModelSequenceOverride = -1;
  // The static weapon body: the second half of the first-person composite, the
  // model the weapon entity's own `m_iWorldModelIndex` names. On by default,
  // because drawing it IS the product behaviour this round adds; `off` exists
  // as the A/B control that makes "the body changed the picture" a measured
  // statement instead of a claim. See the `--viewmodel-weapon-body` parse site.
  bool viewModelWeaponBodyEnabled = true;
  // P0 (2026-12-05): the grenade launcher's procedural drum.
  //
  // TF2's grenade launcher is not animated by its sequence: the drum's rotation
  // comes from the two networked tube counters, through the curve in
  // tf_weapon_grenadelauncher.cpp:635-677, and Source inserts it into the barrel
  // bone after the sequence pose is resolved (:679-698 first person, :606-617
  // third person). Nothing upstream of this file can produce it -- the v_ and w_
  // models do not even carry a `procedural_chamber` bone (measured with
  // model_pose_probe), only the c_ weapon body does -- so without this the reel
  // is a static drum for the whole demo.
  //
  // On by default, because it IS the observed behaviour; `off` exists as the
  // A/B control that makes "the drum turned" two bitmaps rather than a claim.
  bool viewModelBarrelEnabled = true;
  // The weapon body's own flat-colour control. Separate from
  // `--viewmodel-flat-color` on purpose: the T14 claim is "the material change is
  // limited to the weapon body", and a switch that also flattened the hands would
  // make the hands move and the claim untestable. Same state as a slot that
  // failed to resolve, so the control and the fallback cannot diverge.
  bool viewModelWeaponFlatColor = false;
  // N18 P2: where the static weapon body rides. `Attachment` is the shipped
  // chain -- the body's attachment anchor through the hand transform, then the
  // placement that pins that anchor to the arms' grip -- and it stays the default
  // so an unmodified run is exactly today's picture. `Bone` replaces it with the
  // arms' own `weapon_bone` world frame, the placement the P1 offline proof says
  // is exact for a rigid body. See the `--viewmodel-weapon-attach` parse site.
  enum class ViewModelWeaponAttachMode { Automatic, Attachment, Bone };
  ViewModelWeaponAttachMode viewModelWeaponAttachMode = ViewModelWeaponAttachMode::Automatic;
  // An INPUT OVERRIDE: draw this model as the body instead of the one the weapon
  // entity's own `m_iWorldModelIndex` names. It exists because the recording's
  // weapon (`c_pro_rifle.mdl`) names two material slots that resolve to the SAME
  // atlas, so "each range uses its own albedo" has no picture to show on it --
  // a gate could only assert a slot count. `c_tfc_sniperrifle.mdl` is a shipped
  // weapon body of the same class whose two slots resolve to two different
  // textures, which is what makes the wrong-slot and missing-texture mutations
  // move pixels rather than only counters. Reported on every material line as
  // `override=`, so an overridden run can never be read as a natural one.
  std::filesystem::path commandWeaponModel;

  // Which material slot the pass binds. Negative = "the slot the drawn mesh
  // names", which is the only value a natural run has.
  //
  // The override exists because the negative cases the task must prove are not
  // reachable on the shipped input: all 36 shipped ViewModels resolve every slot,
  // and the only two `$translucent` slots both sit on meshes the pass does not
  // draw. A run that could only ever exercise slot 0 could not tell "alpha works"
  // from "alpha is never reached", so the override makes the alpha branch
  // reachable -- and every reading line reports `slotOverride=`, so an overridden
  // run cannot be mistaken for a natural one.
  std::int32_t viewModelMaterialSlotOverride = -1;
  // The body's copy of the same override. Negative = each range binds the slot
  // its own descriptor names, which is the only value a natural run has. It is a
  // separate variable on purpose: the two draws share the texture cache but not
  // their material state, so a body-only override must be unable to repaint the
  // hands (T22 measures that with a containment test).
  std::int32_t viewModelWeaponMaterialSlotOverride = -1;
  // Forces one slot into the `MissingMaterial` state before the pass runs, so
  // the fallback branch is reachable. Negative = no injection. See the
  // `--viewmodel-material-missing-slot` parse site for why the input this
  // represents cannot be shipped as a fixture.
  std::int32_t viewModelMaterialMissingSlot = -1;
  // Forces the untinted path: every range is emitted with an empty key, so the
  // pass draws the flat colour and samples nothing.
  //
  // This is the control the pixel claim is measured against, and it is the same
  // state an unresolved slot reaches -- deliberately, because a control that took
  // a different route than the thing it controls would leave "the pixels changed"
  // and "the fallback is stable" as two separate claims about two separate code
  // paths. Here they are the same code path, measured twice.
  bool viewModelFlatColor = false;
  // ---- T2 (2026-10-14): the three advanced-material switches --------------
  // Each effect gets its own on|off pair, and the reason is the pixel claim: a
  // `phong-off` frame and a `phong-on` frame have to differ in exactly one
  // input, and a single combined switch could not tell which of the three moved
  // the picture. `given` is tracked separately from `requested` so an explicit
  // `on` is distinguishable from the material's own answer, exactly as the sky
  // and water switches do.
  bool viewModelPhongGiven = false;
  bool viewModelPhongRequested = true;
  bool viewModelBumpGiven = false;
  bool viewModelBumpRequested = true;
  bool viewModelSelfillumGiven = false;
  bool viewModelSelfillumRequested = true;
  // Diagnostic: treat the drawn ViewModel material as if it declared `$selfillum
  // 1` with a tint, so the selfillum branch is executable on content that does
  // not ask for it. The same shape and the same justification as
  // `--world-env-force`: no ViewModel material on this install was found to
  // declare `$selfillum`, so without this the branch would be compiled, wired,
  // counted and never run -- which is exactly the state the task's rule about
  // "declared is not applied" exists to make visible. Every reading line names
  // the force, so a forced run cannot be mistaken for a natural one.
  bool viewModelSelfillumForce = false;
  // Counted rather than defaulted: an unrecognised value must fail the run,
  // because a gate that asked for `phong off` and got `phong on` would compare
  // a frame with itself and report a difference of zero as a pass.
  int invalidViewModelEffectArgument = 0;
  bool viewModelArgumentRejected = false;
  // C2: --world-fov's own refusal counter; see the check next to the other
  // world-argument refusals.
  bool worldFovArgumentRejected = false;
  // N21: --world-lights on|off. Counted and refused like the FOV above: an A/B
  // whose "off" silently became "on" would compare two copies of one frame.
  bool worldLightsGiven = false;
  bool worldLightsRequested = false;
  bool worldLightsArgumentRejected = false;
  // T105: the 3D skybox switch. Same three-variable shape as the N21 lights
  // switches above: given records that the flag was on the command line,
  // requested is the value it carried, rejected means the value was not on|off
  // and the run must refuse rather than fall back to either side.
  bool worldSky3dGiven = false;
  bool worldSky3dRequested = false;
  bool worldSky3dArgumentRejected = false;
  // CA-04/N18 (task-25): the viewmodel FOV/projection switches. Same
  // three-variable shape as the T105 switches above: given records that the
  // flag was on the command line, requested is the value it carried, rejected
  // means the value was not on|off and the run must refuse rather than fall
  // back to either side. Off is the default AND the value every pinned capture
  // was taken with, so with both off the viewmodel path is branch for branch
  // the one those captures were taken with.
  bool viewModelSourceFovGiven = false;
  bool viewModelSourceFovRequested = false;
  bool viewModelSourceFovArgumentRejected = false;
  bool viewModelUnifiedProjectionGiven = false;
  bool viewModelUnifiedProjectionRequested = false;
  bool viewModelUnifiedProjectionArgumentRejected = false;
  // Moving brush models are extracted only when requested. Interactive playback
  // enables them by default after parsing the command line.
  bool worldDynamicBrushGiven = false;
  bool worldDynamicBrushRequested = false;
  bool worldDynamicBrushArgumentRejected = false;
  // I5 (2026-11-23): the 3D skybox's fog. A valueless switch, like --world-fog, and
  // meaningful only together with it: the sky copies the world's fog numbers rather
  // than carrying its own, because a map has one env_fog_controller and the sky is
  // the same atmosphere seen from a camera moved into a fake distance.
  bool worldSky3dFogGiven = false;
  // T105: --lighting off|basic, the model/prop lighting arm. Same three-variable
  // shape again, and here it matters more than for a world switch: "off" is the
  // arithmetic every pinned capture on this tree was taken with, so a run that
  // asked for off and got basic would silently move a baseline instead of
  // failing.
  bool modelLightingGiven = false;
  bool modelLightingRequested = false;
  // T105/task-37 Half B: the third value. It is a SEPARATE bool rather than a
  // third state of modelLightingRequested because the two are not alternatives:
  // leaf is a strict superset of basic (the global cube stays, the per-leaf
  // override is added on top), so "leaf asked for" has to be able to mean
  // "basic is still on" at the same time. Folding them into one enum here would
  // make the apply block below choose between basic and leaf, which is exactly
  // the mistake the brief rules out: basic has a committed pin and a committed
  // report, and altering what basic draws would make both of them false
  // statements about this tree.
  bool modelLightingLeafRequested = false;
  bool modelLightingArgumentRejected = false;
  // --lighting-trace: no value. It only means something with the arm on, which
  // the refusal below enforces -- a trace with the arm off would render the
  // ordinary frame and could be misread as "the normals are those of the
  // texture".
  bool modelLightingTrace = false;
  // D84-1: default-off capture-frame per-instance digest. Consumed before the
  // C1061-limited argument ladder (D-41), like the other value-less trace flags.
  bool traceInstanceDigest = false;
  // D84-3/X1: default-off tick-pure animation phase. Consumed before the C1061
  // ladder (D-41) like the other value-less flags. OFF: every cycle comes from
  // advanceAnimationClock exactly as before, so no pixel can move.
  bool tickPhasePure = false;
  // Diagnostic: treat the world material as if it declared an env map, so the
  // six-face sampling branch can be run on content that does not ask for it.
  // No installed map's first material declares $envmap -- measured across all
  // 68 maps in this install -- so without this the branch would never execute
  // and a wrong register or a dead sampler in it would go unnoticed. The
  // product's own choice stays material-driven; this only says "run it anyway
  // and print the mode", and the mode is reported either way.
  bool forceWorldEnv = false;
  // T1 (2026-10-13): the skybox and the pvs clip are on by default because both
  // are things the world pass should be doing, and both have an explicit off
  // switch because a gate has to be able to see the two states side by side --
  // "the clip is applied" is only a reading if "the clip is not applied" prints
  // something different.
  bool worldSkyRequested = true;
  bool worldSkyGiven = false;
  // T101: the environment fog is OFF by default -- it is a new pass feature, and
  // a default that changes pixels is a default that has to be argued for. The
  // numbers themselves come from the map's env_fog_controller (displayMap.fog);
  // --fog-start/--fog-end exist so a gate can pin values without editing the map.
  bool worldFogGiven = false;
  // I-23: the rescue batch is ON by default. The off switch exists so one frame
  // can show the refusal fallback and count it; a switch that could not produce
  // the old picture would make the new picture unfalsifiable.
  bool worldAtlasTranslucentRescue = true;
  bool worldFogStartGiven = false;
  bool worldFogEndGiven = false;
  float worldFogStartOverride = 0.0f;
  float worldFogEndOverride = 0.0f;
  // U4 step 2b: --pane-split composes two views of the same demo frame into one
  // window: left half pane 0 (the existing orbit/observer camera), right half
  // pane 1 (--pane1-orbit, or pane 0's camera when it was not given). The demo
  // clock stays shared by design -- this is a viewport/camera split, not a second
  // playback, and the audit table says so.
  // U4 step 3: the second pane opens in FreeLook, so a split without any pane
  // command draws exactly the picture step 2b did (pane 1's orbit pose, written
  // by --pane1-orbit). Selecting the pane and pressing SPACE is what starts
  // feeding it a camera. The latch starts equal so that this initial state is
  // not reported as a mode change on the first frame.
  g_pane1CameraMode.setMode(tf2::native::CameraMode::FreeLook);
  g_pane1ModeApplied = tf2::native::CameraMode::FreeLook;
  bool worldVisClipRequested = true;
  bool worldVisClipGiven = false;
  // T10 diagnostic: the world pass rasterises with back-face culling by
  // default; --no-world-cull turns it off for one capture so the same frame can
  // be drawn culled and unculled and the missing faces attributed to the
  // winding. Same given/requested shape as the sky and vis switches above.
  bool worldCullRequested = true;
  bool worldCullGiven = false;
  bool worldAlphaTestRequested = true;
  bool worldAlphaTestGiven = false;
  // --world-no-alpha-test is the alpha arm of the same attribution the cull flag
  // serves: a pixel the product frame lacks is either a texel the shader cut or a
  // triangle the pass never rasterised, and only a frame drawn with the cutout
  // disabled can say which. task-9 settled all 313 pr600 pixels as cutouts this
  // way. It is read in the cull branch below rather than in a link of its own --
  // this chain already sits at MSVC's block-nesting limit (C1061), and one more
  // link pushed a later diagnostic over it.
  // T11 diagnostic: --world-flat draws the world pass as one flat colour with
  // no texture/lightmap/bump/env sampling, --world-depth draws it as greyscale
  // depth. They separate "the triangle is not there" from "the triangle is
  // there but shaded wrong". Diagnostic only; the product's default is the
  // textured path, and giving both modes is refused rather than silently
  // resolved.
  int worldDebugView = 0;
  int worldDebugViewGiven = 0;
  // T105 negative control: --entity-tint-mutation puts the team tint back on a
  // painted entity mesh. It exists so the gate that guards the fix can be shown
  // going RED with the defect present rather than only green with it gone; the
  // product's default is the fixed path, and the trace prints mutation=1 so a
  // green run cannot be mistaken for a run where the control never fired.
  bool entityTintMutation = false;
  // T105 draw stage: --entity-bind-pose-mutation draws every player mesh with identity
  // bone matrices. The offline arithmetic says the scout's bind-pose soup holds no slab
  // (7814 triangles, longest edge 5.69 map units, every mesh bbox sane), so the wedge
  // over the chest is either geometry that range does not describe or motion that range
  // does not show. Withholding the matrices is the one experiment that tells them apart.
  bool entityBindPoseMutation = false;
  // T105 B: one line per fetched material with the VTF's format, dimensions,
  // chosen mip, the byte counts on both sides of the fill and a checksum of the
  // tile against a re-run of the same decode + downscale. Off by default because
  // it decodes each material's VTF a second time, which no normal capture needs.
  bool worldTileFillTrace = false;
  // T59 diagnostic: paint the untiled (flat-fallback) vertices magenta so the
  // refused set is countable in pixels. Separate from worldDebugView because it
  // moves the vertex colours, not the pixel shader.
  int worldRefusedMask = 0;
  int worldRefusedMaskGiven = 0;
  int invalidWorldDebugArgument = 0;
  // T21: emit one chain record per sampled screen point on the captured frame.
  // Off by default: a per-face trace is a diagnostic, and a normal run's trace
  // should not carry 24 lines nobody asked for.
  bool worldFaceTraceRequested = false;
  // task-35: opt-in anomaly tick audit. Diagnostic only -- it emits its own
  // 'tick-audit:' trace rows after the demo scan and touches no gate, no exit
  // code and no captured frame.
  bool demoTickAuditRequested = false;
  // I3 (2026-11-23): forces the analysis scan on a scripted run. An interactive run
  // scans by default (see analysisScanEnabled at the load site); scripted runs keep the
  // old cost unless they ask, because the gate demos are large and their runners assert
  // on how long a load takes.
  bool analysisScanRequested = false;
  // I3b (design section 9.1): a scripted click on the analysis screen's result list.
  // 0-based, matching UiResultRow::index; -1 means no click was asked for.
  int resultsSelectCli = -1;
  // N05 step 3: ask the renderer to take the clip-space position out of the
  // vertex stage of the isolated draw. Separate from the face trace because it
  // is a different instrument: the face trace predicts a screen point from the
  // same matrix on the CPU, and this reads what the GPU produced with that
  // matrix, so the two together can say whether they agree.
  bool worldClipCaptureRequested = false;
  // T26: the screen points the empty-pixel trace names, as "x,y;x,y;...". They
  // come from the accounting mask rather than from a fixed grid: the point of
  // the trace is to name the face under a pixel the frame does not fill.
  std::vector<std::pair<int, int>> worldHoleTracePoints;
  int invalidWorldHoleTraceArgument = 0;
  // E5/F1-5: the face trace's fixed 28 points are useful for the visual
  // baseline, but a black-pixel finding names six specific pixels. This
  // override lets a run ask for those pixels without removing the fixed set.
  std::vector<std::pair<int, int>> worldFaceTracePoints;
  int invalidWorldFaceTraceArgument = 0;
  // T2 (2026-10-14): the water surface follows the same shape as T1's two
  // switches -- on by default, with an explicit off switch -- for the same
  // reason: "the water is drawn" is only a reading if "the water is not drawn"
  // prints something different, and the pixel claim in
  // world-material-effects-check.sh compares those two frames.
  bool worldWaterRequested = true;
  bool worldWaterGiven = false;
  // Counted rather than guessed at: `--world-water` with no value or with an
  // unrecognised one must fail the run instead of falling back to the default,
  // because a gate that asks for water-off and gets water-on has compared the
  // same frame twice and called it a difference.
  int invalidWorldWaterArgument = 0;
  // ---- T12 (2026-10-18): the terrain blend's two diagnostic switches ------
  // The task asks for terrain on/off/repeat frames and for a proof that the
  // difference lands in the terrain region rather than only in the counters.
  // Neither half is measurable without a switch that turns the feature off and
  // a frame that contains the terrain and nothing else, so both are switches
  // here rather than edits to a temporary build.
  bool worldBlendRequested = true;
  bool worldBlendGiven = false;
  int invalidWorldBlendArgument = 0;
  // all | terrain | sky | none. `none` is not a convenience: it is how the gate
  // measures the background colour of its own camera instead of assuming one,
  // and the terrain mask is `terrain` minus `none` pixel by pixel. T26 adds
  // `sky`: the BSP's sky-brush polygons, through the same camera and transform,
  // which is what turns "this pixel is empty" into "this pixel is the map's
  // sky" without guessing from a colour.
  enum class WorldGeometryFilter { All, Terrain, Sky, Skipped, None };
  WorldGeometryFilter worldGeometry = WorldGeometryFilter::All;
  // Diagnostic (W-1 step 2): parse with the displacement reversal disabled.
  // Scanned before the argument chain so that chain's nesting depth is unchanged
  // (adding one more else-if there hits C1061 on this compiler).
  bool worldKeepMapWinding = false;
  // Task-9: the displacement reversal is off by default now -- the four-pose
  // measurement in bsp_map.cpp's verdict comment is why. This switch brings it
  // back for an A/B; same pre-scan as the flag above, same C1061 reason.
  bool worldFlipDispWinding = false;
  for (int keepWindingArg = 1; keepWindingArg < argumentCount; ++keepWindingArg) {
    if (wcscmp(arguments[keepWindingArg], L"--world-keep-map-winding") == 0) worldKeepMapWinding = true;
    if (wcscmp(arguments[keepWindingArg], L"--world-flip-disp-winding") == 0) worldFlipDispWinding = true;
  }
  // D-21 Step 28 (2026-12-01), owner ruling: read-only skipped-face diagnostic.
  // Both switches are pre-scanned for the same C1061 reason the two flags above
  // are. --world-hole-classify is the ONLY caller that passes
  // collectSkippedForAudit=true to BspParser::parse; every other run takes the
  // parse it took before the parameter existed. --world-prop-id selects the
  // renderer's prop-id view and its instance filter; it writes no product pixel
  // when absent.
  bool worldHoleClassifyRequested = false;
  for (int diagnosticArg = 1; diagnosticArg < argumentCount; ++diagnosticArg) {
    if (wcscmp(arguments[diagnosticArg], L"--world-hole-classify") == 0) {
      worldHoleClassifyRequested = true;
    }
    if (wcscmp(arguments[diagnosticArg], L"--world-prop-id") == 0) {
      ++worldDebugViewGiven;
      worldDebugView = tf2::native::kWorldDebugViewPropId;
    }
  }
  // M4 gate: brush-model classes to draw for one run, on top of the static whitelist.
  // Scanned before the argument chain for the same C1061 reason as the flag above.
  std::vector<std::string> worldExtraStaticClasses;
  for (int allowClassArg = 1; allowClassArg + 1 < argumentCount; ++allowClassArg) {
    if (wcscmp(arguments[allowClassArg], L"--world-allow-class") != 0) continue;
    std::string allowClass;
    for (const wchar_t* ch = arguments[allowClassArg + 1]; *ch != 0 && *ch < 128; ++ch)
      allowClass.push_back(static_cast<char>(*ch));
    if (!allowClass.empty()) worldExtraStaticClasses.push_back(allowClass);
  }
  bool worldIsolationRequested = false;
  long isolatedTriangle = -1;
  int invalidWorldGeometryArgument = 0;
  // T17: the lightmap A/B. The product had no way to draw the world with the
  // lightmap term removed, so "this surface is dark because its lightmap is
  // dark" was not a measurable statement. The switch changes one constant, not
  // the geometry or the materials.
  bool worldLightmapGiven = false;
  bool worldLightmapRequested = true;
  int invalidWorldLightmapArgument = 0;
  // ---- T24 (2026-10-19): one semantic at a time --------------------------
  // The three pass-level lighting controls used to be reachable only through
  // `--quality standard`, which flips eight fields at once (dynamic lighting,
  // shadows, bump, specular, water reflection, skybox, mip bias, anisotropy).
  // A capture from that switch cannot attribute a pixel to one semantic, so
  // each of the three gets its own on/off pair. They set exactly one field and
  // leave the preset label alone; the trace prints requested and effective
  // separately, so a switch that was asked for and did not reach the constant
  // buffer is a reading rather than a silent no-op.
  bool worldDynamicLightGiven = false;
  bool worldDynamicLightRequested = false;
  bool worldSpecularGiven = false;
  bool worldSpecularRequested = false;
  bool worldBumpGiven = false;
  bool worldBumpRequested = false;
  // The bump branch's diagnostic texture. Not an on/off pair: the reference
  // frame's slot owner declares no $bumpmap, so the only way to measure the
  // branch's pixels is to name one. Empty means "whatever the material says".
  std::wstring worldBumpTextureOverride;
  // T27: three switches, one per semantic, plus the detail branch's diagnostic
  // texture. `worldBump2Given` is only meaningful with `--world-material-bump
  // on` (layer 2's normal is blended into layer 1's, so there is nothing to
  // blend toward without it), and the trace prints both so a frame that asked
  // for bump2 alone is a reading rather than a silent no-op.
  bool worldMaterialBumpGiven = false;
  bool worldMaterialBumpRequested = false;
  bool worldBump2Given = false;
  bool worldBump2Requested = false;
  bool worldDetailGiven = false;
  bool worldDetailRequested = false;
  std::wstring worldDetailTextureOverride;
  // T27: `$bumpmap2`'s diagnostic texture. 4 of this map's 5 $bumpmap2
  // materials declare `$ssbump` (refused by name, and rightly) and the fifth is
  // under the map, so without an override the layer has no visible pixel and the
  // gate could only measure a counter. The override replaces the TEXELS; the
  // blend weight stays the material's own vertex alpha, which is the part of
  // this semantic the material owns.
  std::wstring worldBump2TextureOverride;
  int invalidWorldLightingArgument = 0;
  // The flags T50, T51, T52, T53 and T54 added. They are not in the chain
  // below for one measured reason: an else-if chain this long stops compiling
  // (MSVC C1061, hit the first time all five branches were merged -- 128 arms).
  // The chain is a pure dispatch over mutually exclusive flags, so moving a
  // group of arms into a function changes no behaviour: order never decided
  // anything, and "this argument was mine" is now the return value.
  tf2::native::main_internal::CliParseEnv cliEnv{
      persistent,
      g_logsPanelOptions.openAtStartup,
      g_logsPanelOptions.url,
      g_logsPanelOptions.url2,
      g_logsPanelOptions.width,
      g_logsPanelOptions.userData,
      g_logsPanelOptions.script,
      g_logsPanelOptions.pumpMilliseconds,
      g_logsPanelOptions.measureFrames,
      g_logsPanelArgumentRejected,
      playbackSpeed,
      playbackSpeedRejected,
      outlineRequested,
      outlineGiven,
      outlineDepthMode,
      outlineDepthGiven,
      outlineArgumentRejected,
      outlineVertexExtent,
      cameraScriptPath,
      cameraScriptRejected,
      hudRoot,
      hudLayout,
      hudScale,
      hudScaleGiven,
      hudConfigRequested,
      hudArgumentRejected,
      hudOnGiven,
      hudOn,
      hudOffCli,
      hudLiveCli,
      hudMinimapCli,
      hudBroadcastCli,
      hudResetRequested,
      hudApplyRequested,
      g_hudTextTest,
      entityTintMutation,
      worldTileFillTrace,
      entityBindPoseMutation,
      playerAnimationEnabled,
      animationBlendMode,
      animationBlendModeSpecified,
      animationBlendArgumentRejected,
      narrowAscii};
  const auto parseFeatureArgument = [&](int& i) -> bool {
    return tf2::native::main_internal::dispatchFeatureSwitch(cliEnv, arguments, argumentCount, i);
  };
  // D-23 (2026-11-07): the argument loop below drops a switch it does not know,
  // in silence, and the run continues with a configuration nobody asked for. Two
  // gates in this wave were written that way -- one asked for
  // `--no-player-animation`, which this product has never had, and one passed a
  // bare `--player-weapon-attach`, which the product refuses (main.cpp:2821-2825)
  // -- and both runs then measured something other than what their script said,
  // with nothing in the output to show it. The default stays "ignore and keep
  // going": verify-all.sh drives scripts that carry spellings this loop never
  // sees, and refusing them would break runs that are not about arguments. What
  // changes is that the count, the first name and the list are now in the trace,
  // and that --strict-args turns that same list into a refusal.
  //
  // The list is capped at 16 because a trace line is a reading, not a dump of
  // argv; the cap is written into the line as ",...+N more" rather than applied
  // in silence, for the same reason every other truncated reading in this file
  // says it was truncated.
  std::vector<std::wstring> unrecognizedArguments;
  bool strictArguments = false;
  // Owner 2026-11-26 19:45: the two texture knobs. Parsed where they appear and
  // applied after the loop: --quality assigns the whole RenderSettings from a
  // preset, so a switch that wrote its field inline would lose to a --quality that
  // came later on the same command line. The values are the defaults here and stay
  // that way unless the switch is given.
  bool textureMipBiasGiven = false;
  bool legacyQualityGiven = false;
  int textureMipBiasValue = 2;
  bool textureAtlasMaxGiven = false;
  int textureAtlasMaxValue = 512;
  // D-33b: the plan's byte budget, forced by --texture-budget-mib. 0 means
  // "derive it from the adapter" (Renderer::atlasBudgetBytes); it is a run-scope
  // number, not a saved settings key, because it prices this run's plan rather
  // than describing a picture somebody wants back.
  bool textureBudgetMibGiven = false;
  int textureBudgetMibValue = 0;
  #include "main_cli_parse.h"
  // G8 (N18 viewmodel latch): allow TF2_NATIVE_VIEWMODEL_PATH to opt into
  // first-person viewmodel drawing without adding a CLI switch (C1061).
  // Explicit --viewmodel always wins so A/B CLI runs never read the env path;
  // unset or empty leaves commandViewModel and viewModelApplyAnimation at
  // their defaults so the baseline frame is byte-for-byte unchanged.
  if (commandViewModel.empty()) {
    static const std::wstring envViewModelPath = [] {
      wchar_t* raw = nullptr;
      std::size_t length = 0;
      if (_wdupenv_s(&raw, &length, L"TF2_NATIVE_VIEWMODEL_PATH") != 0
          || raw == nullptr) {
        return std::wstring();
      }
      std::wstring value(raw);
      std::free(raw);
      return value;
    }();
    if (!envViewModelPath.empty()) {
      commandViewModel = envViewModelPath;
      viewModelApplyAnimation = true;
    }
  }
  // --first-person on: the same latch, without a model the caller has to name.
  // The pass draws the ViewModel ENTITY's own model (--viewmodel-render companion
  // is the default), so the path below is only the switch that opens the pass: it
  // names no file, its request reports `viewmodel was not found`, and if the
  // entity's model cannot be drawn either the pass draws nothing rather than some
  // other class's arms. An explicit --viewmodel (or the env path) still wins.
  tf2::native::main_internal::g_cliExplicitViewModel = !commandViewModel.empty();
  const bool useFirstPersonEntityModel =
    commandViewModel.empty() && tf2::native::main_internal::g_cliFirstPerson;
  if (useFirstPersonEntityModel) {
    commandViewModel = L"models/weapons/c_models/first_person_entity_model.mdl";
    viewModelApplyAnimation = true;
    traceFmt("viewmodel: first-person on (entity model, animation applied, held off-player)");
  }
  // D-23: printed unconditionally, including the zero case, so that "the loop
  // recognised the argument" and "the trace lost the line" cannot look alike.
  // The first name is repeated outside the list because the list is capped; a
  // reader that only wants to know WHICH switch it was should not have to parse
  // a joined string.
  char unrecognizedNames[512];
  unrecognizedNames[0] = '\0';
  {
    std::size_t offset = 0;
    const std::size_t listed = unrecognizedArguments.size() < 16
      ? unrecognizedArguments.size() : 16;
    for (std::size_t i = 0; i < listed; ++i) {
      const std::string name = narrowAscii(unrecognizedArguments[i].c_str());
      const int written = std::snprintf(unrecognizedNames + offset,
        sizeof(unrecognizedNames) - offset, "%s%s", i == 0 ? "" : ",", name.c_str());
      if (written <= 0) break;
      offset += static_cast<std::size_t>(written);
      if (offset >= sizeof(unrecognizedNames)) {
        offset = sizeof(unrecognizedNames) - 1;
        break;
      }
    }
    if (unrecognizedArguments.size() > listed
        && offset + 24 < sizeof(unrecognizedNames)) {
      std::snprintf(unrecognizedNames + offset, sizeof(unrecognizedNames) - offset,
        ",...+%zu more", unrecognizedArguments.size() - listed);
    }
    if (unrecognizedNames[0] == '\0') {
      std::snprintf(unrecognizedNames, sizeof(unrecognizedNames), "-");
    }
  }
  const std::string firstUnrecognized = unrecognizedArguments.empty()
    ? std::string("-") : narrowAscii(unrecognizedArguments.front().c_str());
  traceFmt("args: unrecognized=%zu first=%s all=%s",
    unrecognizedArguments.size(), firstUnrecognized.c_str(), unrecognizedNames);
  if (strictArguments && !unrecognizedArguments.empty()) {
    // D-23: 2, not 13. Every rejection above returns 13 -- "the product refused a
    // value it understood". This one is different in kind: the caller asked for
    // strictness, so the command line it wrote is not the command line the
    // product would have run. A script must be able to tell that apart from a bad
    // setting value, and the name has to be in the message: the typo is the point.
    std::fprintf(stderr,
      "TF2 Demo Player: unrecognized argument(s) refused by --strict-args: %s\n",
      unrecognizedNames);
    std::fflush(stderr);
    return 2;
  }
  // T105: a switch that starts with `--` and was not recognised is refused, named
  // and fatal. This product has always tolerated extra arguments (D-23 records
  // them and draws on) and that leniency has a cost that was paid in evidence:
  // the T105 defect pass wrote `--world-flat=1` -- the form that takes a value --
  // against a switch that takes none, and the product drew four frames that were
  // byte-identical across "four diagnostic modes" without saying a word. A
  // switch nobody parsed is a measurement nobody took, so a run that asks for one
  // now stops here instead of producing a picture of the wrong thing. The name is
  // in the message because the typo is the point.
  // MSVC counts block depth, and this function is already at the limit (C1061),
  // so the refusal is spelled without a scope of its own.
  std::wstring firstUnknownSwitch;
  std::size_t unknownSwitchCount = 0;
  for (const auto& unknownArgument : unrecognizedArguments) {
    if (unknownArgument.rfind(L"--", 0) != 0) continue;
    if (unknownSwitchCount == 0) firstUnknownSwitch = unknownArgument;
    ++unknownSwitchCount;
  }
  if (unknownSwitchCount > 0) {
    const std::string namedSwitch = narrowAscii(firstUnknownSwitch.c_str());
    traceFmt("args: refused switch count=%zu first=%s", unknownSwitchCount, namedSwitch.c_str());
    OutputDebugStringW((L"TF2 Demo Player: unrecognized switch refused: " + firstUnknownSwitch
      + L" (the product does not have that switch; a run asked for it would draw"
      L" through the default path and read as a measurement)\n").c_str());
    return 13;
  }
  if (tf2::native::main_internal::g_cliAuditMapsDirRejected) {
    traceFmt("args: refused --audit-maps-dir missing or empty value");
    return 13;
  }
  if (!tf2::native::main_internal::g_cliAuditMapsDir.empty()) {
    return tf2::native::main_internal::runAuditMapsDirectory(
      tf2::native::main_internal::g_cliAuditMapsDir, commandTfRoot);
  }
  // Owner 2026-11-26 19:45: the two texture knobs land here -- after every arm that
  // can replace RenderSettings wholesale (--quality) and before anything reads the
  // settings -- so the value is the one the command line asked for regardless of the
  // order the switches appeared in. A run with neither switch emits no new trace
  // line, so its trace and its frames stay the ones the pinned captures were made
  // with.
  if (textureMipBiasGiven) {
    persistent.render.textureMipBias = textureMipBiasValue;
    // Recorded separately from the value: the exit-time save writes a key only when
    // the run asked for it, and "asked" cannot be recovered from the number (the
    // Standard preset writes 0 into the same field).
    persistent.textureMipBiasGiven = true;
    traceFmt("texture: mipBias=%d source=--texture-mip-bias preset=%s",
      persistent.render.textureMipBias,
      tf2::native::qualityPresetName(persistent.render.preset));
  }
  if (textureAtlasMaxGiven) {
    persistent.render.textureAtlasMax = textureAtlasMaxValue;
    persistent.textureAtlasMaxGiven = true;
    traceFmt("texture: atlasMax=%d source=--texture-atlas-max",
      persistent.render.textureAtlasMax);
  }
  // T52: the outline takes the overlay slot at startup, before anything can draw.
  // kUiPlay/F12 can then only change the FLAG; ownership is what makes "who is
  // driving the overlay" a field rather than an assumption. Applied AFTER the
  // argument loop so the command line can override the stored value, and "no
  // --outline given" keeps the stored one -- a run that was asked for off and
  // drew on must be distinguishable from a run with a stale ini.
  g_overlayToggle.acquire(tf2::native::OverlaySlotOwner::Outline);
  g_overlayToggle.setStartupDefault(outlineGiven ? outlineRequested : persistent.render.outlineEnabled);
  if (!outlineDepthGiven) {
    outlineDepthMode = persistent.render.outlineDepthTested
      ? tf2::native::OverlayDepthMode::DepthTested : tf2::native::OverlayDepthMode::XRay;
  }
  // The world's cutout bit is baked into the vertex buffer when the geometry is
  // uploaded, so this arm has to be stated once, before the map loads -- beside
  // the per-frame cull switch it would arrive after every vertex was already
  // marked. --world-no-alpha-test is for attribution, not for a live toggle.
  {
    const bool alphaTestEnabled = worldAlphaTestGiven ? worldAlphaTestRequested : true;
    renderer.setWorldAlphaTest(alphaTestEnabled);
    traceFmt("args: world alpha test=%d", alphaTestEnabled ? 1 : 0);
    traceFmt("args: world show own body=%d", g_worldShowOwnBody ? 1 : 0);
  }
  if (worldDebugViewGiven > 1) ++invalidWorldDebugArgument;
  if (worldRefusedMaskGiven > 1) ++invalidWorldDebugArgument;
  if (audioDeviceRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --audio-device; default device not used.\n");
    return 13;
  }
  if (audioSpatialRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --audio-spatial; expected 'linear' or 'reference'.\n");
    return 13;
  }
  if (captureTickRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --capture-tick; refusing to guess a tick.\n");
    return 13;
  }
  if (animationDriveArgumentRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --animation-drive; expected 'states' or 'legacy'.\n");
    return 13;
  }
  if (animationBlendArgumentRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --animation-blend; expected 'posegrid' or 'legacy'.\n");
    return 13;
  }
  if (!captureDepthPath.empty() && captureFramePath.empty()) {
    // A depth plane belongs to a frame. Asking for one without the picture would
    // write nothing and exit 0, and a gate that forgot --capture-frame would
    // read that absence as "the flag is ignored" instead of as its own mistake.
    captureDepthRejected = true;
  }
  if (captureDepthRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --capture-depth; it needs a path and a --capture-frame.\n");
    return 13;
  }
  if (!capturePassDepthPrefix.empty() && captureFramePath.empty()) {
    // Same rule as the depth plane above: a pass family is an account of ONE
    // frame's depth, so without that frame it would write nothing and exit 0.
    capturePassDepthRejected = true;
  }
  if (capturePassDepthRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --capture-pass-depth; it needs a prefix and a --capture-frame.\n");
    return 13;
  }
  if (!captureRangeDepthPrefix.empty() && captureFramePath.empty()) {
    // R1b: the range family is a per-draw account of ONE frame's depth, so like
    // the pass family it must be refused rather than silently write nothing.
    captureRangeRejected = true;
  }
  if (captureRangeRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --capture-range-depth family; it needs a prefix "
      L"and a --capture-frame (the window is x,y,width,height, the skip a drawn-range index).\n");
    return 13;
  }
  if (!captureSequenceDir.empty() && !captureFramePath.empty()) {
    // N27: one armed tick can only write one picture. Mixing the sequence with a
    // single-frame capture would make the product decide which one wins, so it is
    // a refusal instead of a priority rule.
    captureSequenceRejected = true;
  }
  if (!captureSequenceDir.empty() && captureTick >= 0) {
    // Same reason: --capture-tick names one tick and the sequence names all of
    // them from <startTick>. Two answers to the same question is a refusal.
    captureSequenceRejected = true;
  }
  if (captureSequenceRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --capture-sequence; it needs <dir> <startTick> <count> "
      L"and cannot be combined with --capture-frame or --capture-tick.\n");
    return 13;
  }
  if (cameraInterpRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --camera-interp; use on or off.\n");
    return 13;
  }
  if (cameraScriptRejected) {
    OutputDebugStringW(L"TF2 Demo Player: --camera-script needs a path.\n");
    return 13;
  }
  if (workspaceRejected) {
    OutputDebugStringW(L"TF2 Demo Player: --workspace needs a path.\n");
    return 13;
  }
  if (hudArgumentRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --hud-root/--hud-layout/--hud-scale; refusing to guess.\n");
    return 13;
  }
  if (playbackSpeedRejected) {
    // Same rule: a typo that quietly fell back to 1x would turn a bounded capture
    // run into a sixteen-minute one and the harness would read the timeout as
    // "the feature is broken".
    OutputDebugStringW(L"TF2 Demo Player: invalid --playback-speed; expected a positive multiplier.\n");
    return 13;
  }
  if (outlineArgumentRejected) {
    // Same rule as --world-water: a typo that fell back to `on` or to x-ray
    // would make two frames that were meant to differ identical, and the gate
    // would report "no difference" as a pass.
    OutputDebugStringW(L"TF2 Demo Player: invalid --outline/--outline-depth; --outline takes on|off, --outline-depth takes xray|tested.\n");
    return 13;
  }
  if (playerWeaponAttachArgumentRejected) {
    // Same rule as --outline: a value that fell back to a mode the caller did not
    // ask for would make an on/off A/B pair identical.
    OutputDebugStringW(L"TF2 Demo Player: invalid --player-weapon-attach; it takes on|off.\n");
    return 13;
  }

  if (modelArgumentRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --model-sequence/--model-tick/--model-skinning; refusing to guess.\n");
    return 13;
  }
  if (viewModelArgumentRejected) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --viewmodel/--viewmodel-hand/--viewmodel-fov/--viewmodel-render/--viewmodel-weapon-body/--viewmodel-weapon-attach/--viewmodel-sequence; refusing to guess.\n");
    return 13;
  }
  if (g_logsPanelArgumentRejected) {
    // T54: a rejected argument is a refusal, not a default. A gate that asked
    // for a width and got one the parser invented would measure the inventor.
    OutputDebugStringW(L"TF2 Demo Player: invalid --logstf-width/--logstf-pump-ms; refusing to guess.\n");
    return 13;
  }
  // T54: now that the logstf arguments have been read, attach the panel. Creating
  // its controls is not creating a browser -- the WebView2 object exists only
  // after a URL is imported, which is what makes "an empty panel fetches nothing"
  // true of the product and not only of the controller the probe drives.
  //
  // Anything added between the window's creation and this line that calls
  // logsPanelLayout/Mouse/Command is a silent no-op: those functions return
  // early while g_controller is null. That is the correct behaviour during
  // creation, and it is also why this attach point -- not the earlier one -- is
  // where the options become real.
  tf2::native::logsPanelAttach(window, processInstance, g_logsPanelOptions);
  if (invalidWorldWaterArgument) {
    // T2 (2026-10-14): `--world-water` takes on|off and nothing else. Refusing
    // rather than defaulting matters because the pixel claim compares a water-on
    // frame against a water-off frame; a run that was asked for off and drew on
    // would compare a frame with itself and report no difference.
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-water; it takes on or off and nothing else.\n");
    return 13;
  }
  if (invalidWorldDebugArgument) {
    // T11 diagnostic: --world-flat and --world-depth are two answers to the
    // same question and a run may state one. Asking for both would make the
    // capture's meaning depend on argument order, so it is refused.
    OutputDebugStringW(L"TF2 Demo Player: --world-flat and --world-depth cannot be combined.\n");
    return 13;
  }
  if (invalidWorldBlendArgument) {
    // T12 (2026-10-18): same rule, same reason. The terrain on/off pair is the
    // only evidence that the second layer reaches a pixel, so a typo that fell
    // back to `on` would silently produce two identical frames and a gate that
    // reported "no difference" as a pass.
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-blend; it takes on or off and nothing else.\n");
    return 13;
  }
  if (invalidWorldLightmapArgument) {
    // T17: same rule. A typo that fell back to `on` would make the lightmap A/B
    // two copies of one frame and read as "the lightmap changes nothing".
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-lightmap; it takes on or off and nothing else.\n");
    return 13;
  }
  if (invalidWorldLightingArgument) {
    // T24: same rule, and here it decides whether the A/B means anything. A
    // typo that fell back to `off` would produce two copies of the baseline and
    // the gate would report "this semantic changes no pixel" as a measurement.
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-dynamic-light/--world-specular/--world-bump/"
      L"--world-material-bump/--world-bump2/--world-detail; each takes on or off and nothing else.\n");
    return 13;
  }
  // Applied after the argument loop and after normalize(), so an override is
  // the last word on its own field and nothing else. `--quality standard`
  // followed by `--world-bump off` is a valid A/B: the preset sets the other
  // seven fields, the switch removes this one.
  if (worldDynamicLightGiven) persistent.render.dynamicLighting = worldDynamicLightRequested;
  if (worldLightsGiven) persistent.render.worldLights = worldLightsRequested;
  if (worldSky3dGiven) persistent.render.worldSky3d = worldSky3dRequested;
  // CA-04/N18 (task-25): applied here, after normalize(), for the reason the
  // block above gives. Both default to false, which is the value every pinned
  // capture was taken with: with them false the renderer takes the pre-change
  // branch (vertical FOV as given, historical per-pass near/far).
  if (viewModelSourceFovGiven) persistent.render.viewModelSourceFov = viewModelSourceFovRequested;
  if (viewModelUnifiedProjectionGiven) {
    persistent.render.viewModelUnifiedProjection = viewModelUnifiedProjectionRequested;
  }
  // T105: the model lighting switch, and its trace. The trace is stored AFTER
  // the arm because it only has a meaning with the arm on -- the refusal below
  // forbids the combination, so this assignment cannot produce a trace of a
  // frame that was not lit.
  if (modelLightingGiven) {
    // Three values, two flags: leaf implies basic (so the global cube, the sun
    // and every "basic is on" test keep working) and then adds the per-leaf
    // override on top. off is the only value that turns basic off.
    if (modelLightingLeafRequested) {
      persistent.render.modelLighting = tf2::native::RenderSettings::ModelLightingMode::Leaf;
    } else {
      persistent.render.modelLighting = modelLightingRequested
        ? tf2::native::RenderSettings::ModelLightingMode::Basic
        : tf2::native::RenderSettings::ModelLightingMode::Off;
    }
  }
  persistent.render.modelLightingTrace = modelLightingTrace;
  // LT-3: the flag reaches RenderSettings here, in the same cluster as every
  // other override, for the reason the LT-1 block below states -- a --quality
  // preset may have replaced RenderSettings wholesale, so a value written at
  // parse time would be gone by now.
  if (g_cliModelLightwarpGiven) persistent.render.modelLightwarp = g_cliModelLightwarpRequested;
  // LT-4: same cluster, same reason -- after `--quality` has had its say.
  if (g_cliAmbientSmoothGiven) persistent.render.ambientSmooth = g_cliAmbientSmoothRequested;
  if (g_cliAmbientBoostGiven) persistent.render.ambientBoost = g_cliAmbientBoostRequested;
  // LT-2: same cluster, same reason -- applied after `--quality` replaced settings.
  if (g_cliWorldLightsBspGiven) persistent.render.worldlightsBsp = g_cliWorldLightsBspRequested;
  if (g_cliModelWorldLightsGiven) persistent.render.modelWorldLights = g_cliModelWorldLightsRequested;
  // CA-03: same cluster, same reason -- applied after `--quality` replaced settings.
  if (g_cliWorldLightmapEncodeGiven) persistent.render.worldLightmapEncodeGamma = g_cliWorldLightmapEncodeRequested;
  // A16 (2026-12-02): the startup value. The command line wins; without it the
  // settings file's `cosmetics` key (default true) supplies the value. Applied
  // here, after the argument loop and after `--quality` may have replaced
  // RenderSettings wholesale, for the same reason every switch in this cluster
  // is applied here rather than at parse time. The field is copied back so the
  // exit-save persists an explicit --cosmetics decision (the "asked" rule in
  // settings_store.cpp decides whether the key is written at all).
  if (!cosmeticsCliGiven) {
    tf2::native::main_internal::g_cliCosmetics = persistent.render.cosmetics;
  }
  persistent.render.cosmetics = tf2::native::main_internal::g_cliCosmetics;
  if (cosmeticsCliGiven) persistent.cosmeticsGiven = true;
  if (worldSpecularGiven) persistent.render.specular = worldSpecularRequested;
  if (worldBumpGiven) persistent.render.bumpMapping = worldBumpRequested;
  if (worldMaterialBumpGiven) persistent.render.materialBump = worldMaterialBumpRequested;
  // Layer 2's normal is a modifier of layer 1's, so asking for it alone is not a
  // frame this pass can draw: the request is recorded and reported, and the
  // effective flag below stays false. That is the same "requested != effective"
  // split T24 established for the pass switches.
  if (worldBump2Given) persistent.render.bumpMap2 = worldBump2Requested;
  if (worldDetailGiven) persistent.render.detailLayer = worldDetailRequested;
  const bool interactivePlayback = cameraScriptPath.empty() && !hiddenWindow && captureTick < 0;
  const bool playerAirAnimationEnabled = interactivePlayback || captureAirAnimation;
  const bool interactiveLighting = interactivePlayback && captureFramePath.empty()
    && captureSequenceDir.empty();
  // A performance quality override is independent of lighting during playback.
  // Honor the legacy capture arguments used by the pixel gates.
  if (!g_cliLightingPresetGiven && (interactiveLighting || !legacyQualityGiven)) {
    g_cliLightingPresetGiven = true;
    g_cliLightingPresetCleanMatte = true;
    g_cliLightingPresetDa = true;
  }
  // LT-1 (Clean-Matte): one switch, every shading field at once. Placed here,
  // after the loop and after normalize(), for the reason the block above gives --
  // and placed LAST among the overrides on purpose, because a preset naming a
  // whole picture has to be the last word on the fields it names or the run that
  // asked for it would silently get half of it. The consequence is stated rather
  // than hidden: argv order does not decide this. `--lighting-preset clean-matte
  // --world-specular on` and `--world-specular on --lighting-preset clean-matte`
  // both end with specular off, because the preset is applied after the
  // single-semantic block whatever order the two switches appeared in. A run that
  // wants one field back has to ask the preset out of the way first
  // (`--lighting-preset default`), and the trace below prints which one was given.
  if (g_cliLightingPresetGiven && g_cliLightingPresetCleanMatte) {
    // What this repository actually draws. Measured, not assumed: `rimlight` has
    // no channel here, hdr and color correction have none either (this renderer
    // writes LDR directly), and `shadows` is a field with no reader -- so those
    // are recorded as "asked for off and nothing to turn off", never claimed as a
    // pass that was removed. The acceptance plan carries them in a separate
    // section from the channels that do move pixels.
    persistent.render.dynamicLighting = false;
    persistent.render.specular = false;
    persistent.render.bumpMapping = false;
    persistent.render.materialBump = false;
    persistent.render.bumpMap2 = false;
    persistent.render.detailLayer = false;
    // Contract item with no reader in this tree: set so the settings struct says
    // what the run asked for, and let the trace say it has no consumer.
    persistent.render.shadows = false;
    // The Cubemap reflection is not reachable from here: it is `envMap`, resolved
    // at main.cpp:8317-8335, and suppressed there. See the block at that site.
  }
  if (g_cliLightingPresetDa) {
    if (!persistent.anisotropicLevelGiven) persistent.render.anisotropicLevel = 8;
    if (!viewModelSourceFovGiven) {
      persistent.render.viewModelSourceFov = !viewModelFovGiven;
    }
    if (!persistent.antiAliasingQualityGiven
        && captureDepthPath.empty() && capturePassDepthPrefix.empty() && captureRangeDepthPrefix.empty()) {
      persistent.render.antiAliasingQuality = 4;
    }
    if (!persistent.textureMipBiasGiven) persistent.render.textureMipBias = 0;
    persistent.render.daModelLighting = true;
    persistent.render.modelLighting = tf2::native::RenderSettings::ModelLightingMode::Leaf;
    persistent.render.modelLightwarp = false;
    persistent.render.ambientSmooth = false;
    persistent.render.ambientBoost = false;
    persistent.render.worldlightsBsp = false;
    persistent.render.modelWorldLights = !g_cliModelWorldLightsGiven || g_cliModelWorldLightsRequested;
    persistent.render.worldLightmapEncodeGamma = false;
  }
  if (invalidWorldGeometryArgument) {
    // T12: `all|terrain|sky|none`. `terrain`, `sky` and `none` are the frames
    // the region and empty-pixel proofs are computed from; a typo that fell back
    // to `all` would make the mask the whole world and the claim vacuous.
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-geometry; it takes all, terrain, sky or none.\n");
    return 13;
  }
  if (invalidWorldHoleTraceArgument) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-hole-trace; it takes screen points as x,y;x,y.\n");
    return 13;
  }
  if (invalidWorldFaceTraceArgument) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-face-trace-points; it takes screen points as x,y;x,y.\n");
    return 13;
  }
  if (worldFovArgumentRejected) {
    // C2: a refused world FOV must not fall back to the stored one, or a gate
    // that asked for 100 and silently got 90 would measure the wrong picture.
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-fov; it takes a number of degrees (clamped to 40..120).\n");
    return 13;
  }
  if (worldLightsArgumentRejected) {
    // N21: same rule. --world-lights takes on|off and nothing else; falling back
    // to either side would make the A/B meaningless.
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-lights; it takes on or off and nothing else.\n");
    return 13;
  }
  if (worldSky3dArgumentRejected) {
    // T105: same rule, and it matters more here: this switch decides whether a
    // second draw happens at all, so an unreadable value must not leave the
    // pass quietly on or quietly off.
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-sky-3d; it takes on or off and nothing else.\n");
    return 13;
  }
  if (viewModelSourceFovArgumentRejected) {
    // CA-04: same rule. The switch decides whether the FOV number is read as a
    // horizontal 4:3 angle or a vertical one; a value that fell back either way
    // would make the A/B two copies of one projection.
    OutputDebugStringW(L"TF2 Demo Player: invalid --vm-fov-source; it takes on or off and nothing else.\n");
    return 13;
  }
  if (viewModelUnifiedProjectionArgumentRejected) {
    // N18: same rule. Falling back to either side would make the depth-fight
    // A/B meaningless.
    OutputDebugStringW(L"TF2 Demo Player: invalid --vm-unified-projection; it takes on or off and nothing else.\n");
    return 13;
  }
  if (worldDynamicBrushArgumentRejected) {
    // DB-2: same rule. Falling back to either side would make the off-control
    // and the on-arm two copies of the same picture.
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-dynamic-brush; it takes on or off and nothing else.\n");
    return 13;
  }
  if (modelLightingArgumentRejected) {
    // T105: same rule as the switches above. "off" is the value every pinned
    // capture on this tree was taken with, so a run whose value could not be
    // read must fail rather than pick one: picking "off" would make a mistyped
    // --lighting look like a clean baseline re-run, and picking "basic" would
    // move a baseline someone else is comparing against.
    OutputDebugStringW(L"TF2 Demo Player: invalid --lighting; it takes off, basic or leaf and nothing else.\n");
    return 13;
  }
  if (cosmeticsArgumentRejected) {
    // task-41: same rule as the switches above, and it matters more here: this
    // switch decides whether a second draw happens at all, and a silent fallback
    // would make an on/off comparison measure nothing.
    OutputDebugStringW(L"TF2 Demo Player: invalid --cosmetics; it takes on, basic or off and nothing else.\n");
    return 13;
  }
  // SET-1 (wiring for F): the panel's runtime targets. The first-person bundle is
  // ONE checkbox for three flags; A13/A15/A16 are individual switches. All are
  // live pointers, so a checkbox toggles the same value the CLI writes.
  {
    tf2::native::SettingsRuntimeBindings settingsBindings;
    settingsBindings.firstPerson = &tf2::native::main_internal::g_cliFirstPerson;
    settingsBindings.gestureLayer = &tf2::native::main_internal::g_cliGestureLayer;
    settingsBindings.footOrientation = &tf2::native::main_internal::g_cliFootOrientation;
    settingsBindings.switchAnimation = &tf2::native::main_internal::g_cliSwitchAnimation;
    settingsBindings.bulletTracer = &tf2::native::main_internal::g_cliBulletTracer;
    settingsBindings.cosmetics = &tf2::native::main_internal::g_cliCosmetics;
    settingsBindings.onToggled = [&settingsBindings](
        const char* key, bool value, bool saved) {
      const int switchRuntime = settingsBindings.switchAnimation
        ? (*settingsBindings.switchAnimation ? 1 : 0) : -1;
      const int tracerRuntime = settingsBindings.bulletTracer
        ? (*settingsBindings.bulletTracer ? 1 : 0) : -1;
      traceFmt("settings: toggle key=%s value=%d saved=%d firstPerson=%d gesture=%d foot=%d"
        " switch=%d tracer=%d cosmetics=%d",
        key ? key : "-", value ? 1 : 0, saved ? 1 : 0,
        tf2::native::main_internal::g_cliFirstPerson ? 1 : 0,
        tf2::native::main_internal::g_cliGestureLayer ? 1 : 0,
        tf2::native::main_internal::g_cliFootOrientation ? 1 : 0,
        switchRuntime, tracerRuntime,
        tf2::native::main_internal::g_cliCosmetics ? 1 : 0);
    };
    tf2::native::bindSettingsPanelContext(&persistent, settingsBindings);
  }
  if (persistent.render.modelLightingTrace
      && persistent.render.modelLighting == tf2::native::RenderSettings::ModelLightingMode::Off) {
    // T105: a trace of an unlit frame is a picture of the albedo, not of a
    // normal, and the two are easy to confuse in a report. Refused rather than
    // quietly ignored for exactly that reason.
    OutputDebugStringW(L"TF2 Demo Player: --lighting-trace needs --lighting basic; on its own it would render the ordinary frame.\n");
    return 13;
  }
  if (g_chaseCameraDistanceRejected) {
    traceFmt("chase: switch=distance refused=missing-value");
    std::fprintf(stderr, "TF2 Demo Player: chase distance needs a value.\n");
    std::fflush(stderr);
    return 2;
  }
  if (invalidViewModelEffectArgument) {
    // T2 (2026-10-14): same rule for the three advanced-material switches.
    OutputDebugStringW(L"TF2 Demo Player: invalid --viewmodel-phong/--viewmodel-bump/--viewmodel-selfillum; each takes on or off.\n");
    return 13;
  }
  if (g_cliLightingPresetRejected > 0) {
    // LT-1: `clean-matte|default` and nothing else. Refused rather than falling
    // back to `default`, because a typo that drew the ordinary frame would be
    // read as "the preset does nothing".
    OutputDebugStringW(L"TF2 Demo Player: invalid --lighting-preset; expected da, clean-matte, or default.\n");
    return 13;
  }
  if (g_cliModelLightwarpRejected > 0) {
    // Same rule as the two blocks above: a value this switch does not define is
    // refused rather than read as off, because a typo that drew the ordinary
    // frame would be reported as "the switch does nothing".
    OutputDebugStringW(L"TF2 Demo Player: invalid --model-lightwarp; it takes on or off and nothing else.\n");
    return 13;
  }
  if (g_cliAmbientRejected > 0) {
    // LT-4: both switches take on|off and nothing else. One message for both
    // because the arm is one guard; refused rather than defaulted to off for the
    // reason above.
    OutputDebugStringW(L"TF2 Demo Player: invalid --ambient-smooth/--ambient-boost; each takes on or off and nothing else.\n");
    return 13;
  }
  if (g_cliModelWorldLightsRejected > 0) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --model-worldlights; expected on or off.\n");
    return 13;
  }
  if (g_cliWorldLightsBspRejected > 0) {
    // LT-2: --worldlights-bsp takes on|off only; a typo must not draw the
    // ordinary frame and be reported as "the switch did nothing".
    OutputDebugStringW(L"TF2 Demo Player: invalid --worldlights-bsp; it takes on or off and nothing else.\n");
    return 13;
  }
  if (g_cliWorldLightmapEncodeRejected > 0) {
    // CA-03: --world-lightmap-encode takes linear|gamma only; a typo must not
    // draw the ordinary frame and be reported as "the switch did nothing".
    OutputDebugStringW(L"TF2 Demo Player: invalid --world-lightmap-encode; it takes linear or gamma and nothing else.\n");
    return 13;
  }
  if (tf2::native::main_internal::g_cliUiShellRejected > 0) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --ui-shell; it takes on or off and nothing else.\n");
    return 13;
  }
  if (tf2::native::main_internal::g_cliUiShellD2dRejected > 0) {
    OutputDebugStringW(L"TF2 Demo Player: invalid --ui-shell-d2d; it takes on or off and nothing else.\n");
    return 13;
  }
  if (tf2::native::main_internal::g_cliUiShellD2d
      && tf2::native::main_internal::g_cliUiShellLegacy) {
    OutputDebugStringW(L"TF2 Demo Player: --ui-shell-d2d and --ui-shell-legacy cannot both be on.\n");
    return 13;
  }
  // The legacy switch names the existing Win32 shell explicitly; it must not be
  // defeated by a later --ui-shell off on the same command line.
  if (tf2::native::main_internal::g_cliUiShellLegacy) {
    tf2::native::main_internal::g_cliUiShell = true;
  }
  if (interactivePlayback) {
    // Preserve low, nonzero BSP luxels when packing the 8-bit lightmap atlas.
    if (!g_cliLightingPresetDa && !g_cliWorldLightmapEncodeGiven) {
      persistent.render.worldLightmapEncodeGamma = true;
    }
    if (!g_cliLightingPresetDa && !modelLightingGiven) {
      persistent.render.modelLighting = tf2::native::RenderSettings::ModelLightingMode::Basic;
    }
    if (!worldDynamicBrushGiven) worldDynamicBrushRequested = true;
    const char* lighting = "off";
    if (persistent.render.modelLighting == tf2::native::RenderSettings::ModelLightingMode::Basic) lighting = "basic";
    if (persistent.render.modelLighting == tf2::native::RenderSettings::ModelLightingMode::Leaf) lighting = "leaf";
    traceFmt("gpu: playback rendering lighting=%s dynamicBrush=%d lightmapEncode=%s",
      lighting, worldDynamicBrushRequested ? 1 : 0,
      g_cliLightingPresetDa ? "rgba16f" : (persistent.render.worldLightmapEncodeGamma ? "gamma" : "linear"));
  }
  renderer.setSettings(persistent.render);
  // D-33b: the budget goes in after the settings, so a --quality preset that
  // replaced RenderSettings wholesale cannot drop the value, and before anything
  // uploads, so the world's plan is the first reader. 0 = derive from the adapter.
  renderer.setAtlasBudgetMib(textureBudgetMibGiven ? textureBudgetMibValue : 0);
  g_d2dRelaunchLowMemory = persistent.render.preset == tf2::native::QualityPreset::LowMemory;
  // C2: apply --world-fov once, here -- the settings are in and nothing has drawn
  // yet. The clamp lives with the setter, so 10 is reported as 40 rather than
  // silently kept.
  if (worldFovGiven) {
    renderer.setWorldFovFromCli(worldFovCli);
    traceFmt("camera: world-fov source=cli requested=%.4f applied=%.4f",
      worldFovCli, renderer.worldFov());
  }
  // The native shell uses the installed TF2 `tf` directory as its first
  // resource boundary; Demo header parsing and the first resource selection pass are active.
  std::vector<std::filesystem::path> candidates;
  if (!commandTfRoot.empty()) {
    // An explicit command-line root is an operator decision. Do not silently
    // switch to another Steam installation when that path is moved or missing.
    // The search below is therefore NOT run in this branch: with another
    // install in the list, findInstalled silently connects the D:\SteamLibrary
    // install whenever the operator's path is missing or moved -- the
    // wrong-path use this comment promises not to do. T4 reproduced exactly
    // that: --tf-root pointing at a nonexistent directory still started with
    // the Steam install connected, and the window title read as if the TF2
    // resources were fine. A valid explicit root is unaffected: it is the only
    // candidate here, so findInstalled either returns it or the program reports
    // the root as missing.
    candidates = {commandTfRoot};
  } else {
    // AUTOCFG (owner 2026-12-03): no --tf-root means an ordinary double-click.
    // Search the ordered candidate list the helper builds, remember the answer
    // so the next launch is instant, and refuse with a window (not a console)
    // when there is nothing to connect to.
    const auto startup = tf2::native::resolveStartupTfRoot(
      autoTfRootCandidates(tf2::native::executableDirectory(), persistent.tfRoot), {});
    std::filesystem::path pickedRoot;
    const bool interactiveMissingRoot =
      !startup.found && cameraScriptPath.empty() && !hiddenWindow && captureTick < 0;
    if (interactiveMissingRoot) {
      const int promptChoice = MessageBoxW(
        window,
        (std::wstring(tf2::native::uiText(tf2::native::UiTextId::TfNotFoundIntro))
          + tf2::native::uiText(tf2::native::UiTextId::TfSelectPrompt)).c_str(),
        tf2::native::uiText(tf2::native::UiTextId::TfSelectTitle),
        MB_OKCANCEL | MB_ICONINFORMATION | MB_SETFOREGROUND);
      if (promptChoice == IDOK) {
        BROWSEINFOW browse{};
        browse.hwndOwner = window;
        browse.lpszTitle = tf2::native::uiText(tf2::native::UiTextId::TfSelectBrowse);
        browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        PIDLIST_ABSOLUTE idList = SHBrowseForFolderW(&browse);
        if (idList) {
          wchar_t folderPath[MAX_PATH]{};
          const bool gotPath = SHGetPathFromIDListW(idList, folderPath) != FALSE;
          CoTaskMemFree(idList);
          if (gotPath && folderPath[0] != L'\0') {
            const std::filesystem::path chosen(folderPath);
            if (tf2::native::AssetRoot{chosen}.valid()) {
              pickedRoot = chosen;
            } else if (tf2::native::AssetRoot{chosen / L"tf"}.valid()) {
              pickedRoot = chosen / L"tf";
            }
          }
        }
      }
    }
    if (!startup.found && pickedRoot.empty()) {
      if (arguments) LocalFree(arguments);
      showTfRootMissingPopup(startup.searched);
      return 17;
    }
    const std::filesystem::path resolvedStartupRoot = startup.found ? startup.root : pickedRoot;
    candidates = {resolvedStartupRoot};
    if (persistent.tfRoot != resolvedStartupRoot) {
      // Same "asked" discipline as the other persisted keys: only a root this
      // run discovered is written, and it goes through the one ini writer.
      persistent.tfRoot = resolvedStartupRoot;
      tf2::native::saveSettings(persistent);
    }
  }
  // D2D step 2: the startup window reads TF2 Build/Secondary from the same root
  // the renderer is about to load. On a first run the controller was built
  // before AUTOCFG discovered that root, so refresh it here -- D2D mode only, so
  // every other run's controller state is exactly what it was.
  if (g_d2dShellMode && !candidates.empty()) {
    nativeUi.setTfRoot(candidates.front());
  }
  if (arguments) LocalFree(arguments);
  tf2::native::AssetRoot assets;
  std::string cacheStatus;
  std::filesystem::path cacheDirectory;
  std::string hashStatus;
  std::string demoSha256;
  std::size_t modelCompanionMissing = 0;
  std::size_t modelVpkHits = 0;
  std::size_t modelLooseHits = 0;
  std::size_t modelUnknownPaths = 0;
  std::size_t itemSchemaHits = 0;
  std::size_t itemSchemaMisses = 0;
  tf2::native::ModelFeatureStatus modelAttachmentStatus = tf2::native::ModelFeatureStatus::Unknown;
  tf2::native::ModelFeatureStatus modelBodygroupStatus = tf2::native::ModelFeatureStatus::Unknown;
  tf2::native::ModelFeatureStatus modelViewModelStatus = tf2::native::ModelFeatureStatus::Unknown;
  std::size_t modelBoneCount = 0;
  std::size_t modelAttachmentCount = 0;
  std::size_t modelBodyPartCount = 0;
  bool modelPosePreflight = false;
  std::string itemSchemaStatus = "missing";
  std::unique_ptr<tf2::native::ItemSchema> itemSchema;
  tf2::native::DemoHeader demoHeader;
  tf2::native::DemoIndex demoIndex;
  tf2::native::DemoNetworkSummary demoNetworkSummary;
  tf2::native::EntityInterpIndex g_entityInterpIndex;
  tf2::native::EntityInterpLimits g_entityInterpLimits;
  g_workspaceCameraEnabled = interactivePlayback && g_d2dShellMode && !g_debugCamera && !g_chaseCamera;
  const bool primaryPaneChaseEnabled = g_workspaceCameraEnabled
    || (primaryPaneThirdRequested && !g_debugCamera && !g_chaseCamera);
  const bool useAuthoredGait = interactivePlayback && !animationBlendModeSpecified && !tickPhasePure;
  if (useAuthoredGait) animationBlendMode = tf2::native::AnimationBlendMode::PoseGrid;
  if (interactivePlayback) {
    // Enable the full interactive playback suite automatically when launching
    // the exe directly without external wrapper switches (headless/gate runs
    // keep interactivePlayback == false so all baselines stay byte-identical).
    if (!tf2::native::main_internal::g_cliMoveBlendGiven) {
      tf2::native::main_internal::g_cliMoveBlendSource = true;
    }
    if (!tf2::native::main_internal::g_cliProjectileModelsGiven) {
      tf2::native::main_internal::g_cliProjectileModels = true;
    }
    if (!tf2::native::main_internal::g_cliDeathVisibilityGiven) {
      tf2::native::main_internal::g_cliDeathVisibility = true;
    }
    if (!tf2::native::main_internal::g_cliHideRagdollsGiven) {
      tf2::native::main_internal::g_cliHideRagdolls = true;
    }
  }
  const bool reviewLauncherImport = g_d2dShellMode && interactivePlayback
    && (launcherImport || commandDemo.empty());
  const bool analysisScanEnabled = analysisScanRequested || interactivePlayback || reviewLauncherImport;
  const bool defaultEntityInterp =
      interactiveLighting && !tf2::native::main_internal::g_cliEntityInterpSpecified;
  tf2::native::WearableSlotCapture wearableSlotCapture;
  using tf2::native::PredecodedModelTexture;
  using tf2::native::PrebuiltStaticPropModel;
  using tf2::native::PreparedPlaybackMap;
  const auto runParallelRange = [](std::size_t count, auto&& workerFn) {
    tf2::native::runParallelRange(count, workerFn);
  };
  const tf2::native::MapPrepareConfig mapPrepareConfig{
    worldKeepMapWinding, worldFlipDispWinding, worldExtraStaticClasses,
    worldDynamicBrushRequested, worldHoleClassifyRequested,
    persistent.render.worldLightmapEncodeGamma,
    persistent.render.preset == tf2::native::QualityPreset::LowMemory,
    !g_cliLightingPresetGiven || !g_cliLightingPresetCleanMatte || g_cliLightingPresetDa,
    g_cliLightingPresetDa
  };
  const auto prepareMap = [mapPrepareConfig](tf2::native::AssetRoot root, const std::string& name) {
    return tf2::native::preparePlaybackMap(
      mapPrepareConfig, std::move(root), name, mountReplayArchives, traceNowMs);
  };
  std::future<PreparedPlaybackMap> mapPreparation;
  std::string preloadedMap;
  std::filesystem::path preloadedTfRoot;
  DemoSessionRequest demoRequest{commandDemo, candidates, commandTfRoot,
    persistent.tfRoot, nativeUi, g_timelineReview, g_timelineReviewOffset,
    g_timelineReviewOpenedByArgument, demoTickAuditRequested, analysisScanEnabled,
    tf2::native::main_internal::g_cliCosmetics || tickPhasePure, tickPhasePure,
    defaultEntityInterp || tf2::native::main_internal::g_cliEntityInterp, defaultEntityInterp,
    tf2::native::main_internal::g_cliEntityInterpTrace,
    resultsSelectCli, g_cliHudReview, g_cliHudTimelineFocus};
  demoRequest.archiveEntityStatesOnDisk = interactivePlayback
    || persistent.render.preset == tf2::native::QualityPreset::LowMemory;
  demoRequest.retainArchivedEntityDeltas = interactivePlayback;
  demoRequest.captureProjectileModels = tf2::native::main_internal::g_cliProjectileModels;
  demoRequest.capturePlayerVisibility = tf2::native::main_internal::g_cliDeathVisibility
    || tf2::native::main_internal::g_cliFirstPerson;
  demoRequest.captureViewModelSequences = tf2::native::main_internal::g_cliFirstPerson;
  demoRequest.confirmAfterOpen = !reviewLauncherImport;
  if (interactivePlayback) {
    const char* disableProg = std::getenv("TF2_DISABLE_PROGRESSIVE_LOAD");
    demoRequest.progressiveLoad = !(disableProg && disableProg[0] == '1' && disableProg[1] == '\0');
    tf2::native::Renderer::precompileStartupShadersAsync();
    demoRequest.prepareMap = [&](const tf2::native::AssetRoot& root, const std::string& mapName) {
      if (mapPreparation.valid()) mapPreparation = {};
      preloadedMap = mapName;
      preloadedTfRoot = root.tfDirectory;
      try {
        mapPreparation = std::async(std::launch::async, prepareMap, root, mapName);
        traceFmt("perf: mapPrepare queued map=%s", mapName.c_str());
      } catch (const std::system_error& e) {
        traceFmt("perf: mapPrepare queue failed reason=%s", e.what());
      }
    };
  }
  std::unique_ptr<LauncherSurface> launcherSurface;
  DemoSession demoSession{assets, cacheStatus, cacheDirectory, hashStatus,
    demoSha256, itemSchemaStatus, itemSchema, demoHeader, demoIndex, demoNetworkSummary,
    g_entityInterpIndex, g_entityInterpLimits, wearableSlotCapture,
    modelLooseHits, modelVpkHits, modelUnknownPaths, itemSchemaHits, itemSchemaMisses};
  // D2D step 3: the startup window re-opens through this same session object, so
  // the analysis scan and the playback binding see the product's one set of
  // globals. Set before the first ShowWindow, i.e. before a click can arrive.
  g_d2dDemoSession = &demoSession;
  g_d2dTfCandidates = candidates;
  g_d2dRequestedTfRoot = commandTfRoot;
  g_d2dFallbackTfRoot = persistent.tfRoot;
  if (reviewLauncherImport) {
    launcherSurface = std::make_unique<LauncherSurface>();
    if (!launcherSurface->open(window)) {
      MessageBoxW(window, tf2::native::uiText(tf2::native::UiTextId::LauncherInitFailed), L"TF2 Demo Player", MB_OK | MB_ICONERROR);
      return 12;
    }
    g_launcherImport.load = LauncherLoad::ChooseDemo;
    ShowWindow(window, showCommand);
    if (!commandDemo.empty()) {
      d2dOpenDemoPath(commandDemo);
    } else {
      const DWORD autoLen = GetEnvironmentVariableW(L"TF2_D2D_AUTO_DEMO", nullptr, 0);
      if (autoLen > 1) {
        std::wstring autoDemo(autoLen, L'\0');
        const DWORD written = GetEnvironmentVariableW(L"TF2_D2D_AUTO_DEMO", autoDemo.data(), autoLen);
        if (written > 0 && written < autoLen) {
          autoDemo.resize(written);
          d2dOpenDemoPath(std::filesystem::path(autoDemo));
        }
      }
    }
    if (!runLauncherImport(window, *launcherSurface, g_d2dRuntime, g_launcherImport,
          commandDemo, demoSession, demoRequest)) return 0;
  } else if (openDemoSession(demoSession, demoRequest) == DemoSessionStatus::DemoOpenFailed) {
    return 2;
  }
  const double stage2StartMs = tf2::native::main_internal::traceNowMs();
  g_perfMilestones.prepStartMs = stage2StartMs;
  double stage2EntityMs = 0.0;
  double stage2BspVpkMs = 0.0;
  double stage2AudioUiMs = 0.0;
  double stage2GpuReloadMs = 0.0;
  g_d2dBroadcastEnabled = hudBroadcastCli;
  if (g_d2dShellMode && demoHeader.valid) {
    const bool stv = demoHeader.recordingType == tf2::native::DemoRecordingType::SourceTv;
    g_demoBroadcaster = stv ? "SourceTV" : "?";
    for (const auto& identity : demoNetworkSummary.userInfos) {
      if (!identity.parsed || identity.name.empty()) continue;
      if (stv ? identity.isHltv
              : (!identity.isHltv && demoNetworkSummary.setViewCount > 0
                 && identity.entityIndex == demoNetworkSummary.lastViewEntity)) {
        g_demoBroadcaster = identity.name;
        break;
      }
    }
  }
  // T71/T72: bind the workspace to the demo that was just decoded. Done before
  // the loop so a workspace that failed to load is in the trace before any step
  // runs, and because the demo's own event table is what makes an event bookmark
  // verifiable rather than a tick the caller hoped for.
  if (!workspacePath.empty()) {
    const std::int32_t workspaceEndTick = demoHeader.valid ? demoHeader.ticks : -1;
    beginReviewSession(workspacePath, commandDemo, demoSha256, workspaceEndTick,
      demoNetworkSummary.gameEvents);
  }
  auto damageEvents = hudCollectDamageEvents(demoNetworkSummary);
  bool lastSceneOutline = g_overlayToggle.enabled();
  bool lastSceneDamageMode = g_stackDamageNumbers;
  bool lastSceneDamageNumbers = persistent.render.showDamageNumbers;
  bool lastSceneProjectileTrajectory = persistent.render.projectileTrajectory;
  bool lastSceneBulletTracer = persistent.render.bulletTracer;
  tf2::native::ModelRenderRequestStats modelRequestStats;
  std::vector<tf2::native::ModelRenderRequest> modelRenderRequests;
  // Per-modelPath animation cache. It is filled lazily on the first scene update
  // that references a model, so a demo that never spawns a weapon never pays for
  // decoding one, and no model is decoded twice.
  tf2::native::AnimationBindingCache animationBindings;
  animationBindings.reset(&assets);
  // A second cache for the first-person pass, deliberately not the one above:
  // that cache's resolve counters are what weapon-animation-check.sh asserts on,
  // and routing the ViewModel's own model through it would move an entity
  // reading for a first-person reason. The two passes also have different
  // lifetimes -- the entity cache is hit for every instance of every scene
  // update, while this one holds the single model the pass draws.
  tf2::native::AnimationBindingCache viewModelAnimations;
  viewModelAnimations.reset(&assets);
  // What the last scene update actually animated, for the title and the gates.
  // These are the readings that make "the product is animating" checkable from
  // outside the process instead of only from a probe.
  struct AnimationSceneStats {
    std::size_t instancesWithAnimationInput = 0;
    std::size_t instancesSkinned = 0;
    std::size_t instancesBindPose = 0;
    std::size_t boneMatricesUploaded = 0;
    std::size_t bindingsResolved = 0;
    std::size_t bindingsUsable = 0;
    std::size_t cacheHits = 0;
    std::size_t archiveReads = 0;
    std::int32_t lastSequence = -1;
    int lastFrame = 0;
    int lastFrameCount = 0;
    std::string lastStatus = "none";
    std::string lastModel;
    std::string lastReason;
    // The T1 claim is not "matrices were uploaded" -- a bind pose uploads
    // matrices too. It is "the sampled frame of a real weapon/projectile entity
    // moves as the demo advances". That needs a named witness and a count of how
    // many times its frame actually changed, because a single scene update can
    // only ever show one frame.
    std::string witnessModel;
    std::int32_t witnessEntity = -1;
    std::int32_t witnessSequence = -1;
    int witnessFrame = 0;
    int witnessFrameCount = 0;
    std::size_t witnessObservations = 0;
    std::size_t witnessChanges = 0;
    std::size_t frameAdvances = 0;
    // Separates "the demo carries no cycle for these entities" from "it carries
    // one and it never moves". Without both, advances=0 is ambiguous between a
    // wiring gap and a static scene, and the two need different work.
    std::size_t cycleInstances = 0;
    std::size_t cycleNonZero = 0;
    std::size_t cycleChanges = 0;
    std::unordered_map<std::int32_t, int> lastFrameByEntity;
    std::unordered_map<std::int32_t, int> changesByEntity;
    std::unordered_map<std::int32_t, float> lastCycleByEntity;
    // The T1 target class is weapons, projectiles and wearables -- player
    // animation is a separate problem because these demos carry no sequence for
    // CTFPlayer. The witness is therefore restricted to that class, while
    // `frameAdvances` still counts every entity so a demo that only animates
    // world props reads as "advances=N, target witness none" instead of looking
    // like a wiring failure.
    std::size_t targetAdvances = 0;
    // How many weapon/projectile/wearable instances were skinned at all. Without
    // this, `targetAdvances=0` and `targetPose=0` have two opposite readings --
    // "no weapon was drawn in this window" and "weapons were drawn and did not
    // move" -- and the plan's T1 witness question ("is the cursor live, or does
    // the asset have no visible motion?") cannot be answered from the run. One is
    // a demo-content boundary, the other is a wiring defect.
    std::size_t targetClassInstances = 0;
    std::string targetWitnessModel;
    std::int32_t targetWitnessEntity = -1;
    std::int32_t targetWitnessSequence = -1;
    int targetWitnessFrame = 0;
    int targetWitnessFrameCount = 0;
    std::size_t targetWitnessChanges = 0;
    std::size_t targetWitnessObservations = 0;
    // Did the witness's own uploaded pose actually move, and if not, why not:
    // localFrame/sectionFrames come from the decoder and say whether the
    // animation carries one frame block for its whole span.
    int targetWitnessLocalFrame = 0;
    int targetWitnessSectionFrames = 0;
    std::size_t targetWitnessPoseChanges = 0;
    std::size_t targetPoseChanges = 0;
    std::size_t poseChanges = 0;
    std::size_t witnessPoseChanges = 0;
    int witnessLocalFrame = 0;
    int witnessSectionFrames = 0;
    std::unordered_map<std::int32_t, std::uint64_t> poseHashByEntity;
    std::unordered_map<std::int32_t, int> poseChangesByEntity;
    // "The uploaded bone count equals the valid bone count" as a reading rather
    // than as an assumption: every skinned instance must have produced exactly
    // as many matrices as it declared valid bind bones.
    std::size_t boneCountMismatches = 0;
    std::size_t gpuSkinnedInstances = 0;
    std::size_t gpuBoneMatrices = 0;
    // Playback position of the last scene update. A tick that goes backwards
    // means the demo was restarted or rewound, and the per-entity frame/cycle
    // history describes a different run from then on.
    std::int32_t lastObservedTick = 0;
    bool hasObservedTick = false;
    // Per-update readings are cleared before each scene update; the cumulative
    // ones above are not. Assigning a fresh AnimationSceneStats{} every update
    // (which is what this used to do) wiped the per-entity history along with
    // them, so no update could ever compare a frame against the previous one and
    // advances stayed at zero no matter how long the demo ran.
    void resetPerUpdate() {
      instancesWithAnimationInput = 0;
      instancesSkinned = 0;
      instancesBindPose = 0;
      boneMatricesUploaded = 0;
      // `targetClassInstances` is "how many weapon/projectile/wearable models are
      // in this update's draw list", so it belongs with the per-update readings
      // above. Left out, it accumulated across every scene update and read
      // 8139/16588/24637 at the three witness ticks -- a number that looks like
      // "how many weapons are drawn" and is actually a running total. It is
      // deliberately the only field added here: `poseChanges`, `advances`,
      // `targetPose` and `cycle` are cumulative by design (the gates read them as
      // "ever moved", and resetting them would silently change those readings),
      // which is exactly why the new field's kind has to be stated rather than
      // inferred from its neighbours.
      targetClassInstances = 0;
      bindingsResolved = 0;
      bindingsUsable = 0;
      cacheHits = 0;
      archiveReads = 0;
      lastSequence = -1;
      lastFrame = 0;
      lastFrameCount = 0;
      lastStatus = "none";
      lastModel.clear();
      lastReason.clear();
    }
  };
  AnimationSceneStats animationStats;
  // T61: one animation clock per player entity, keyed by entity index, plus the
  // idle/moving sequence choice per model path. The clock state is the thing the
  // product must not lose between scene updates: a cycle that restarts every
  // frame is a pose that never advances, which is the defect the demo-mode
  // continuity reading exists to catch.
  struct PlayerAnimationRuntime {
    tf2::native::AnimationClockState clock;
    tf2::native::AnimationSpeedWindow speedWindow;
    tf2::native::AnimationSequenceTransition sequenceTransition;
    tf2::native::PlayerAirAnimation air;
    bool hasLastOrigin = false;
    float lastOrigin[3] = {0.0f, 0.0f, 0.0f};
    double lastOriginTick = 0.0;
    bool lastOriginInterpolated = false;
    bool lastOriginFractional = false;
    std::int32_t lastAuthoredGaitSequence = -1;
    // T105-n17: the heading this body was last seen travelling in, in degrees,
    // and whether one has ever been measured. The scene update runs several
    // frames per demo tick and only the first frame of a tick can measure an
    // origin delta, so without persisting the heading the aim layer would exist
    // for one frame of the tick and vanish for the next: one server state drawn
    // as two poses.
    bool hasHeading = false;
    float headingDegrees = 0.0f;
    std::int32_t sequence = -1;
    std::string sequenceLabel;
    float speed = 0.0f;
    bool moving = false;
    // T84 state layer. The health pair is the flinch trigger: the server sends
    // m_iHealth on the player every time it changes, so "this body lost health
    // since the previous scene tick" is measurable without the animation-event
    // enum that these demos do not carry a usable mapping for. Both fields are
    // written only when a NEW tick is observed, because the scene update runs
    // several frames per demo tick and a per-frame comparison would fire the
    // one-shot again on every frame of the same damage tick.
    bool hasLastHealth = false;
    std::int32_t lastHealth = 0;
    std::int32_t lastHealthTick = 0;
    // The one-shot window, in demo ticks: start tick and tick count. Zero
    // count means no one-shot is running.
    bool oneShotActive = false;
    std::int32_t oneShotStartTick = 0;
    std::int32_t oneShotTicks = 0;
    std::string oneShotLabel;
    // A11: the foot-orientation state machine and the reading this tick
    // produced. One per entity; the scene update runs several frames per demo
    // tick and a repeat frame must return the cached reading, not integrate.
    tf2::native::FootYawState footYaw;
    tf2::native::FootYawResult footYawCache;
    // A12: the TE-driven gesture layer. Default off; the arm is opt-in
    // because slot contents are a visible picture change. The cursor and
    // last tick make a rewound playback restart the layer instead of
    // skipping events it already consumed.
    tf2::native::GestureLayerState gesture;
    std::int32_t gestureEventCursor = 0;
    std::int32_t gestureLastTick = 0;
    bool gestureHasLastTick = false;
    std::int32_t reloadSyncWeapon = -1;
    std::int32_t reloadSyncMode = 0;
    bool reloadSyncInReload = false;
    std::int32_t reloadSyncClip = -1;
    std::int32_t lastGestureWeaponEntity = -1;
    std::string lastGestureWeaponFamily;
    bool minigunWasSpunUp = false;
    float minigunBarrelAngleRad = 0.0f;
    float minigunBarrelSpeedRadPerSec = 0.0f;
    std::int32_t minigunLastTick = -1;
    // PERF-2: cached pose for staggered 2-frame distant 3P player throttling.
    tf2::native::AnimationSampleResult cachedSample;
    std::int32_t cachedSampleSequence = -1;
  };
  std::unordered_map<std::int32_t, PlayerAnimationRuntime> playerAnimationRuntimes;
  std::unordered_map<std::uint16_t, std::vector<const tf2::native::PlayerAnimEventSample*>>
    playerAnimationEvents;
  for (const auto& event : demoNetworkSummary.playerAnimEvents) {
    const auto value = event.event;
    if (value != tf2::native::kPlayerAnimEventAttackPrimary
        && value != tf2::native::kPlayerAnimEventReload
        && value != tf2::native::kPlayerAnimEventReloadLoop
        && value != tf2::native::kPlayerAnimEventReloadEnd) continue;
    playerAnimationEvents[event.entity].push_back(&event);
  }
  for (auto& entry : playerAnimationEvents) {
    std::stable_sort(entry.second.begin(), entry.second.end(),
      [](const auto* left, const auto* right) { return left->tick < right->tick; });
  }
  // A12: the gesture layer needs every CTEPlayerAnimEvent value (the
  // existing map above keeps only the four the legacy action lane handled).
  // Built only for the opt-in arm, so the default run allocates nothing.
  std::unordered_map<std::uint16_t, std::vector<const tf2::native::PlayerAnimEventSample*>>
    playerGestureEvents;
  if (tf2::native::main_internal::g_cliGestureLayer) {
    for (const auto& event : demoNetworkSummary.playerAnimEvents) {
      playerGestureEvents[event.entity].push_back(&event);
    }
    for (auto& entry : playerGestureEvents) {
      std::stable_sort(entry.second.begin(), entry.second.end(),
        [](const auto* left, const auto* right) { return left->tick < right->tick; });
    }
  }
  struct PlayerSequenceChoice {
    std::array<std::int32_t, 5> scopedBase{{-1, -1, -1, -1, -1}};
    std::array<std::int32_t, 3> scopedAim{{-1, -1, -1}};
    std::int32_t doubleJump = -1;
    std::int32_t scoutBallThrow = -1;
    std::int32_t swim = -1;
    std::int32_t swimAttack = -1;
    std::int32_t swimAttackDeployed = -1;
    std::int32_t swimMelee = -1;
    std::int32_t swimReloadStart = -1;
    std::int32_t swimReloadLoop = -1;
    std::int32_t swimReloadEnd = -1;
    std::array<std::array<int, 2>, 2> medigunGestures{{{{-1, -1}}, {{-1, -1}}}};
    bool resolved = false;
    tf2::native::PlayerAirSequences air;
    std::int32_t idle = -1;
    std::int32_t moving = -1;
    std::string idleLabel;
    std::string movingLabel;
    // T105-n17: the other two locomotion rungs and the aim layer. `walk` is -1
    // when the table has no standing walk cycle (scout has none), in which case
    // the walk rung reuses `moving` and the blend reports walkFallback=1.
    std::int32_t walk = -1;
    std::string walkLabel;
    std::int32_t aimIdle = -1;
    std::int32_t aimMoving = -1;
    std::string aimIdleLabel;
    std::string aimMovingLabel;
    std::int32_t attackPrimary = -1;
    std::int32_t attackMelee = -1;
    std::int32_t attackMeleeCrouched = -1;
    std::int32_t reloadStart = -1;
    std::int32_t reloadLoop = -1;
    std::int32_t reloadEnd = -1;
    std::string attackPrimaryLabel;
    std::string reloadStartLabel;
    std::string reloadLoopLabel;
    std::string reloadEndLabel;
    // §19.1 (2026-12-07): the same four picks with the stance handed in, so a
    // ducked body is not driven by the standing family. -1 means this model has no
    // clip for that stage in the crouch family, in which case the caller keeps the
    // standing pick it has always used; only the gesture layer reads these.
    std::int32_t attackPrimaryCrouched = -1;
    std::int32_t reloadStartCrouched = -1;
    std::int32_t reloadLoopCrouched = -1;
    std::int32_t reloadEndCrouched = -1;
    std::string attackPrimaryCrouchedLabel;
    std::string reloadStartCrouchedLabel;
    std::string reloadLoopCrouchedLabel;
    std::string reloadEndCrouchedLabel;
    // T122 (§19.1 follow-up): the windup ("pre-fire") pick. The needle table in
    // the header is not stance-aware -- see kPrefireNeedles -- so the family is
    // checked on the chosen label in gestureClipFor instead. -1 means this model
    // has no spoolup clip at all, which is a real answer and not an error.
    std::int32_t attackPre = -1;
    std::string attackPreLabel;
    // T84: the state layers for this model. -1 is a real answer here and the
    // trace says so ("no crouch label" / "no flinch label"); the caller must not
    // substitute the idle pick for a crouch it could not find, because that is
    // the "wrong clip for the state" defect this layer exists to remove.
    std::int32_t crouchIdle = -1;
    std::int32_t crouchMoving = -1;
    // §19.2 (2026-12-08): the aimed ("deployed") attack pick, beside the standing
    // and crouched ones and made once per model with them. -1 means this model
    // ships no deployed attack clip, in which case the caller keeps the standing
    // pick it has always used -- the same contract the crouched fields above
    // state. Only the gesture layer asks for it, and only after it has read
    // TF_COND_ZOOMED off the body being drawn, so nothing outside that path can
    // see these fields.
    std::int32_t attackPrimaryDeployed = -1;
    std::string attackPrimaryDeployedLabel;
    std::int32_t flinch = -1;
    std::int32_t flinchTicks = 0;
    std::string crouchIdleLabel;
    std::string crouchMovingLabel;
    std::string flinchLabel;
  };
  std::unordered_map<std::string, PlayerSequenceChoice> playerSequenceChoices;
  std::unordered_map<int, std::string> playerWeaponAnimationSlots;
  // T105-n17: what one body actually submitted to the blender. The pose is
  // sampled outside the drive block, so the weights have to outlive it for the
  // one trace line that prints them.
  struct PlayerBlendReading {
    float idle = 0.0f;
    float walk = 0.0f;
    float run = 0.0f;
    float aim = 0.0f;
    float sum = 0.0f;
    float idleRate = 0.0f;
    float rate = 0.0f;
    float viewYaw = 0.0f;
    float bodyYaw = 0.0f;
    std::int32_t seqIdle = -1;
    std::int32_t seqWalk = -1;
    std::int32_t seqRun = -1;
    std::int32_t seqAim = -1;
    bool walkFallback = false;
  };
  const tf2::native::AnimationClockConfig playerAnimationConfig;
  // The T2.5 reading, kept out of AnimationSceneStats on purpose: that struct is
  // the entity pass's account and its counters are what weapon-animation-check.sh
  // asserts on, so a ViewModel field there would move an entity reading for a
  // first-person reason.
  struct ViewModelAnimationStats {
    std::size_t observations = 0;
    std::size_t entitiesFound = 0;
    std::size_t sequencesFound = 0;
    std::size_t cyclesFound = 0;
    std::size_t okPoses = 0;
    std::size_t posesApplied = 0;
    std::size_t outOfRange = 0;
    std::size_t boneMismatch = 0;
    std::size_t missing = 0;
    // The companion proof's own account. `modelMismatch` and `modelMatches`
    // partition the observations by the one question the proof asks first, so a
    // run that never reached the proof at all reads `0/0` rather than borrowing
    // the `missing` count.
    std::size_t modelMismatch = 0;
    std::size_t modelMatches = 0;
    std::size_t companionFrames = 0;
    // The sequence question, counted separately from the pose question. On the
    // pinned recordings the two disagree on every frame: the entity's sequence is
    // inside its own model's table and that entry names no pose, so a single
    // counter would report the model's own content as an index defect.
    std::size_t sequenceInRange = 0;
    // "The cursor moves" is a weaker reading than "the picture moves", and it is
    // the one this pass can honestly offer: the sequence belongs to the entity,
    // and the pose the pass draws comes from the drawn model's own table, which
    // that index does not address.
    std::int32_t lastSequence = -1;
    std::size_t sequenceChanges = 0;
    std::int32_t minSequence = -1;
    std::int32_t maxSequence = -1;
    int lastEntity = -1;
    std::string lastEntityModel;
    std::string lastStatus = "none";
    std::string lastReason;
    bool lastEntityModelMatchesDrawn = false;
    bool lastBindPose = true;
    bool lastSequenceAccepted = false;
    bool lastSequenceInRange = false;
    std::string lastDrawnModel;
  };
  ViewModelAnimationStats viewModelAnimationStats;
  // The weapon body's account, kept separate from the arms' for the same reason
  // the arms' is kept separate from the entity pass's: an arms reading that moved
  // because of a weapon-body event would make both unreadable.
  //
  // WHAT EACH COUNTER IS. `observations` counts scene updates that ran the
  // lookup at all. `refusalCounts` has one bucket per `ViewModelWeaponBodyRefusal`
  // and is indexed by it, so bucket 0 IS the success count and every refusal has
  // its own number: "the body never drew" repairs differently for each (no weapon
  // entity named, the weapon entity absent from the snapshot, the index zero, the
  // index naming nothing in modelprecache, and -- the defect signature -- the
  // index resolving to the arms model itself). A single "not found" counter would
  // make those look like one condition, and adding a refusal to the enum without
  // a bucket here would be a compile error rather than a silent merge.
  struct ViewModelWeaponBodyStats {
    std::size_t observations = 0;
    std::size_t weaponEntityNamed = 0;
    std::size_t weaponEntityPresent = 0;
    std::array<std::size_t, 12> refusalCounts{};
    std::size_t bodiesBuilt = 0;
    std::size_t bodiesUploaded = 0;
    std::size_t buildFailed = 0;
    int lastWeaponEntity = -1;
    int lastWorldModelIndex = 0;
    std::string lastWeaponClass;
    std::string lastPath;
    // P0 (2026-12-05): the procedural drum.
    //
    // Reported in DEGREES from the network counters, not in the radians inserted
    // into the bone: the counters are what the demo carries, 60 degrees per tube is
    // Source's own table, and a reading in the inserted unit would only say "a
    // number was computed". `lastBarrelApplied` is what separates "the drum is
    // settled on tube 3" from "the rotation was refused" -- both draw a drum, and
    // only one of them is the behaviour under test.
    int lastBarrelTube = -1;
    int lastBarrelGoal = -1;
    float lastBarrelAngleDegrees = 0.0f;
    bool lastBarrelApplied = false;
    std::string lastBarrelReason = "off";
    std::string lastReason;
    // The refusal, in the form the reading prints: `-` when the body drew, and
    // the specific condition when it did not. This is the field a gate reads to
    // tell "the body is off by request" from "the body's model was missing".
    std::string lastFallback;
    tf2::native::ViewModelWeaponBodyRefusal lastRefusal =
      tf2::native::ViewModelWeaponBodyRefusal::NoViewModelEntity;
    std::size_t lastMaterialSlots = 0;
    std::size_t lastMaterialNamed = 0;
    std::size_t lastMaterialVmt = 0;
    std::size_t lastMaterialVtf = 0;
    // The first slot that did not reach a .vtf, with the resource it stopped on.
    // It is the field that turns `weaponMaterials=2/2/1/2` into a repairable
    // statement: the count says one material is missing, this says which.
    std::string lastMaterialFailure;
    // T14: the runtime table's own failures, which are not the same question as
    // the reachability counts above. A slot can reach its VTF and still fail to
    // decode, and a slot that resolved but whose range was never drawn is not a
    // drawing failure at all.
    std::string lastRuntimeFailure;
    // Why the first range drew flat colour: the slot's own reason (a missing VMT,
    // a texture that did not decode), so `weaponFallbackRanges=1` is followed by
    // a sentence rather than left as a count to interpret.
    std::string lastUnboundReason;
  };
  ViewModelWeaponBodyStats viewModelWeaponStats;
  // The refusals that actually happened, in the order the enum declares them:
  // `none:41,worldModelIndexZero:3` reads as "41 scene updates resolved a body,
  // 3 were refused because the index was zero". Only non-zero buckets print, so
  // a clean run's text is just `none:<n>`.
  #include "main_attach_supply.h"
  const double stage2BspVpkStartMs = tf2::native::main_internal::traceNowMs();
  #include "main_map_load_stage.h"
  stage2BspVpkMs = tf2::native::main_internal::traceNowMs() - stage2BspVpkStartMs;
  const double stage2AudioUiStartMs = tf2::native::main_internal::traceNowMs();
  g_playback.enabled = demoHeader.valid;
  g_playback.endTick = std::max<std::int32_t>(0, demoHeader.ticks);
  g_playback.tick = 0;
  g_playback.paused = startPaused || reviewLauncherImport || (interactivePlayback && g_d2dShellMode);
  if (playbackSpeed > 0.0) {
    // 64x is the ceiling on purpose: the loop steps ONE tick at a time, so a
    // larger multiplier only makes each drawn frame span more ticks without
    // reaching the requested one any sooner.
    g_playback.speed = std::clamp(playbackSpeed, 0.125, 64.0);
  }
  g_playback.reverse = false;
  g_playback.tickRate = tf2::native::demoTickRate(demoHeader);
  // CA-02c: the speed rule compares per-tick distance against units/second.
  g_entityInterpLimits.tickIntervalSeconds =
      g_playback.tickRate > 0.0 ? (1.0 / g_playback.tickRate) : (1.0 / 66.0);
  // D-26 item 2: one tick-indexed phase track per entity slot, built ONCE from
  // the scan's change-only travelled rows. This is the "load-time per-entity
  // track" the remaining D-26 wiring asks for: after this point the draw path
  // calls PhaseTickTrack::phaseAt instead of rebuilding the tick inputs per
  // frame. The track is read-only, so a seek cannot invalidate it and reverse
  // playback reads exactly the row a forward query would have read.
  //
  // The rows are the same ones queryTravelledAt used to read; time-base origin
  // is the recording's first retained row (fixed for the whole recording, as
  // the header requires). A slot whose generation was recycled has had its
  // rows cleared by the sink, so a tick before this lifetime's first row is
  // refused by readPureTrackMotion below rather than borrowing a stranger's
  // distance.
  std::vector<tf2::native::PhaseTickTrack> tickPhaseTracks;
  if (tickPhasePure) {
    const std::size_t phaseSlots = demoNetworkSummary.travelledSeries.size();
    tickPhaseTracks.resize(phaseSlots);
    const std::int32_t phaseFirstTick = demoNetworkSummary.travelledTrackFirstTick >= 0
      ? demoNetworkSummary.travelledTrackFirstTick : 0;
    const float phaseTickRate = static_cast<float>(g_playback.tickRate);
    for (std::size_t slot = 0; slot < phaseSlots; ++slot) {
      tf2::native::SkinnedEntityKind kind = tf2::native::SkinnedEntityKind::Other;
      if (slot < demoNetworkSummary.entityStates.size()) {
        const std::int32_t classId = demoNetworkSummary.entityStates[slot].classId;
        if (classId >= 0
            && static_cast<std::size_t>(classId) < demoNetworkSummary.serverClassSchemas.size()) {
          kind = tf2::native::skinnedEntityKindForClass(
            demoNetworkSummary.serverClassSchemas[static_cast<std::size_t>(classId)].name);
        }
      }
      const tf2::native::TravelledSeries& series = demoNetworkSummary.travelledSeries[slot];
      tickPhaseTracks[slot].configure(phaseFirstTick, phaseTickRate, kind,
                                      static_cast<int>(slot));
      for (const tf2::native::TravelledSample& row : series.rows) {
        tickPhaseTracks[slot].appendTravelled(row.tick, row.travelled);
      }
    }
  }
  tf2::native::SoundEventTimeline soundTimeline;
  // TWO ORIGINS, because a demo carries two tick spaces and they are not the
  // same number:
  //   * `firstPacketTick` is the DATA-PACKET ENTRY tick origin. The command 2
  //     block sequence starts at 1 and advances one per recorded packet; view
  //     samples are keyed in that space. It is NOT the server tick origin. The
  //     old comment claimed it was, because the signon block's entry tick
  //     (10252 on snakewater) looks like a server tick; adding it to playback
  //     put every scene query ~10k ticks before the entity history
  //     ("tick-before-history, states=0"). A scene's server tick now comes from
  //     the per-packet table (demoNetworkSummary.packetServerTicks), never from
  //     an offset, because packets drop.
  //     IT IS PER RECORDING, so no number belongs in this comment.
  //   * `soundOriginTick` is the DEMO ENTRY tick origin, because sound events
  //     are tagged with `entry.tick`. The recorded packets carry their own
  //     counter that starts near zero, so the signon tick is *above* the whole
  //     recording and `max(0, tick - origin)` folds it onto tick 0 -- measured
  //     5555 of 5563 events, i.e. a batch flush on the first frame. Measured
  //     here: 0.
  // They were one variable, so fixing the sounds silently emptied the scene
  // (entity snapshots read `tick-before-history`, states=0). Kept separate and
  // both reported so the next reader cannot repeat that.
  // T63-F1: no fallback to the signon tick. A demo with no command 2 data
  // packet has no data-entry origin at all; the scene clock reports that by
  // name (reason=no-data-packets) instead of silently reverting to the
  // server-connect tick that caused the original defect.
  const std::int32_t firstPacketTick = demoNetworkSummary.firstDataEntryTick;
  // T70: hand the ledger the extent and the data-entry origin. originKnown is
  // false when the demo has no command-2 data packet, which is the same
  // condition the scene clock reports as reason=no-data-packets; the ledger
  // then reports origin-unknown instead of subtracting a made-up offset.
  if (demoHeader.valid) {
    g_playbackControl.setDemo(g_playback.endTick, g_playback.tickRate, firstPacketTick,
      firstPacketTick >= 0, g_playback.paused);
    if (g_playback.speed != 1.0) {
      tf2::native::PlaybackRequest request;
      request.kind = tf2::native::PlaybackRequestKind::SetSpeed;
      request.speed = g_playback.speed;
      request.source = "cli";
      applyPlaybackRequest(request);
    }
  } else {
    g_playbackControl.clear();
  }
  bool soundOriginFound = false;
  const std::int32_t soundOriginTick = tf2::native::firstRecordedPacketTick(demoIndex, soundOriginFound);
  // The placement itself (nameless drop, origin subtraction, scheduling) lives in
  // buildSoundTimeline so the probes that answer "what would the product
  // schedule" cannot re-implement it and disagree; see demo_header.h.
  const tf2::native::SoundTimelineBuildCounts soundBuild = tf2::native::buildSoundTimeline(
    demoNetworkSummary.decodedSoundEvents, soundOriginFound, soundOriginTick, g_playback.tickRate,
    soundTimeline);
  const std::size_t soundEventsRead = soundBuild.read;
  const std::size_t soundEventsUnresolved = soundBuild.unresolved;
  const std::size_t soundEventsUnplaceable = soundBuild.unplaceable;
  const std::size_t soundEventsRefused = soundBuild.refused;
  tf2::native::EntitySnapshotReplay destructionSnapshot;
  std::size_t buildingDestructionEffects = 0;
  {
    struct PendingDestruction {
      std::int32_t tick = 0;
      std::uint16_t entityIndex = 0;
    };
    std::vector<PendingDestruction> pendingDestructions;
    std::vector<tf2::native::ArchivedBuildingQuery> queries;
    for (const auto& event : demoNetworkSummary.gameEvents) {
      if (event.name != "object_destroyed") continue;
      for (const auto& [name, value] : event.fields) {
        if (name != "index") continue;
        tf2::native::SoundPlaybackEvent stop;
        const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), stop.entityIndex);
        if (error == std::errc{} && end == value.data() + value.size()
            && stop.entityIndex > 0 && stop.entityIndex < 2048) {
          if (soundOriginFound && tf2::native::soundEventRelativeTick(event.tick, soundOriginTick, stop.tick)) {
            stop.stopEntity = true;
            soundTimeline.add(stop);
          }
          const auto clock = tf2::native::mapPlaybackTickToServerTick(
            demoNetworkSummary.packetServerTicks, demoNetworkSummary.packetServerTickKnown,
            static_cast<double>(event.tick) - firstPacketTick);
          if (!clock.known || clock.tick <= 0.0) break;
          const auto tick = static_cast<std::int32_t>(clock.tick);
          pendingDestructions.push_back({tick, static_cast<std::uint16_t>(stop.entityIndex)});
          tf2::native::ArchivedBuildingQuery q;
          q.tick = tick - 1;
          q.entityIndex = static_cast<std::uint16_t>(stop.entityIndex);
          queries.push_back(q);
        }
        break;
      }
    }
    tf2::native::resolveArchivedBuildingWorldMatrices(demoNetworkSummary, queries);
    for (std::size_t i = 0; i < queries.size(); ++i) {
      std::array<float, 12> world = queries[i].world;
      bool ok = queries[i].resolved;
      if (!ok) {
        if (!queries[i].fallbackNeeded) continue;
        const auto status = destructionSnapshot.read(demoNetworkSummary, queries[i].tick);
        if (status != tf2::native::EntitySnapshotQueryStatus::Available) continue;
        const auto& states = destructionSnapshot.states();
        const auto entity = static_cast<std::size_t>(queries[i].entityIndex);
        if (entity >= states.size() || states[entity].classId < 0) continue;
        const auto classId = static_cast<std::size_t>(states[entity].classId);
        if (classId >= demoNetworkSummary.serverClassSchemas.size()) continue;
        const auto& type = demoNetworkSummary.serverClassSchemas[classId].name;
        if (type != "CObjectSentrygun" && type != "CObjectDispenser"
            && type != "CObjectTeleporter" && type != "CObjectSapper") continue;
        std::string reason;
        if (!tf2::native::resolveEntityWorldMatrix(states, entity, world, reason)) continue;
        ok = true;
      }
      if (ok) {
        tf2::native::ProjectileTimelineEvent effect;
        effect.tick = pendingDestructions[i].tick;
        effect.className = "BuildingDestroyed";
        effect.hasOwner = true;
        effect.owner = pendingDestructions[i].entityIndex;
        effect.hasOrigin = true;
        effect.origin[0] = world[3];
        effect.origin[1] = world[7];
        effect.origin[2] = world[11] + 16.0f;
        demoNetworkSummary.projectileTimeline.push_back(std::move(effect));
        ++buildingDestructionEffects;
      }
    }
  }
  soundTimeline.sortByTick();
  traceFmt("map: building destruction effects=%zu", buildingDestructionEffects);
  const tf2::native::SoundKindCounts soundKindCounts = tf2::native::countSoundKinds(soundTimeline);
  // The timeline build, reported before playback starts. Kept separate from the
  // exit summary because a run that is cut short (--capture-frame, a gate
  // timeout) still has a built timeline, and the fields that describe the build
  // are the ones that say whether the demo's sounds were placed at all.
  traceFmt("audio: timeline firstPacketTick=%d soundOriginTick=%d originFound=%d read=%zu scheduled=%zu"
    " unresolved=%zu unplaceable=%zu refused=%zu kinds=w%zu/f%zu/u%zu/o%zu/v%zu/a%zu/m%zu",
    static_cast<int>(firstPacketTick), static_cast<int>(soundOriginTick), soundOriginFound ? 1 : 0,
    soundEventsRead, soundTimeline.size(), soundEventsUnresolved, soundEventsUnplaceable,
    soundEventsRefused, soundKindCounts.weapon, soundKindCounts.footstep, soundKindCounts.uber,
    soundKindCounts.world, soundKindCounts.voice, soundKindCounts.announcer, soundKindCounts.music);
  tf2::native::TempEffectTimeline effectTimeline;
  for (const auto& source : demoNetworkSummary.tempEntityEvents) {
    tf2::native::addFireBulletsEvent(source, effectTimeline);
    tf2::native::addExplosionEvent(source, effectTimeline);
    tf2::native::addParticleEvent(source, effectTimeline);
  }
  effectTimeline.sortByTick();
  tf2::native::AudioEventScheduler soundScheduler;
  tf2::native::AudioPlayer hitFeedbackPlayers[2];
  for (auto& player : hitFeedbackPlayers) player.setDeviceId(audioDevice);
  tf2::native::WavPcmData hitFeedbackSounds[2];
  if (!audioDisabled) {
    constexpr const char* paths[] = {"ui/hitsound.wav", "ui/killsound.wav"};
    for (std::size_t sound = 0; sound < std::size(paths); ++sound) {
      for (const auto& archive : soundArchives) {
        tf2::native::SoundResource resource;
        if (tf2::native::readSoundResource(*archive, paths[sound], resource)
            && tf2::native::wavPcmIsPlayable(resource.wav)) {
          hitFeedbackSounds[sound] = std::move(resource.wav);
          break;
        }
      }
      traceFmt("audio: pov-feedback asset=%s loaded=%d", paths[sound], hitFeedbackSounds[sound].valid ? 1 : 0);
    }
  }
  struct PovFeedbackEvent { std::int32_t tick, attacker, victim; bool kill; };
  std::vector<PovFeedbackEvent> povFeedbackEvents;
  if (hitFeedbackSounds[0].valid || hitFeedbackSounds[1].valid) {
    for (const auto& damage : damageEvents) {
      if (damage.playerVictim && damage.attacker > 0 && damage.attacker != damage.victim)
        povFeedbackEvents.push_back({damage.tick, damage.attacker, damage.victim, false});
    }
    for (const auto& event : demoNetworkSummary.gameEvents) {
      if (event.name != "player_death") continue;
      int attacker = 0, victim = 0, flags = 0;
      for (const auto& [name, value] : event.fields) {
        int* field = name == "attacker" ? &attacker : name == "userid" ? &victim
          : name == "death_flags" ? &flags : nullptr;
        if (!field) continue;
        const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), *field);
        if (error != std::errc{} || end != value.data() + value.size()) *field = 0;
      }
      if (attacker > 0 && victim > 0 && attacker != victim && (flags & 32) == 0)
        povFeedbackEvents.push_back({event.tick, attacker, victim, true});
    }
    std::stable_sort(povFeedbackEvents.begin(), povFeedbackEvents.end(),
      [](const auto& a, const auto& b) { return a.tick < b.tick; });
  }
  soundScheduler.setDeviceId(audioDevice);
  soundScheduler.setSpatialReference(audioSpatialReference);
  if (audioDisabled) {
    // --audio-disabled: the contract is that waveOutOpen is never called. A
    // sink that resolves each event and then answers `skipped` keeps the tick
    // and event accounting running without a device, and it is not the same
    // as --start-paused: pausing stops the scheduler advancing, this only
    // stops the device from being asked. `skipped` is distinct from `failed`,
    // so the readings can tell "no device by policy" from "resource missing".
    soundScheduler.setOutcomeSink([](const tf2::native::WavPcmData&, float, float) {
      return tf2::native::AudioEventScheduler::PlaybackOutcome::skipped;
    });
  }
  std::unordered_map<std::string, tf2::native::WavPcmData> soundCache;
  constexpr std::size_t kSoundCacheLimit = 32u * 1024u * 1024u;
  constexpr std::size_t kSoundCacheEntryLimit = 512u;
  std::size_t soundCacheBytes = 0;
  std::size_t soundResolutionFailures = 0;
  soundScheduler.setResolver([&soundArchives, &soundCache, &soundCacheBytes,
      &soundResolutionFailures](const std::string& name, tf2::native::WavPcmData& out) {
    const auto cached = soundCache.find(name);
    if (cached != soundCache.end()) { out = cached->second; return true; }
    std::string failure;
    for (const auto& archive : soundArchives) {
      tf2::native::SoundResource resource;
      // The pre-T7 form of this condition also required `codec ==
      // SoundCodec::Wav`, and that test was how "this is audio the output path
      // can play" was spelled while the reader could only turn WAV bytes into
      // PCM. readSoundResource now hands back decoded PCM for MP3 as well, so
      // the same requirement is expressed as what it was always about: the
      // decoded buffer is playable at a rate the output path accepts. Keeping
      // the codec test here would have left this resolver refusing every event
      // the decode had just made playable -- the content map would read
      // `resolved` while the scheduler counted the same event as a missing
      // resource, and nothing would reach the sink.
      if (tf2::native::readSoundResource(*archive, name, resource)
          && resource.wav.valid && tf2::native::wavPcmIsPlayable(resource.wav)) {
        const std::size_t pcmBytes = resource.wav.pcm.size();
        if (soundCache.size() < kSoundCacheEntryLimit && pcmBytes <= kSoundCacheLimit - soundCacheBytes) {
          auto inserted = soundCache.emplace(name, std::move(resource.wav));
          soundCacheBytes += inserted.first->second.pcm.size();
          out = inserted.first->second;
        } else {
          out = std::move(resource.wav);
        }
        return true;
      }
      if (!resource.archivePath.empty()) {
        failure = resource.error.empty() ? "PCM format is not playable" : std::move(resource.error);
      }
    }
    if (soundResolutionFailures < 64) {
      ++soundResolutionFailures;
      traceFmt("audio: resource-refused name=%s reason=%s", name.c_str(),
        failure.empty() ? "sound not found in registered VPK archives" : failure.c_str());
    }
    return false;
  });
  // T31: one line per MP3 event that reached a playback decision. Without it
  // the MP3 chain is only readable as totals, and an MP3 event is one
  // eventsSeen like any other -- a build that stopped decoding MP3 moves no
  // total at all. These lines are the per-event record the gate joins against
  // the content map (tick/index/path) and against the null-sink vs device runs
  // (outcome). Only MP3 is printed: printing every event would bury the record
  // under thousands of lines. The codec tested here is the one the resolver
  // actually produced (WavPcmData::codec), not a guess from the name.
  soundScheduler.setContentObserver([&](const tf2::native::SoundPlaybackEvent& event,
      const tf2::native::WavPcmData& wav, const char* outcomeName) {
    if (wav.codec != tf2::native::SoundCodec::Mp3) return;
    traceFmt("audio: mp3 tick=%d index=%u name=%s pcmBytes=%zu rate=%u channels=%u bits=%u"
      " seconds=%.3f outcome=%s",
      static_cast<int>(event.tick), static_cast<unsigned>(event.soundIndex), event.name.c_str(),
      static_cast<std::size_t>(wav.pcm.size()), static_cast<unsigned>(wav.sampleRate),
      static_cast<unsigned>(wav.channels), static_cast<unsigned>(wav.bitsPerSample),
      tf2::native::wavDurationSeconds(wav), outcomeName);
  });
  std::wstring demoSuffix;
  if (!commandDemo.empty()) {
    if (demoHeader.valid) {
      const auto recording = tf2::native::classifyDemoRecording(demoHeader, demoNetworkSummary);
      g_recordingClassification = recording;
      const char* typeName = recording.label;
      demoSuffix = L" | Demo: " + std::wstring(demoHeader.mapName.begin(), demoHeader.mapName.end())
        + L" " + std::wstring(typeName, typeName + std::strlen(typeName))
        + L" ticks=" + std::to_wstring(demoHeader.ticks)
        + L" commands=" + std::to_wstring(demoIndex.commandCount)
        + L" packets=" + std::to_wstring(demoIndex.packetCount)
        + L" serverinfo=" + std::to_wstring(demoNetworkSummary.serverInfoCount)
        + L" signon=" + std::to_wstring(demoNetworkSummary.signonStateCount)
        + L" state=" + std::to_wstring(demoNetworkSummary.lastSignonState)
        + L" classes=" + std::to_wstring(demoNetworkSummary.serverClassCount)
        + L" setview=" + std::to_wstring(demoNetworkSummary.setViewCount)
        + L" viewent=" + std::to_wstring(demoNetworkSummary.lastViewEntity)
        + L" nettick=" + std::to_wstring(demoNetworkSummary.netTickCount)
        + L" print=" + std::to_wstring(demoNetworkSummary.printCount)
        + L" setconvar=" + std::to_wstring(demoNetworkSummary.setConVarCount)
        + L" convars=" + std::to_wstring(demoNetworkSummary.setConVarPairCount)
        + L" temp=" + std::to_wstring(demoNetworkSummary.tempEntitiesCount)
        + L" teheaders=" + std::to_wstring(demoNetworkSummary.tempEventHeadersDecoded)
        + L" tefail=" + std::to_wstring(demoNetworkSummary.tempEventDecodeFailures)
        + L" teprops=" + std::to_wstring(demoNetworkSummary.tempPropDecodedCount)
        + L" teproj=" + std::to_wstring(demoNetworkSummary.tempClientProjectileCount)
        + L" teparticle=" + std::to_wstring(demoNetworkSummary.tempParticleEffectCount)
        + L" teexplosion=" + std::to_wstring(demoNetworkSummary.tempExplosionCount)
        + L" tebullets=" + std::to_wstring(demoNetworkSummary.tempFireBulletsCount)
        + L" teanim=" + std::to_wstring(demoNetworkSummary.tempPlayerAnimEventCount)
        + L" tefbhits=" + std::to_wstring(demoNetworkSummary.tempFireBulletsFieldHits)
        + L" tepehits=" + std::to_wstring(demoNetworkSummary.tempParticleEffectFieldHits)
        + L" teexhits=" + std::to_wstring(demoNetworkSummary.tempExplosionFieldHits)
        + L" teanimhits=" + std::to_wstring(demoNetworkSummary.tempPlayerAnimEventFieldHits)
        + L" tecached=" + std::to_wstring(demoNetworkSummary.tempEntityEvents.size())
        + L" projectileTimeline=" + std::to_wstring(demoNetworkSummary.projectileTimeline.size())
        + L" assetRefs=" + std::to_wstring(demoNetworkSummary.assetReferences.size())
        + L" modelKnown=" + std::to_wstring(demoNetworkSummary.assetModelIndexKnown)
        + L" weaponKnown=" + std::to_wstring(demoNetworkSummary.assetWeaponKnown)
        + L" itemKnown=" + std::to_wstring(demoNetworkSummary.assetItemDefKnown)
        + L" paintKnown=" + std::to_wstring(demoNetworkSummary.assetPaintKitKnown)
        + L" skinKnown=" + std::to_wstring(demoNetworkSummary.assetSkinKnown)
        + L" qualityKnown=" + std::to_wstring(demoNetworkSummary.assetQualityKnown)
        + L" modelPathKnown=" + std::to_wstring(demoNetworkSummary.assetModelPathKnown)
        + L" weaponClassKnown=" + std::to_wstring(demoNetworkSummary.assetWeaponClassKnown)
        + L" assetUnknown=" + std::to_wstring(demoNetworkSummary.assetIdentityUnknown)
        + L" modelLoose=" + std::to_wstring(modelLooseHits)
        + L" modelVpk=" + std::to_wstring(modelVpkHits)
        + L" modelPathUnknown=" + std::to_wstring(modelUnknownPaths)
        + L" schema=" + std::wstring(itemSchemaStatus.begin(), itemSchemaStatus.end())
        + L" schemaHits=" + std::to_wstring(itemSchemaHits)
        + L" schemaMiss=" + std::to_wstring(itemSchemaMisses)
        + L" tempevents=" + std::to_wstring(demoNetworkSummary.tempEventCount)
        + L" sounds=" + std::to_wstring(demoNetworkSummary.soundMessageCount)
        + L" soundevents=" + std::to_wstring(demoNetworkSummary.soundEventCount)
        + L" sounddecoded=" + std::to_wstring(demoNetworkSummary.decodedSoundEvents.size())
        + L" sounddecodefail=" + std::to_wstring(demoNetworkSummary.decodedSoundEventFailures)
        + L" soundprecache=" + std::to_wstring(demoNetworkSummary.soundPrecache.size())
        + L" soundtablefail=" + std::to_wstring(demoNetworkSummary.soundPrecacheDecodeFailures)
        + L" soundtableid=" + std::to_wstring(demoNetworkSummary.soundPrecacheTableId)
        + L" soundupdates=" + std::to_wstring(demoNetworkSummary.soundPrecacheUpdateCount)
        + L" updateentries=" + std::to_wstring(demoNetworkSummary.lastStringTableUpdateEntries)
        + L" updatebits=" + std::to_wstring(demoNetworkSummary.lastStringTableUpdateBits)
        + L" soundupdate=" + std::to_wstring(demoNetworkSummary.lastStringTableUpdateId)
        + L" updateids=" + (demoNetworkSummary.stringTableUpdateIds.empty() ? L"" : std::to_wstring(demoNetworkSummary.stringTableUpdateIds.front()))
        + L" soundmatch=" + std::to_wstring(demoNetworkSummary.decodedSoundResourceMatches)
        + L" soundmiss=" + std::to_wstring(demoNetworkSummary.decodedSoundResourceMisses)
        + L" voice=" + std::to_wstring(demoNetworkSummary.voiceDataCount)
        + L" updates=" + std::to_wstring(demoNetworkSummary.updateStringTableCount)
        + L" entities=" + std::to_wstring(demoNetworkSummary.packetEntitiesCount)
        + L" entityupdates=" + std::to_wstring(demoNetworkSummary.packetEntityUpdates)
        + L" entityheaders=" + std::to_wstring(demoNetworkSummary.packetEntityHeaderUpdates)
        + L" enters=" + std::to_wstring(demoNetworkSummary.packetEntityEnterCount)
        + L" preserves=" + std::to_wstring(demoNetworkSummary.packetEntityPreserveCount)
        + L" leaves=" + std::to_wstring(demoNetworkSummary.packetEntityLeaveCount)
        + L" deletes=" + std::to_wstring(demoNetworkSummary.packetEntityDeleteCount)
        + L" entityfail=" + std::to_wstring(demoNetworkSummary.packetEntityDecodeFailures)
        + L" epmiss=" + std::to_wstring(demoNetworkSummary.entityPropMissingTableFailures)
        + L" epidx=" + std::to_wstring(demoNetworkSummary.entityPropIndexFailures)
        + L" epval=" + std::to_wstring(demoNetworkSummary.entityPropValueFailures)
        + L" epfirst=" + std::to_wstring(demoNetworkSummary.firstEntityPropFailureTick)
        + L" epent=" + std::to_wstring(demoNetworkSummary.firstEntityPropFailureEntity)
        + L" epclass=" + std::to_wstring(demoNetworkSummary.firstEntityPropFailureClass)
        + L" epidx0=" + std::to_wstring(demoNetworkSummary.firstEntityPropFailureIndex)
        + L" epstage=" + std::wstring(demoNetworkSummary.firstEntityPropFailureStage.begin(), demoNetworkSummary.firstEntityPropFailureStage.end())
        + L" epname=" + std::wstring(demoNetworkSummary.firstEntityPropFailureName.begin(), demoNetworkSummary.firstEntityPropFailureName.end())
        + L" eptype=" + std::to_wstring(demoNetworkSummary.firstEntityPropFailureType)
        + L" epflags=" + std::to_wstring(demoNetworkSummary.firstEntityPropFailureFlags)
        + L" epbits=" + std::to_wstring(demoNetworkSummary.firstEntityPropFailureBits)
        + L" netraw=" + (demoNetworkSummary.lastNetworkTickRawValid ? std::to_wstring(demoNetworkSummary.lastNetworkTickRaw) : L"-1")
        + L" tefirst=" + std::to_wstring(demoNetworkSummary.firstTempEntityFailureTick)
        + L" teclass=" + std::to_wstring(demoNetworkSummary.firstTempEntityFailureClass)
        + L" tebits=" + std::to_wstring(demoNetworkSummary.firstTempEntityFailurePayloadBits)
        + L" testage=" + std::wstring(demoNetworkSummary.firstTempEntityFailureStage.begin(), demoNetworkSummary.firstTempEntityFailureStage.end())
        + L" tename=" + std::wstring(demoNetworkSummary.firstTempEntityFailureName.begin(), demoNetworkSummary.firstTempEntityFailureName.end())
        + L" tetype=" + std::to_wstring(demoNetworkSummary.firstTempEntityFailureType)
        + L" teflags=" + std::to_wstring(demoNetworkSummary.firstTempEntityFailureFlags)
        + L" tepropbits=" + std::to_wstring(demoNetworkSummary.firstTempEntityFailureBits)
        + L" epstate=" + std::to_wstring(demoNetworkSummary.entityUnknownStateFailures)
        + L" ephdr=" + std::to_wstring(demoNetworkSummary.entityUpdateHeaderFailures)
        + L" base=" + std::to_wstring(demoNetworkSummary.instanceBaselineEntryCount)
        + L" baseok=" + std::to_wstring(demoNetworkSummary.instanceBaselineAppliedCount)
        + L" basemiss=" + std::to_wstring(demoNetworkSummary.instanceBaselineLookupMisses)
        + L" baseapplyfail=" + std::to_wstring(demoNetworkSummary.instanceBaselineApplyFailures)
        + L" basefirst=" + std::to_wstring(demoNetworkSummary.firstInstanceBaselineClassId)
        + L" baselook=" + std::to_wstring(demoNetworkSummary.firstInstanceBaselineLookupClassId)
        + L" basetable=" + (demoNetworkSummary.firstInstanceBaselineLookupHasTable ? L"1" : L"0")
        + L" baseentry=" + (demoNetworkSummary.firstInstanceBaselineLookupHasEntry ? L"1" : L"0")
        + L" baseapplied=" + (demoNetworkSummary.firstInstanceBaselineLookupApplied ? L"1" : L"0")
        + L" baseclass=" + std::to_wstring(demoNetworkSummary.firstInstanceBaselineClassId)
        + L" basefail=" + std::to_wstring(demoNetworkSummary.instanceBaselineDecodeFailures)
        + L" basezip=" + std::to_wstring(demoNetworkSummary.instanceBaselineCompressedCount)
        + L" basemagic=" + std::to_wstring(demoNetworkSummary.instanceBaselineMagic)
        + L" basec=" + std::to_wstring(demoNetworkSummary.instanceBaselineCompressedBytes)
        + L" based=" + std::to_wstring(demoNetworkSummary.instanceBaselineDecompressedBytes)
        + L" active=" + std::to_wstring(demoNetworkSummary.activeEntityCount)
        + L" activeMax=" + std::to_wstring(demoNetworkSummary.maxActiveEntityCount)
        + L" histEvents=" + std::to_wstring(demoNetworkSummary.entityHistoryEvents.size())
        + L" histCheckpoints=" + std::to_wstring(demoNetworkSummary.entityHistoryCheckpoints.size())
        + L" histDropped=" + std::to_wstring(demoNetworkSummary.entityHistoryDroppedPackets)
        + L" histDeltaMiss=" + std::to_wstring(demoNetworkSummary.entityHistoryDeltaBaseMisses)
        + L" histGap=" + (demoNetworkSummary.entityHistoryHasGap ? L"1" : L"0")
        + L" eventlists=" + std::to_wstring(demoNetworkSummary.gameEventListCount)
        + L" events=" + std::to_wstring(demoNetworkSummary.gameEventCount)
        + L" eventdefs=" + std::to_wstring(demoNetworkSummary.gameEventDefinitionsParsed)
        + L" eventdecoded=" + std::to_wstring(demoNetworkSummary.gameEventDecoded)
        + L" eventfail=" + std::to_wstring(demoNetworkSummary.gameEventDecodeFailures)
        + L" eventunknown=" + std::to_wstring(demoNetworkSummary.gameEventUnknownId)
        + L" usermsg=" + std::to_wstring(demoNetworkSummary.userMessageCount)
        + L" prefetch=" + std::to_wstring(demoNetworkSummary.prefetchCount)
        + L" stringcmd=" + std::to_wstring(demoNetworkSummary.stringCommandCount)
        + L" fixangle=" + std::to_wstring(demoNetworkSummary.fixAngleCount)
        + L" cvar=" + std::to_wstring(demoNetworkSummary.getCvarValueCount)
        + L" entitymsg=" + std::to_wstring(demoNetworkSummary.entityMessageCount)
        + L" sendtables=" + std::to_wstring(demoNetworkSummary.sendTableCount)
        + L" dtables=" + std::to_wstring(demoNetworkSummary.dataTableDefinitionCount)
        + L" dtprops=" + std::to_wstring(demoNetworkSummary.dataTablePropCount)
        + L" flatprops=" + std::to_wstring(demoNetworkSummary.dataTableFlattenedPropCount)
        + L" dtclasses=" + std::to_wstring(demoNetworkSummary.dataTableServerClassCount)
        + L" unknown0=" + (demoNetworkSummary.unknownMessageTypes.empty() ? L"" : std::to_wstring(demoNetworkSummary.unknownMessageTypes.front()))
        + L" tables=" + std::to_wstring(demoNetworkSummary.stringTableCount)
        + L" table0=" + (demoNetworkSummary.stringTableNames.empty() ? L"" : std::wstring(demoNetworkSummary.stringTableNames.front().begin(), demoNetworkSummary.stringTableNames.front().end()))
        + L" servermap=" + std::wstring(demoNetworkSummary.serverMap.begin(), demoNetworkSummary.serverMap.end())
        + L" stv=" + (demoNetworkSummary.serverInfoHltv ? L"1" : L"0")
        + L" replaybit=" + (demoNetworkSummary.serverInfoReplayBit ? L"1" : L"0")
        + L" views=" + std::to_wstring(demoNetworkSummary.viewSamples.size());
    } else {
      demoSuffix = L" | Demo error: " + std::wstring(demoHeader.error.begin(), demoHeader.error.end());
    }
  }
  const std::string lightmapStateNarrow = tf2::native::BspParser::lightmapModeName(displayMap.lightmapMode);
  const std::wstring lightmapState(lightmapStateNarrow.begin(), lightmapStateNarrow.end());
  const std::wstring lightmapTone = displayMap.lightmapMode == tf2::native::BspLightmapMode::RgbExp32 ? L" tone=ldr-clamp" : L"";
  const std::wstring title = assets.valid()
    ? std::wstring(tf2::native::uiText(tf2::native::UiTextId::TfConnectedTitle)) + assets.tfDirectory.wstring()
      + L" [VPK entries: " + std::to_wstring(indexedVpkEntries)
      + (refusedVpkCount ? (L", VPK refused: " + std::to_wstring(refusedVpkCount)) : std::wstring())
      + L", VTF: " + (displayWidth ? std::to_wstring(displayWidth) + L"x" + std::to_wstring(displayHeight) : L"fallback")
      + L", VMT: " + (displayShader.empty() ? L"unparsed" : std::wstring(displayShader.begin(), displayShader.end()))
      + L"/" + (displayBaseTexture.empty() ? L"no base texture" : std::wstring(displayBaseTexture.begin(), displayBaseTexture.end()))
      + L", BSP: " + (displayMap.valid ? std::to_wstring(displayMap.triangleCount) + L" tris" : (L"invalid/" + std::wstring(displayMap.error.begin(), displayMap.error.end())))
      + L", lightmap: samples=" + std::to_wstring(displayMap.lightmapSampleCount)
      + L" faces=" + std::to_wstring(displayMap.lightmapFaceCount)
      + L" tris=" + std::to_wstring(displayMap.lightmapTriangleCount)
      + L" bytes=" + std::to_wstring(displayMap.lightmapBytes)
      + L" state=" + lightmapState + lightmapTone
      + L" atlas=" + std::to_wstring(displayMap.lightmapAtlasWidth) + L"x" + std::to_wstring(displayMap.lightmapAtlasHeight)
      + L", mapmat: " + (mapMaterialName.empty() ? L"none" : std::wstring(mapMaterialName.begin(), mapMaterialName.end()))
      + L", deps: base2=" + (mapBaseTexture2Declared ? (mapBaseTexture2Found ? L"ok" : L"missing") : L"none")
      + L" bump=" + (mapBumpMapDeclared ? (mapBumpMapFound ? L"ok" : L"missing") : L"none")
      + L", maptex: " + (mapWidth ? std::to_wstring(mapWidth) + L"x" + std::to_wstring(mapHeight) : L"fallback") + L"]"
    : (commandTfRoot.empty()
        ? std::wstring(tf2::native::uiText(tf2::native::UiTextId::TfNotFoundTitle))
        : std::wstring(tf2::native::uiText(tf2::native::UiTextId::TfNotFoundPrefix)) + commandTfRoot.wstring());
  const std::wstring titleBase = title + demoSuffix;
  auto entitySnapshotStatus = tf2::native::EntitySnapshotQueryStatus::NoHistory;
  // How far behind the requested tick the drawn snapshot is. Non-zero means the
  // entity picture is frozen at an older snapshot, so this is the number that
  // says whether what is on screen is tick-exact -- without it `entity=checkpoint`
  // reads the same for a 5-tick-old snapshot and a 13-minute-old one.
  std::int32_t entitySnapshotStaleness = 0;
  std::size_t hudAudioPlayed = 0;
  std::size_t hudAudioMissing = 0;
  std::size_t hudTrailVertices = 0;
  // T53: how many retained rows the trajectory pass sampled this scene tick and
  // how many vertices it submitted. Two separate readings on purpose -- the first
  // is the quality tier's effect on the DATA, the second is the pass's effect on
  // the frame, and a quality knob that moved one without the other would be
  // decorative.
  std::size_t hudTrajectoryPoints = 0;
  std::size_t hudTrajectoryVertices = 0;
  tf2::native::TrajectoryBuildStats hudTrajectoryStats;
  std::size_t hudEffectsDue = 0;
  tf2::native::PlaybackHudState hudState;
  std::int32_t workspaceHudEntity = -1;
  // Standalone --model skinning readings, filled by reloadGpuResources() and
  // read by the title below. The single-model path is a second skinning
  // contract (one skeleton in b1) and it keeps its own readings rather than
  // sharing the entity counters, so a title can never mix the two.
  std::string modelSkinSource = "none";
  std::string modelSkinReason;
  int modelSkinFrame = 0;
  int modelSkinFrameCount = 0;
  std::size_t modelSkinBones = 0;
  std::size_t modelSkinUploaded = 0;
  // The title is a pure function of the playback state, so the last string is
  // kept and SetWindowTextW is only called when the string actually moves.
  // Without this the title was rebuilt and pushed once per loop iteration --
  // ~1000/s idle -- for a string that changes only when a tick changes.
  std::wstring lastTitle;
  ULONGLONG nextTitleRefresh = 0;
  const auto refreshWindowTitle = [&]() -> bool {
    if (!g_playback.enabled) {
      if (lastTitle == titleBase) return false;
      SetWindowTextW(window, titleBase.c_str());
      lastTitle = titleBase;
      return true;
    }
    if (interactivePlayback) {
      const ULONGLONG now = GetTickCount64();
      if (now < nextTitleRefresh) return false;
      nextTitleRefresh = now + 250;
    }
    if (!g_playback.anchorValid || g_playback.tick < g_playback.anchorLookupTick
        || g_playback.tick - g_playback.anchorLookupTick >= 32) {
      g_playback.anchorValid = tf2::native::findDemoPacketAtOrBeforeTick(demoIndex, g_playback.tick, g_playback.anchor);
      g_playback.anchorLookupTick = g_playback.tick;
    }
    const std::wstring anchorSuffix = g_playback.anchorValid
      ? L" anchorAbs=" + std::to_wstring(g_playback.anchor.tick) + L"@" + std::to_wstring(g_playback.anchor.offset)
      : L" anchor=none";
    // T70: requested vs actual on the title, because the task's whole point is
    // that those two numbers are allowed to differ (clamping, an interrupted
    // seek, a frame that has not resolved yet). "req" is the last tick a
    // request asked for; "act" is the last tick a request actually landed on;
    // "frame" is what the scene resolve said about that landing.
    const tf2::native::PlaybackReadings playbackReadings = g_playbackControl.readings();
    const tf2::native::FrameLanding playbackLastFrame = g_playbackControl.lastFrame();
    const auto frameStatusText = [](tf2::native::FrameStatus status) {
      const char* name = tf2::native::PlaybackControl::frameStatusName(status);
      return std::wstring(name, name + std::strlen(name));
    };
    const std::wstring playbackSuffix = L" playback=" + std::to_wstring(g_playback.tick) + L"/" + std::to_wstring(g_playback.endTick)
      + L" req=" + (playbackReadings.lastRequestedTick >= 0
          ? std::to_wstring(playbackReadings.lastRequestedTick) : std::wstring(L"none"))
      + L" act=" + (playbackReadings.lastLandedTick >= 0
          ? std::to_wstring(playbackReadings.lastLandedTick) : std::wstring(L"none"))
      + L" frame=" + frameStatusText(playbackReadings.lastFrameStatus)
      + L" fdelta=" + (playbackLastFrame.valid && playbackLastFrame.frameDelta >= 0
          ? std::to_wstring(playbackLastFrame.frameDelta) : std::wstring(L"na"))
      + L" speed=" + std::to_wstring(g_playback.speed) + L" rate=" + std::to_wstring(g_playback.tickRate)
      + anchorSuffix + (g_playback.reverse ? L" reverse" : L" forward")
      + (g_playback.paused ? L" paused" : L" playing")
      + L" HUD[" + [&]() {
          // The five fields a gate asserts on -- tick, demo name, playback
          // state, camera mode, error status -- are composed by
          // composePlaybackHudLine (native_ui), the same function the probe
          // pins, so the product title and the probe-tested format cannot
          // drift apart. The demo name is the file stem (what the player
          // picked), not the map the server reported -- demoSuffix already
          // carries the map name.
          const std::string hudStateName = g_playback.paused ? "paused"
            : (g_playback.reverse ? "reverse" : "playing");
          const char* hudCameraName = tf2::native::cameraModeName(g_cameraMode.mode());
          const std::string hudDemoName = commandDemo.empty()
            ? std::string("-")
            // u8string(), not an iterator cast of wstring(): the wide->narrow
            // iterator cast loses data (C4244) and the gate builds are /W4.
            // Non-ASCII file names arrive UTF-8 here, matching how the title
            // already carries every other narrow string.
            : commandDemo.filename().u8string();
          const std::string hudError = g_nativeUi ? g_nativeUi->snapshot().error : std::string{};
          const std::string composed = tf2::native::composePlaybackHudLine(
            {g_playback.tick, hudDemoName, hudStateName, hudCameraName, hudError});
          return std::wstring(composed.begin(), composed.end());
        }()
      + L" speed=" + std::to_wstring(g_playback.speed)
      + L" entity=" + std::wstring(entitySnapshotStatusName(entitySnapshotStatus))
      + L" stale=" + std::to_wstring(entitySnapshotStaleness)
      + L" audio=" + std::to_wstring(hudAudioPlayed) + L"/" + std::to_wstring(hudAudioMissing)
      + L" health=" + (hudState.healthKnown ? std::to_wstring(hudState.health) : L"?")
      + L" team=" + (hudState.teamKnown ? std::to_wstring(hudState.team) : L"?")
      + L" class=" + (hudState.classKnown ? std::to_wstring(hudState.playerClass) : L"?")
      + L" clip=" + (hudState.clipKnown ? std::to_wstring(hudState.clip) : L"?")
      + L" uber=" + (hudState.uberKnown ? std::to_wstring(hudState.uberCharge) : L"?")
      + L" snd=" + std::to_wstring(soundKindCounts.weapon) + L"/"
      + std::to_wstring(soundKindCounts.footstep) + L"/" + std::to_wstring(soundKindCounts.uber)
      + L" fxDue=" + std::to_wstring(hudEffectsDue)
      + L" trailVerts=" + std::to_wstring(hudTrailVertices) + L"/1024"
      // T53: the observed-trajectory pass, reported SEPARATELY from trailVerts
      // above. Two counters rather than one sum, so "the new pass moved the old
      // one" is a reading. The other fields are the filter's own accounting: a
      // run that drew nothing says whether it was off, empty, or filtered out.
      + L" trackVerts=" + std::to_wstring(hudTrajectoryVertices)
      + L" trackPoints=" + std::to_wstring(hudTrajectoryPoints)
      + L" trackRows=" + std::to_wstring(hudTrajectoryStats.rowsAvailable)
      + L" trackFiltered=" + std::to_wstring(hudTrajectoryStats.rowsFilteredOut)
      + L" trackLifetimes=" + std::to_wstring(hudTrajectoryStats.lifetimes)
      + L" trackOwners=" + std::to_wstring(hudTrajectoryStats.ownersRepresented)
      + L" trackLinger=" + std::to_wstring(hudTrajectoryStats.lingerTicks)
      + L" cache=" + std::wstring(cacheStatus.begin(), cacheStatus.end())
      + (cacheDirectory.empty() ? L"" : L"@" + cacheDirectory.wstring())
      + L" hash=" + std::wstring(hashStatus.begin(), hashStatus.end())
      + (demoSha256.empty() ? L"" : L":" + std::wstring(demoSha256.begin(), demoSha256.end()))
      + L" modelMissing=" + std::to_wstring(modelCompanionMissing)
      + L" vpkHits=" + std::to_wstring(modelVpkHits)
      + L" attachment=" + std::wstring(modelAttachmentStatus == tf2::native::ModelFeatureStatus::Available ? L"available" : modelAttachmentStatus == tf2::native::ModelFeatureStatus::Missing ? L"missing" : L"unknown")
      + L" bodygroup=" + std::wstring(modelBodygroupStatus == tf2::native::ModelFeatureStatus::Available ? L"available" : modelBodygroupStatus == tf2::native::ModelFeatureStatus::Missing ? L"missing" : L"unknown")
      + L" viewmodel=" + std::wstring(modelViewModelStatus == tf2::native::ModelFeatureStatus::Available ? L"available" : modelViewModelStatus == tf2::native::ModelFeatureStatus::Missing ? L"missing" : L"unknown")
      + L" entityMeshes=" + std::to_wstring(renderer.entityModelMeshCount())
      + L" entityModels=" + std::to_wstring(renderer.entityModelInstanceCount())
      // Instances and instance SLOTS are two readings and stay two. A draw range
      // carries the same instance once per material run, so summing the runs over
      // the ranges counted 201 for the 96 instances that were drawn, and the
      // "N/N textured" reading could never be true again (2026-10-28). The
      // denominator of entityMaterials is the instance count; this field is the
      // slot count, published so the two cannot be mistaken for each other.
      + L" entitySlots=" + std::to_wstring(renderer.entityModelInstanceSlotCount())
      + L" entityModelVerts=" + std::to_wstring(renderer.entityModelVertexCount())
      + L" entityMaterials=" + std::to_wstring(renderer.entityModelTexturedInstanceCount()) + L"/" + std::to_wstring(renderer.entityModelInstanceCount())
      + L" entityMaterialRanges=" + std::to_wstring(renderer.entityModelTexturedRangeCount()) + L"/" + std::to_wstring(renderer.entityModelDrawRangeCount())
      + L" entityMaterialModels=" + std::to_wstring(entityMaterialUploadedModels) + L"/" + std::to_wstring(preparedEntityMeshes.size())
      + L" entityPaintedSlots=" + std::to_wstring(entityPaintedSlotCount)
      // Animation, stated as the readings a gate can assert from outside the
      // process: how many instances actually got a pose, how many bones went to
      // the GPU, and -- when none did -- which model and which reason.
      + L" animSkinned=" + std::to_wstring(animationStats.instancesSkinned)
      + L"/" + std::to_wstring(animationStats.instancesSkinned + animationStats.instancesBindPose)
      + L" animBones=" + std::to_wstring(animationStats.boneMatricesUploaded)
      + L" animSeq=" + std::to_wstring(animationStats.lastSequence)
      + L" animFrame=" + std::to_wstring(animationStats.lastFrame) + L"/" + std::to_wstring(animationStats.lastFrameCount)
      + L" animSource=" + std::wstring(animationStats.lastStatus.begin(), animationStats.lastStatus.end())
      + L" animBindings=" + std::to_wstring(animationStats.bindingsUsable) + L"/" + std::to_wstring(animationStats.bindingsResolved)
      + L" animCache=" + std::to_wstring(animationStats.cacheHits)
      + L" animAdv=" + std::to_wstring(animationStats.frameAdvances)
      + L" animWitness=" + std::wstring(animationStats.witnessModel.empty()
          ? L"-" : std::wstring(animationStats.witnessModel.begin(), animationStats.witnessModel.end()))
      + L" gpuSkin=" + std::to_wstring(renderer.entitySkinnedInstanceCount()) + L"/" + std::to_wstring(renderer.entityBoneMatrixCount())
      + L" posePreflight=" + (modelPosePreflight ? L"ready" : L"unknown")
      // The standalone --model skinning contract, reported separately from the
      // entity counters above so the two can never be read as one number.
      + L" modelSkin=" + std::wstring(modelSkinSource.begin(), modelSkinSource.end())
      + L" modelSeq=" + std::to_wstring(modelSequence)
      + L" modelFrame=" + std::to_wstring(modelSkinFrame) + L"/" + std::to_wstring(modelSkinFrameCount)
      + L" modelBones=" + std::to_wstring(modelSkinUploaded) + L"/" + std::to_wstring(modelSkinBones)
      + L" bones=" + std::to_wstring(modelBoneCount)
      + L" attachments=" + std::to_wstring(modelAttachmentCount)
      + L" bodyParts=" + std::to_wstring(modelBodyPartCount)
      + L" resources=" + ((modelCompanionMissing == 0 && demoNetworkSummary.decodedSoundResourceMisses == 0) ? L"ok" : L"missing") + L"]"
      + L" export=unavailable(native-encoder-missing)";
    // T70: the playback readings come BEFORE the demo summary, not after it.
    // traceFmt keeps 2048 bytes; the demo summary alone is longer than that, so
    // when the playback segment was appended last the trace showed the demo
    // counters and then "...[TRUNCATED]" -- the requested/actual ticks a user
    // reads were never in the line at all. The window caption had the same
    // shape: 3 KB of decode counters before the one number the player wanted.
    // Ordering, not a bigger buffer, is the fix: the short fields a person reads
    // stay in the caption, the diagnostics follow and may be cut.
    // NOT named `title`: a declaration's own name is in scope in its
    // initialiser, so `std::wstring title = title + ...` copies an
    // uninitialised string onto itself. That is undefined behaviour and it
    // did not fail loudly -- the product threw 0xE06D7363 partway through the
    // run and every title reading vanished from the trace.
    std::wstring fullTitle = title + playbackSuffix + demoSuffix;
    if (fullTitle == lastTitle) return false;
    SetWindowTextW(window, fullTitle.c_str());
    // T53: THE TITLE IS THE ONLY ASSEMBLY POINT FOR THE HUD READINGS, and under
    // --hidden-window nothing ever reads a window caption. A gate that wants to
    // assert "the flag set the field it claims to set" therefore had no channel
    // at all: --capture-frame writes a BMP, and an on/off flag pair on a demo
    // with no projectile at the capture tick produces byte-identical frames.
    //
    // So the same string goes to the trace, once per CHANGE (matching the
    // SetWindowTextW above) rather than once per frame.
    // The caption is wide and the demo path inside it can be outside ASCII, so
    // the trace copy is transcoded instead of narrowed one wchar_t per char: the
    // iterator-pair constructor truncates every code unit, which is both lossy
    // in the trace file and the instantiation behind the C4244 in <xutility>.
    const int titleBytes = WideCharToMultiByte(CP_UTF8, 0, fullTitle.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string titleNarrow(static_cast<std::size_t>(titleBytes > 1 ? titleBytes - 1 : 0), '\0');
    if (titleBytes > 1) {
      WideCharToMultiByte(CP_UTF8, 0, fullTitle.c_str(), -1, titleNarrow.data(), titleBytes, nullptr, nullptr);
    }
    traceFmt("title: %s", titleNarrow.c_str());
    lastTitle = std::move(fullTitle);
    return true;
  };
  refreshWindowTitle();
  // D-95 (J): a capture run asks the device not to optimize across its internal
  // threads. The flag can only be chosen at device creation, which is the call in
  // the block below; every non-capture run keeps flag 0, i.e. today's device.
  const bool captureDeviceRequested = !captureFramePath.empty()
    || !captureSequenceDir.empty() || captureTick >= 0;
  if (captureWarp && (!hiddenWindow || !captureDeviceRequested)) {
    OutputDebugStringW(L"TF2 Demo Player: --capture-warp requires a hidden capture.\n");
    return 13;
  }
  renderer.setDeterministicDeviceScheduling(captureDeviceRequested);
  renderer.setUseWarpDevice(captureWarp);
  // D2D step 2: Direct2D interop needs BGRA support on the shared device. The
  // flag is off in every non-D2D run, so their device creation is unchanged.
  renderer.setDirect2DInterop(g_d2dShellMode);
  if (launcherSurface) {
    g_launcherImport.progress = 60;
    if (!launcherSurface->pump(window, g_d2dRuntime, true)) return 0;
    g_d2dRuntime.disable();
    launcherSurface.reset();
    g_d2dRuntime.enable(d2dCallbacks, window);
  }
  {
    const RendererHudInitInputs rendererHudInit{
        renderer,
        window,
        hudRoot,
        hudLayout,
        hudScale,
        hudScaleGiven,
        hudOnGiven,
        hudOn,
        hudResetRequested,
        hudApplyRequested,
    };
    if (!initializeRendererAndHud(rendererHudInit)) {
      DestroyWindow(window);
      return 12;
    }
  }
  // D2D step 2: the hook is installed only after the device exists and only in
  // D2D mode. It survives a device-recovery re-initialize because the renderer
  // object is the same; the runtime re-binds when the raw device pointer moves.
  if (g_d2dRuntime.enabled()) {
    renderer.setPrePresentHook(&d2dPrePresentCallback, nullptr);
    // The switch field names where the mode came from, not which switch exists:
    // "d2d-default" is the shipped path now, so a reader counting default runs
    // does not have to infer it from an argument nobody passed.
    traceFmt("ui: shell mode=d2d switch=%s size=940x640", g_d2dShellModeReason);
  }
  tf2::native::FramePacingMonitor framePacingMonitor;
  int sm5Samples = 0;
  double sm5SumPre = 0.0, sm5SumSnap = 0.0, sm5SumBuild = 0.0, sm5SumAttach = 0.0;
  double sm5SumDynBrush = 0.0, sm5SumPlayerAnim = 0.0, sm5SumStaticProp = 0.0;
  std::int32_t cachedBrushEntityTick = -1;
  std::size_t cachedBrushEntityStatesSize = 0;
  std::unordered_map<std::int32_t, std::int32_t> cachedBrushEntityByModel;
  std::int32_t cachedSceneTextTick = -1;
  bool cachedSceneTextOverlay = false;
  bool cachedSceneTextStack = false;
  bool cachedSceneTextValid = false;
  std::int32_t cachedWorkspaceRosterTick = -1;
  std::int32_t cachedWorkspaceRosterTarget = -2;
  int cachedWorkspaceRosterMode = -1;
  bool cachedWorkspaceRosterValid = false;
  struct StaticPropTemplate { bool valid = false; tf2::native::EntityModelDrawInstance draw; };
  std::vector<StaticPropTemplate> cachedStaticPropTemplates;
  std::size_t cachedStaticPropCount = 0;
  std::size_t cachedStaticPropMeshCount = 0;
  bool cachedStaticPropDaPreset = false;
  const void* cachedStaticPropMapPtr = nullptr;
  double sm5SumAnim = 0.0, sm5SumUp = 0.0, sm5SumPost = 0.0;
  renderer.setFrameTimingEnabled(tf2::native::main_internal::traceActive() || framePacingMonitor.enabled());
  renderer.setGpuFrameTimingEnabled(interactivePlayback && tf2::native::main_internal::traceActive());
  // D-95 (J) reading: the flags the device was created with and the adapter it
  // landed on. One line per run, none at all when the trace is closed.
  traceFmt("gpu: deviceFlags=0x%x capture=%d adapter=%s",
    renderer.deviceCreationFlags(), captureDeviceRequested ? 1 : 0,
    renderer.deviceAdapterName().empty() ? "-" : renderer.deviceAdapterName().c_str());
  renderer.setWorldMaterialParams(mapMaterialParams);
  // T54: the scripted panel sequence runs once the renderer and the window are
  // fully alive -- the script pumps messages, and a WM_SIZE delivered to an
  // uninitialized renderer would be a resize the player never asked for. It
  // runs before the playback loop so the trace lines describe the panel that
  // the loop then measures.
  if (!g_logsPanelOptions.script.empty()) {
    traceFmt("%s", tf2::native::logsPanelRuntimeLine().c_str());
    tf2::native::logsPanelRunScript(window);
    traceFmt("%s", tf2::native::logsPanelSummaryLine().c_str());
  }
  tf2::native::ModelMetadata modelMetadata;
  bool modelReady = false;
  if (!commandModel.empty()) {
    auto inspection = tf2::native::ModelLoader::inspect(commandModel);
    // A game model lives *inside* a VPK, which the loose-file inspect cannot
    // see. Without this fallback `--model` was only usable with loose custom
    // content under tf/download, and every model that actually ships with the
    // game (models/player/scout.mdl, models/weapons/...) came back with zero
    // bones and no way to tell "not installed" from "wrong loader". The path is
    // reduced to the VPK form first, then read through the same archive set the
    // entity path uses.
    if (!inspection.metadata.valid) {
      const std::string relative = normalizedModelPath(commandModel.string(), assets.tfDirectory);
      const tf2::native::VpkArchiveSet& archives = assets.archives();
      std::vector<std::filesystem::path> holders;
      archives.collectContaining(relative, holders);
      for (const auto& archivePath : holders) {
        const tf2::native::VpkArchive* archive = archives.find(archivePath);
        if (archive == nullptr || !archive->contains(relative)) continue;
        auto vpkInspection = tf2::native::ModelLoader::inspectVpk(*archive, relative);
        if (vpkInspection.metadata.valid) { inspection = std::move(vpkInspection); break; }
      }
    }
    if (!inspection.metadata.valid) {
      // A `--model` that resolves to nothing has to say so. Otherwise the run is
      // a silent no-op: no bone upload and no `gpu: model skin` line, and the
      // only difference from a correct run is a line that is *absent* -- which
      // reads identically to "this path was never asked to do anything". The
      // loose reader and the VPK reader disagree about where a model lives, so
      // the reason matters: "not installed" and "wrong loader" are different
      // defects and only one of them is fixable here.
      traceFmt("gpu: model inspect path=%s valid=0 mdl=%d mdlReason=%s vvd=%d vtx=%d",
        commandModel.string().c_str(),
        static_cast<int>(inspection.mdl.exists), inspection.mdl.diagnostic.c_str(),
        static_cast<int>(inspection.vvd.exists), static_cast<int>(inspection.vtx.exists));
    }
    modelAttachmentStatus = inspection.attachmentStatus;
    modelBodygroupStatus = inspection.bodygroupStatus;
    modelViewModelStatus = inspection.viewModelStatus;
    modelBoneCount = inspection.metadata.bones.size();
    modelAttachmentCount = inspection.metadata.attachments.size();
    modelBodyPartCount = inspection.metadata.bodyParts.size();
    modelCompanionMissing = static_cast<std::size_t>(!inspection.vvd.exists)
      + static_cast<std::size_t>(!inspection.vtx.exists && !inspection.vtxDx80.exists && !inspection.vtxSw.exists);
    modelVpkHits = inspection.metadata.valid && inspection.mdl.diagnostic.find("VPK") != std::string::npos ? 1u : 0u;
    if (!inspection.metadata.indices.empty()) {
      std::string modelError;
      modelReady = tf2::native::ModelLoader::buildBindPoseMesh(inspection.metadata, 0, modelError);
      modelPosePreflight = inspection.mdl.signatureValid && inspection.vvd.signatureValid
        && modelReady && modelBoneCount > 0;
      modelMetadata = std::move(inspection.metadata);
    }
  }
  // ---- First-person ViewModel (T2) ----------------------------------------
  // Built once, here, rather than per frame. The plan is explicit that the model
  // path, the companion status, the mesh, the attachment table and the bone
  // mapping are resolved when the demo or the TF root changes -- this run has
  // exactly one of each, so "once at startup" *is* the cache. Nothing below
  // re-opens the VPK or re-parses the MDL.
  tf2::native::ViewModelRequest viewModelRequest;
  const bool viewModelRequested = !commandViewModel.empty();
  bool viewModelMeshUploaded = false;
  // The pass state that survives the GPU upload. The animation fields are
  // refreshed on every scene update, so what the upload produced has to live
  // outside the reload lambda -- a local there would be thrown away on the first
  // frame after the upload and every later frame would draw with a
  // default-constructed state.
  tf2::native::ViewModelDrawState viewModelBaseState;
  // The transform the pass consumes, read off a request. Shared by the
  // `--viewmodel` model and the entity's own model so the two cannot disagree
  // about how an attachment becomes a draw state: `mstudioattachment_t::local`
  // as a row-major 3x4, the three basis vectors as its columns and the origin as
  // its translation column -- the "attachment local -> owning bone / model space"
  // stage of the chain.
  const bool viewModelPreferMatchingGrip = (interactivePlayback || useFirstPersonEntityModel)
      && viewModelWeaponAttachMode == ViewModelWeaponAttachMode::Automatic;
  const auto viewModelDrawStateFor = [&](const tf2::native::ViewModelRequest& request, bool leftHand) {
    return buildViewModelDrawState(request, leftHand,
      viewModelWeaponAttachMode == ViewModelWeaponAttachMode::Bone, viewModelPreferMatchingGrip);
  };
  // The entity's own model: built and uploaded at most once per distinct path,
  // and rebuilt only when the path changes. `requestedPath` starts empty, which
  // is not a path any entity can name, so the first scene update always builds.
  //
  // It cannot be built in the startup block with `--viewmodel`: this path comes
  // from a demo entity, and at that point no demo packet has been read. That is
  // also why the upload lives on this side -- the mesh is a property of the
  // recording, not of the command line.
  struct ViewModelCompanionCache {
    std::string requestedPath;
    bool loading = false;
    tf2::native::ViewModelRequest request;
    tf2::native::ViewModelDrawState baseState;
  };
  ViewModelCompanionCache viewModelCompanion;
  // Retain a small LRU of undecoded requests. GPU uploads can still read the
  // original VTF after a device reset, without reloading each model on a swap.
  ObservedViewModelCache viewModelRequestCache;
  const auto observedViewModelHand = viewModelLeftHand
    ? tf2::native::ViewModelHand::Left : tf2::native::ViewModelHand::Right;
  const auto observedViewModelFov = [&]() {
    return viewModelFovGiven ? viewModelFov : persistent.render.viewModelFov;
  };
  const auto requestObservedViewModel = [&](ObservedViewModelCache::Slot slot,
      const std::string& path) {
    return viewModelRequestCache.request(slot, assets, path,
      observedViewModelHand, observedViewModelFov(), interactivePlayback);
  };
  tf2::native::ViewModelRequest viewModelOffhandRequest;
  std::string viewModelOffhandPath;
  bool viewModelOffhandUploaded = false;
  tf2::native::ViewModelRequest viewModelWeaponAttachRequest;
  std::string viewModelWeaponAttachPath;
  bool viewModelWeaponAttachUploaded = false;
  tf2::native::AnimationSequenceTransition viewModelAnimTransition;
  // The primary slot has one vertex buffer, so its model has to be the one
  // in it. This records which mesh is in it, and it is why a switch in either
  // direction -- `--viewmodel` -> companion, or companion -> `--viewmodel` when a
  // recording's entity stops naming a model -- re-uploads instead of drawing the
  // new state through the old model's geometry. Empty means "nothing is in it",
  // which is what a device reset leaves behind.
  std::string viewModelMeshBufferPath;
  // Which material table the periodic trace should describe. Filled by the scene
  // update, which is the only place that knows whether `--viewmodel`'s own model
  // or the entity's companion won; a lambda reading `viewModelRequest` directly
  // would report the model the pass was *told* to draw on a run where it drew the
  // recording's. A pointer rather than a copy, because the tables own the slot
  // vectors and the two requests outlive every frame.
  using tf2::native::main_internal::ViewModelMaterialReadings;
  using tf2::native::main_internal::ViewModelWeaponBodyCache;
  using tf2::native::main_internal::WeaponSwitchRuntime;
  ViewModelMaterialReadings viewModelMaterialReadings;
  tf2::native::Renderer::ViewModelMaterialEffects viewModelEffectsReadings;
  std::int32_t viewModelEffectsSlot = -1;
  bool viewModelEffectsMaterialParsed = false;
  std::string viewModelLightwarpVmtValue;
  std::string viewModelLightwarpVtfPath;
  std::string viewModelLightwarpState = "Absent";
  std::uint32_t viewModelMeshBufferBody = 0u;
  const auto makeViewModelLoaderCfg = [&]() {
    tf2::native::main_internal::ViewModelMeshLoaderConfig cfg;
    cfg.flatColor = viewModelFlatColor;
    cfg.interactivePlayback = interactivePlayback;
    cfg.materialSlotOverride = viewModelMaterialSlotOverride;
    cfg.materialMissingSlot = viewModelMaterialMissingSlot;
    cfg.selfillumForce = viewModelSelfillumForce;
    cfg.phongGiven = viewModelPhongGiven;
    cfg.phongRequested = viewModelPhongRequested;
    cfg.bumpGiven = viewModelBumpGiven;
    cfg.bumpRequested = viewModelBumpRequested;
    cfg.selfillumGiven = viewModelSelfillumGiven;
    cfg.selfillumRequested = viewModelSelfillumRequested;
    cfg.lightingPresetCleanMatte = tf2::native::main_internal::g_cliLightingPresetGiven && tf2::native::main_internal::g_cliLightingPresetCleanMatte;
    cfg.weaponFlatColor = viewModelWeaponFlatColor;
    cfg.weaponMaterialSlotOverride = viewModelWeaponMaterialSlotOverride;
    return cfg;
  };
  const auto ensureViewModelMesh = [&](const std::string& path,
      tf2::native::ViewModelRequest& request, std::uint32_t body = 0u) {
    return tf2::native::main_internal::ensureViewModelMesh(
      renderer, assets, path, request, body, makeViewModelLoaderCfg(),
      viewModelMeshBufferPath, viewModelMeshBufferBody, viewModelMaterialReadings,
      {viewModelEffectsReadings, viewModelEffectsSlot, viewModelEffectsMaterialParsed,
       viewModelLightwarpVmtValue, viewModelLightwarpVtfPath, viewModelLightwarpState},
      {g_perfScene.active, &g_perfScene.vmBaseDecodeMs, &g_perfScene.vmBumpDecodeMs, &g_perfScene.vmTexUploadMs});
  };
  ViewModelWeaponBodyCache viewModelWeaponBody;
  std::string viewModelWeaponMeshBufferPath;
  const auto ensureViewModelWeaponMesh = [&](const std::string& path,
      tf2::native::ViewModelRequest& request,
      const std::vector<tf2::native::ModelDrawVertex>& vertices, bool& uploaded) {
    return tf2::native::main_internal::ensureViewModelWeaponMesh(
      renderer, path, request, vertices, makeViewModelLoaderCfg(),
      viewModelWeaponBody, viewModelWeaponMeshBufferPath,
      viewModelWeaponStats.lastRuntimeFailure, viewModelWeaponStats.lastUnboundReason,
      {g_perfScene.active, &g_perfScene.vmBaseDecodeMs, &g_perfScene.vmBumpDecodeMs, &g_perfScene.vmTexUploadMs},
      uploaded);
  };
  WeaponSwitchRuntime weaponSwitch;
  if (viewModelRequested) {
    const std::string relative = normalizedModelPath(commandViewModel.string(), assets.tfDirectory);
    // The stored setting is the source of truth; --viewmodel-fov is an explicit
    // override. The setting already went through migrateLegacyViewModelFov, so a
    // file written by the old build (which stored 80 as its default) reads as 90
    // here rather than pinning the ViewModel at the retired default.
    const float requestedFov = viewModelFovGiven ? viewModelFov : persistent.render.viewModelFov;
    viewModelRequest = tf2::native::buildViewModelRequest(assets, relative,
      viewModelLeftHand ? tf2::native::ViewModelHand::Left : tf2::native::ViewModelHand::Right,
      requestedFov);
    traceFmt("gpu: viewmodel request path=%s status=%s resolution=%d companions=%d meshReady=%d attachments=%zu valid=%zu partial=%zu invalid=%zu alignment=%s fov=%.1f hand=%s reason=%s",
      viewModelRequest.path.c_str(),
      viewModelRequest.status == tf2::native::ViewModelStatus::Ok ? "ok" : "failed",
      static_cast<int>(viewModelRequest.resolution),
      viewModelRequest.companionsComplete ? 1 : 0,
      viewModelRequest.resources.meshReady ? 1 : 0,
      viewModelRequest.attachmentCount, viewModelRequest.attachmentsValid,
      viewModelRequest.attachmentsPartial, viewModelRequest.attachmentsInvalid,
      viewModelRequest.alignmentName.empty() ? "-" : viewModelRequest.alignmentName.c_str(),
      viewModelRequest.fov, viewModelLeftHand ? "left" : "right",
      viewModelRequest.reason.empty() ? "-" : viewModelRequest.reason.c_str());
  }
  if (persistent.render.preset == tf2::native::QualityPreset::LowMemory && mapPakfileBytes) {
    const std::size_t originalSize = mapPakfileBytes->size();
    if (tf2::native::BspParser::retainRuntimeLumps(*mapPakfileBytes)) {
      traceFmt("map: runtime BSP originalBytes=%zu retainedBytes=%zu",
        originalSize, mapPakfileBytes->size());
    }
  }
  #include "main_gpu_reload.h"
  stage2AudioUiMs = tf2::native::main_internal::traceNowMs() - stage2AudioUiStartMs;
  const double stage2GpuStartMs = tf2::native::main_internal::traceNowMs();
  if (!reloadGpuResources()) {
    renderer.shutdown();
    g_renderer = nullptr;
    DestroyWindow(window);
    return 14;
  }
  stage2GpuReloadMs = tf2::native::main_internal::traceNowMs() - stage2GpuStartMs;
  // T8 (2026-10-16) diagnostic: the device-error policy at the bottom of the
  // loop reads `lastError()` without asking what set it. A load-time refusal that
  // the product deliberately degraded (a cubemap or texture it could not upload)
  // therefore still reaches the policy and ends the program with code 3, which
  // reads as "the device failed" when nothing has drawn yet. Print the error
  // here -- after the load, before any draw -- so "already set when the loop
  // began" and "returned by Present" are two different readings.
  traceFmt("gpu: post-reload lastError=0x%08lX",
    static_cast<unsigned long>(renderer.lastError()));
  renderer.clearLastError();
  std::vector<std::size_t> worldVisKeptIndices;
  StaticPropVisibility staticPropVisibility(displayMap);
  struct StaticPropLighting {
    tf2::native::BspLeafAmbientCube cube;
    bool sunVisible = false;
    bool resolved = false;
  };
  std::vector<StaticPropLighting> staticPropLighting;
  if (g_cliLightingPresetDa) staticPropLighting.resize(displayMap.staticProps.size());
  std::array<int, 2> worldVisAppliedClusters{-2, -2};
  bool worldDrawTraceEmitted = false;
  #include "main_metrics_diag.h"

  AsyncAttachCoordinator asyncAttach;
  const bool interactivePacing = interactivePlayback && captureFramePath.empty()
    && captureSequenceDir.empty();
  FrameWaiter frameWaiter(interactivePacing || (interactivePlayback && g_playback.enabled));
  double displayCheckAt = 0.0;
  double displayFrameSeconds = kTargetFrameSeconds;
  LARGE_INTEGER lastLoopSample = lastFrame;
  tf2::native::PlaybackFrameSmoother playbackFrameClock;
  double lastPlaybackClockSpeed = g_playback.speed;
  while (running) {
    #include "main_frame_playback.h"
      #include "main_frame_entities.h"
      // ---- First-person ViewModel animation input (companion proof) --------
      // Resolved on every scene update, because the state it reads is only
      // available here: a ViewModel's sequence changes with the tick, and the
      // model the entity names as its own is only known once a demo packet has
      // been read.
      //
      // WHAT THIS DOES. The entity's m_nSequence indexes the entity's OWN model
      // -- `models/weapons/c_models/c_<class>_arms.mdl` -- and not the
      // `v_<weapon>.mdl` T2 drew, so the pass is switched to that model here. The
      // contract then proves the switch took: owner, model index, path equality,
      // table membership and bone count are each re-derived from what the
      // snapshot said, and a failure in any of them leaves the bind pose in place
      // rather than a half-applied pose. viewmodel.h carries the order.
      #include "main_frame_viewmodel.h"
      if (g_workspaceCameraEnabled && !persistent.render.projectileTrajectory) {
        renderer.setProjectileTimeline({}, sceneTick);
      } else {
        renderer.setProjectileTimeline(demoNetworkSummary.projectileTimeline, sceneTick);
      }
      renderer.setCpuParticleTimeline(demoNetworkSummary.projectileTimeline, sceneTick);
      // ---- P4: the gameplay-effects draw list ----------------------------------
      if (tf2::native::main_internal::g_cliGameplayFx || (interactivePlayback && sceneTickKnown)
          || !sentryLasers.empty()) {
        const unsigned fxParts = tf2::native::main_internal::g_cliGameplayFxParts;
        tf2::native::FxBuildOptions fxOptions;
        fxOptions.beam = (fxParts & tf2::native::main_internal::kGameplayFxPartBeam) != 0u;
        fxOptions.flame = (fxParts & tf2::native::main_internal::kGameplayFxPartFlame) != 0u;
        fxOptions.kritz = (fxParts & tf2::native::main_internal::kGameplayFxPartKritz) != 0u;
        fxOptions.uberAura = (fxParts & tf2::native::main_internal::kGameplayFxPartUber) != 0u;
        tf2::native::GameplayFxDrawList fxList;
        if (tf2::native::main_internal::g_cliGameplayFx && g_gameplayFxReadingValid && sceneTickKnown) {
          fxList = tf2::native::buildGameplayFxDrawList(g_gameplayFxReading, sceneTick, fxOptions);
        }
        if (!sentryLasers.empty()) {
          fxList.enabled = true;
          fxList.tick = sceneTick;
          fxList.ribbons.insert(fxList.ribbons.end(), sentryLasers.begin(), sentryLasers.end());
        }
        if (interactivePlayback && sceneTickKnown) {
          const int trailTicks = tf2::native::trajectoryLingerTicks(280, g_playback.tickRate);
          for (const auto& row : tf2::native::queryProjectileTracksInRange(
                demoNetworkSummary, sceneTick - trailTicks, sceneTick)) {
            if (row.classId < 0 || (row.tick % 3) != 0
                || static_cast<std::size_t>(row.classId) >= demoNetworkSummary.serverClassSchemas.size()) continue;
            if (tf2::native::isEntityCulledOutOfPvs(g_recordingClassification, demoNetworkSummary,
                  row.entityIndex, sceneTick, &sceneDormantByIndex, &currentEntityStates)) continue;
            const auto& projectileClass = demoNetworkSummary.serverClassSchemas[row.classId].name;
            if (projectileClass != "CTFProjectile_Rocket"
                && projectileClass != "CTFProjectile_SentryRocket") continue;
            const float age = static_cast<float>(sceneTick - row.tick) / std::max(1, trailTicks);
            tf2::native::FxSprite smoke;
            std::copy_n(row.origin, 3, smoke.center);
            smoke.radius = 6.0f + 14.0f * age;
            smoke.color[0] = 0.76f;
            smoke.color[1] = 0.73f;
            smoke.color[2] = 0.70f;
            smoke.color[3] = 0.32f * (1.0f - age);
            smoke.blend = tf2::native::FxBlend::Alpha;
            fxList.sprites.push_back(smoke);
            fxList.enabled = true;
            fxList.tick = sceneTick;
          }
          // v0.1.5: RED/BLU spherical explosion FX for rockets, stickies, and grenades.
          // Pop-in (~0.06s) followed by quadratic fade-out (~0.32s), total ~0.38s matching TF2.
          const int explosionTicks = std::max(
            1, static_cast<int>(std::lround(0.38 * g_playback.tickRate)));
          for (const auto& ev : demoNetworkSummary.projectileTimeline) {
            if (!ev.hasOrigin) continue;
            if (ev.className != "CTETFExplosion" && ev.className != "CTEExplosion") continue;
            const std::int32_t dt = sceneTick - ev.tick;
            if (dt < 0 || dt > explosionTicks) continue;
            std::int32_t team = 0;
            if (ev.hasOwner && ev.owner >= 1) {
              const std::size_t ownerSlot = static_cast<std::size_t>(ev.owner);
              if (ownerSlot < currentEntityStates.size() && currentEntityStates[ownerSlot].classId >= 0) {
                const auto& props = currentEntityStates[ownerSlot].properties;
                auto it = props.find("m_iTeamNum");
                if (it == props.end()) it = props.find("DT_BaseEntity.m_iTeamNum");
                if (it != props.end() && it->second.type == tf2::native::SendPropType::Int) {
                  team = static_cast<std::int32_t>(it->second.intValue);
                }
              }
            }
            if (team != 2 && team != 3) {
              float bestDistSq = 240.0f * 240.0f;
              for (const auto& prow : tf2::native::queryProjectileTracksInRange(
                     demoNetworkSummary, ev.tick - 12, ev.tick + 2)) {
                std::int32_t pteam = prow.hasTeam ? static_cast<std::int32_t>(prow.teamRaw) : 0;
                if (pteam != 2 && pteam != 3 && prow.hasOwner && prow.ownerIndex >= 1
                    && static_cast<std::size_t>(prow.ownerIndex) < currentEntityStates.size()) {
                  const auto& props = currentEntityStates[prow.ownerIndex].properties;
                  auto it = props.find("m_iTeamNum");
                  if (it == props.end()) it = props.find("DT_BaseEntity.m_iTeamNum");
                  if (it != props.end() && it->second.type == tf2::native::SendPropType::Int) {
                    pteam = static_cast<std::int32_t>(it->second.intValue);
                  }
                }
                if (pteam != 2 && pteam != 3) continue;
                const float dx = prow.origin[0] - ev.origin[0];
                const float dy = prow.origin[1] - ev.origin[1];
                const float dz = prow.origin[2] - ev.origin[2];
                const float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 < bestDistSq) {
                  bestDistSq = d2;
                  team = pteam;
                }
              }
            }
            const float t = static_cast<float>(dt) / static_cast<float>(explosionTicks);
            float fade = 0.0f;
            float scale = 1.0f;
            if (t < 0.16f) {
              fade = t / 0.16f;
              scale = 0.35f + 0.65f * fade;
            } else {
              const float u = (t - 0.16f) / 0.84f;
              fade = (1.0f - u) * (1.0f - u);
              scale = 1.0f + 0.30f * u;
            }
            const float baseR = ev.hasRadius
              ? std::clamp(static_cast<float>(ev.radius) * 0.42f, 40.0f, 96.0f)
              : 64.0f;
            tf2::native::FxSprite outer{};
            std::copy_n(ev.origin, 3, outer.center);
            outer.radius = baseR * scale;
            outer.blend = tf2::native::FxBlend::Alpha;
            tf2::native::FxSprite core{};
            std::copy_n(ev.origin, 3, core.center);
            core.radius = baseR * 0.56f * scale;
            core.blend = tf2::native::FxBlend::Additive;
            if (team == 2) {
              outer.color[0] = 0.96f; outer.color[1] = 0.24f; outer.color[2] = 0.16f;
              core.color[0] = 1.00f; core.color[1] = 0.72f; core.color[2] = 0.40f;
            } else if (team == 3) {
              outer.color[0] = 0.18f; outer.color[1] = 0.56f; outer.color[2] = 0.98f;
              core.color[0] = 0.62f; core.color[1] = 0.88f; core.color[2] = 1.00f;
            } else {
              outer.color[0] = 1.00f; outer.color[1] = 0.56f; outer.color[2] = 0.16f;
              core.color[0] = 1.00f; core.color[1] = 0.90f; core.color[2] = 0.64f;
            }
            outer.color[3] = 0.72f * fade;
            core.color[3] = 0.85f * fade * (1.0f - 0.35f * t);
            fxList.sprites.push_back(outer);
            fxList.sprites.push_back(core);
            fxList.enabled = true;
            fxList.tick = sceneTick;
          }
        }
        char fxLine[256];
        std::snprintf(fxLine, sizeof(fxLine),
          "fx: list beams=%zu charged=%zu flames=%zu airblasts=%zu kritz=%zu auras=%zu skippedNoOrigin=%zu",
          fxList.beams, fxList.chargedBeams, fxList.flames, fxList.airblasts, fxList.kritzSparks,
          fxList.auras, fxList.skippedNoOrigin);
        if (g_gameplayFxLastListLine != fxLine) {
          g_gameplayFxLastListLine = fxLine;
          traceFmt("%s tick=%d sprites=%zu ribbons=%zu", fxLine, static_cast<int>(sceneTick),
            fxList.sprites.size(), fxList.ribbons.size());
        }
        // P4 evidence: where the sprites actually sit, in map units, on EVERY
        // frame rather than only when the counts change. A camera aimed at the
        // aura has to be aimed at the position the captured frame used, and the
        // counts stay equal across the whole charge while the sprite moves with
        // its player -- so the change-gated line above cannot answer that
        // question, and the last one in the trace is the frame on disk.
        for (std::size_t spriteIndex = 0; spriteIndex < fxList.sprites.size() && spriteIndex < 8u;
             ++spriteIndex) {
          const tf2::native::FxSprite& sprite = fxList.sprites[spriteIndex];
          traceFmt("fx: sprite i=%zu x=%.2f y=%.2f z=%.2f r=%.2f blend=%d a=%.3f",
            spriteIndex, static_cast<double>(sprite.center[0]),
            static_cast<double>(sprite.center[1]), static_cast<double>(sprite.center[2]),
            static_cast<double>(sprite.radius), static_cast<int>(sprite.blend),
            static_cast<double>(sprite.color[3]));
        }
        renderer.setGameplayFx(fxList);
      }
      hudTrailVertices = renderer.projectileVertexCount();
      // T53: the observed trajectory pass, fed from the retained per-tick rows
      // rather than from the TempEntity generation events above. Separate call,
      // separate buffer, separate reading -- the line above keeps its exact
      // behaviour so a recording whose projectiles have no observed rows still
      // draws the way it always did.
      //
      // OFF BY DEFAULT. When the setting is false this block submits nothing, and
      // setProjectileTrackPoints with an empty list leaves the pass with zero
      // vertices, so the frame is what it was before this feature existed.
      hudTrajectoryPoints = 0;
      hudTrajectoryVertices = 0;
      if (persistent.render.projectileTrajectory) {
        tf2::native::TrajectoryBuildRequest trackRequest;
        trackRequest.selectedPlayerEntity = persistent.render.selectedPlayerEntity;
        trackRequest.lingerMs = persistent.render.trajectoryLingerMs;
        trackRequest.lowQuality =
          persistent.render.trajectoryQuality == tf2::native::RenderSettings::TrajectoryQuality::Low;
        trackRequest.tickRate = g_playback.tickRate;
        auto track = tf2::native::buildProjectileTrajectoryPoints(
          demoNetworkSummary, sceneTick, trackRequest, &hudTrajectoryStats);
        track.erase(std::remove_if(track.begin(), track.end(), [&](const auto& pt) {
          return tf2::native::isEntityCulledOutOfPvs(g_recordingClassification, demoNetworkSummary,
            pt.entityIndex, sceneTick, &sceneDormantByIndex, &currentEntityStates);
        }), track.end());
        // Counted before the upload, so "how many rows the quality tier sampled"
        // is a reading even when the pass then draws nothing.
        hudTrajectoryPoints = track.size();
        renderer.setProjectileTrackPoints(track, sceneTick);
      } else {
        renderer.setProjectileTrackPoints({}, sceneTick);
      }
      hudTrajectoryVertices = renderer.projectileTrackVertexCount();
      // A15: hitscan bullet tracers, fed from the decoded CTEFireBullets events
      // and independent of the observed projectile track above. When the setting
      // is false the list is empty and setBulletTracerSegments leaves the pass
      // with zero vertices, so the frame is what it was before this feature.
      {
        tf2::native::BulletTracerBuildRequest tracerRequest;
        tf2::native::BulletTracerBuildStats tracerStats{};
        std::vector<tf2::native::BulletTracerSegment> tracerSegments;
        if (persistent.render.bulletTracer && sceneTickKnown) {
          tracerSegments = tf2::native::buildBulletTracerSegments(
            effectTimeline, currentEntityStates, sceneTick,
            static_cast<double>(g_playback.tickRate), tracerRequest, &tracerStats);
        }
        renderer.setBulletTracerSegments(tracerSegments, sceneTick);
        traceFmt("tracer: tick=%d segments=%zu window=%d events=%zu expired=%zu missing=%zu filter=%zu",
          static_cast<int>(sceneTick), tracerSegments.size(),
          static_cast<int>(tracerStats.windowTicks), tracerStats.eventsInWindow,
          tracerStats.skippedExpired, tracerStats.skippedMissingFields,
          tracerStats.skippedFilter);
      }
      if (interactivePlayback && !pendingSceneAttach.empty()) {
        std::sort(pendingSceneAttach.begin(), pendingSceneAttach.end(),
          [](const AttachCandidateRequest& lhs, const AttachCandidateRequest& rhs) {
            if (lhs.visibilityTier != rhs.visibilityTier) return lhs.visibilityTier < rhs.visibilityTier;
            const auto lhsRank = static_cast<int>(lhs.priority);
            const auto rhsRank = static_cast<int>(rhs.priority);
            if (lhsRank != rhsRank) return lhsRank < rhsRank;
            if (lhs.distSq != rhs.distSq) return lhs.distSq < rhs.distSq;
            return lhs.ownerEntity < rhs.ownerEntity;
          });
        dedupedAttachQueue.clear();
        dedupedAttachQueue.reserve(pendingSceneAttach.size());
        std::unordered_set<std::string> seenAttachKeys;
        for (auto& cand : pendingSceneAttach) {
          const std::string key = (cand.isCosmetic ? "C:" : "W:") + cand.normalizedPath;
          if (!seenAttachKeys.insert(key).second) continue;
          if (asyncAttach.worker.valid() && asyncAttach.inFlightNormalized == cand.normalizedPath
              && asyncAttach.inFlightIsCosmetic == cand.isCosmetic) {
            continue;
          }
          dedupedAttachQueue.push_back(std::move(cand));
        }
        if (!dedupedAttachQueue.empty()) {
          const auto& top = dedupedAttachQueue.front();
          const std::string queueSig = std::to_string(dedupedAttachQueue.size()) + "|"
            + top.stage + "|" + std::to_string(top.visibilityTier) + "|" + top.normalizedPath;
          if (queueSig != asyncAttach.lastQueueTraceSignature) {
            asyncAttach.lastQueueTraceSignature = queueSig;
            traceFmt("attach: priority-queue count=%zu top=%s stage=%s tier=%d owner=%d dist=%.0f",
              dedupedAttachQueue.size(), top.normalizedPath.c_str(), top.stage,
              top.visibilityTier, static_cast<int>(top.ownerEntity),
              static_cast<double>(std::sqrt((std::max)(0.0f, top.distSq))));
          }
          if (!asyncAttach.worker.valid()
              && !viewModelCompanion.loading && !viewModelWeaponBody.loading) {
            const bool lowMemCap = renderer.settings().preset == tf2::native::QualityPreset::LowMemory;
            try {
              asyncAttach.inFlightNormalized = top.normalizedPath;
              asyncAttach.inFlightIsCosmetic = top.isCosmetic;
              asyncAttach.worker = std::async(std::launch::async, prepareAttachMeshPayload,
                assets, assetChain, itemSchema.get(), top.modelPath, top.normalizedPath,
                top.priority, lowMemCap, tf2::native::main_internal::g_cliCosmetics,
                top.isCosmetic, top.stage);
              traceFmt("attach: async queued path=%s stage=%s tier=%d owner=%d",
                top.normalizedPath.c_str(), top.stage, top.visibilityTier,
                static_cast<int>(top.ownerEntity));
            } catch (const std::system_error& attachAsyncErr) {
              asyncAttach.inFlightNormalized.clear();
              traceFmt("attach: async unavailable path=%s reason=%s",
                top.normalizedPath.c_str(), attachAsyncErr.what());
            }
          }
        }
      }
      packedInterpolatedSlots = std::move(interpolatedPoseSlots);
      lastSceneTick = g_playback.tick;
      if (g_perfScene.active) {
        const auto& gpuStats = renderer.frameTimingStats();
        const double entityGpuUpMs = gpuStats.uploadEntityMeshMs + gpuStats.uploadEntityTextureMs
          + gpuStats.uploadEntityInstanceMs + gpuStats.uploadEntityBoneMs;
        const double vmGpuUpMs = gpuStats.uploadViewModelMeshMs + gpuStats.uploadViewModelTextureMs
          + gpuStats.uploadViewModelBoneMs;
        traceFmt("perf: scene tick=%d sceneTick=%d snapshotMs=%.2f interpMs=%.2f attachLookupMs=%.2f attachBuildMs=%.2f attachTexDecodeMs=%.2f attachUploadMs=%.2f attachCalls=%zu attachBuilt=%zu vmDecodeMs=%.2f vmBumpMs=%.2f entityUploadMs=%.2f vmUploadMs=%.2f",
          static_cast<int>(g_playback.tick), static_cast<int>(sceneTick),
          g_perfScene.snapshotMs, g_perfScene.interpMs, g_perfScene.attachLookupMs,
          g_perfScene.attachBuildMs, g_perfScene.attachTexDecodeMs, g_perfScene.attachUploadMs,
          g_perfScene.attachCalls, g_perfScene.attachBuilt,
          g_perfScene.vmBaseDecodeMs, g_perfScene.vmBumpDecodeMs,
          entityGpuUpMs, vmGpuUpMs);
      }
      const double sm5T5 = pacingNowMs();
      sm5UploadVmFxMs = sm5T5 - sm5T4;
      traceCheckpoint("scene: done");
    }
    #include "main_frame_present.h"
  }
  if (asyncAttach.worker.valid()) asyncAttach.worker.wait();
  LARGE_INTEGER metricsEnd{};
  if (QueryPerformanceCounter(&metricsEnd)) writeMetrics(metricsEnd, true);
  // The quiet-capture contract, read at the last point where everything it
  // names is still alive: a capture exit does not destroy the window, the
  // scheduler still holds its final counters, and the capture result is the
  // same value the exit code was chosen from. `audio_device_opened` is the
  // process-wide waveOutOpen call count -- 0 means no device was opened or
  // even asked for, which is the reading that separates "--audio-disabled
  // works" from "the flag was ignored". AUD-10: `events_skipped` counts the voice
  // class only and `events_skipped_disabled` is printed beside it -- one folded
  // number made "--audio-disabled skipped everything" read exactly like "the sound
  // was lost". The contract still cares that nothing played.
  {
    const ExitSummaryInputs exitSummaryInputs{window, soundScheduler, audioDisabled,
      static_cast<int>(message.wParam), renderedFrames, captureRequested, renderer,
      captureDepthPath, metricsPath, metricsFile, metricsWriteCalls, soundTimeline,
      soundEventsRead, firstPacketTick, soundOriginTick, captureOvershootClamped,
      g_cameraFollows, g_cameraHoldsNoTarget, g_cameraFreezeFrames, g_cameraModeApplies,
      g_spectateArgumentRejected, g_spectateShowCorpses, g_spectateHiddenInstances,
      g_spectateDirector, g_followTarget, g_followState, g_followPicks, g_followIdempotent,
      g_followRejects, g_followFallbacks, g_followPinnedDeaths, g_followNameMissing,
      g_followArgumentRejected, g_followRejectByBucket, g_followQueueCount,
      g_followQueueOverflows, kFollowQueueMax};
    printExitSummaries(exitSummaryInputs);
  }
  if (framePacingMonitor.enabled() && framePacingMonitor.summarize().totalFrames > 0u) {
    const std::string line = framePacingMonitor.formatSummaryLine("final");
    OutputDebugStringA((line + "\n").c_str());
    std::fprintf(stderr, "%s\n", line.c_str());
    std::fflush(stderr);
    traceFmt("%s", line.c_str());
  }
  // N24 B2-1 (2026-11-20): the exit-path persistence and teardown tail moved to
  // src/main_shutdown.cpp as pure code motion -- the seven steps, their order and
  // every trace line are unchanged. g_renderer = nullptr stays below because the
  // N12-C eye counters between them are a reading, not teardown.
  {
    ShutdownPersistenceInputs shutdownInputs{renderer, persistent, assets,
      hudConfigRequested, hudRoot, hudLayout};
    runShutdownPersistence(shutdownInputs);
  }

  // N12-C step 2: the eye counters, once, on the same exit path as the other
  // summaries. The eyes themselves are three floats in the trace; this is the
  // account of where each one came from, and it is the only reading that can tell
  // "the camera track answered every scene tick" from "the snapshot answered and
  // the track was never consulted".
  {
    const CameraEyeSummaryInputs eyeSummaryInputs{g_cameraPovEyeStats, g_cameraRelayEyeStats,
      demoNetworkSummary};
    printCameraEyeSummary(eyeSummaryInputs);
  }
  g_renderer = nullptr;
  // A scripted run reports its own failures through this code; every other run
  // keeps the historical WM_QUIT code.
  if (g_cameraScriptExitCode >= 0) return g_cameraScriptExitCode;
  return static_cast<int>(message.wParam);
}
