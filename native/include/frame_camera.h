#pragma once

#include <cstdint>

#include "hltv_camera.h"
#include "player_camera.h"

namespace tf2::native {

// R1-d wiring core. The G0-3 shell owns AppState and the renderer call; this
// module owns the mode table and the pure camera decisions, so it can be tested
// before the shell lands. It deliberately has no AppState, renderer, or global
// dependency.
//
// The one renderer call is made by the caller from FrameCameraPlan::action:
//   SetDemoView   -> renderer.setObserverDemoViewWorld(eye, pitch, yaw)
//   SetOrbitFocus -> renderer.setObserverFocusWorld(focus)
//   HoldCurrent   -> no call (keep the last camera)
//   FreezeCurrent -> no call (free-look holds the user's orbit)
//   Legacy        -> caller runs the old six call sites unchanged
//
// Resolution order is camera first, visibility second: the plan is consumed
// before the PVS/cluster query and the same eye is used by the draw.

enum class FrameCameraMode {
  Legacy = 0,   // disabled: do not touch the old path (default, bit-for-bit old behavior)
  InEye,        // spectator in-eye on a demo target: origin + TF view height
  Pov,          // demo POV: already-resolved origin + m_vecViewOffset[2]
  Hltv,         // HLTV chase camera (hltv_camera.cpp)
  Follow,       // player chase camera (player_camera.cpp)
  Free,         // free-look: feed nothing, keep the orbit where the user left it
  FirstPerson   // local player's own eye: origin + 72/45/14
};

enum class FrameCameraAction {
  Legacy = 0,
  SetDemoView,
  SetOrbitFocus,
  HoldCurrent,
  FreezeCurrent
};

// A pose supplied by the adapter. Pov::origin is the FINAL eye: the adapter has
// already added m_vecViewOffset[2] and applied the (0, 300] refusal. InEye and
// FirstPerson supply the target ORIGIN, and this module adds 72/45/14.
struct FrameCameraPose {
  bool hasPose = false;
  float origin[3] = {0.0f, 0.0f, 0.0f};
  bool alive = false;
  bool ducking = false;
  float modelScale = 1.0f;
  float pitch = 0.0f;
  float yaw = 0.0f;
  float roll = 0.0f;
};

struct FrameCameraInputs {
  // Legacy is the default on purpose: a caller that has not opted in gets the
  // old path and this module does nothing.
  FrameCameraMode mode = FrameCameraMode::Legacy;

  // Debug camera is the diagnostic override. It is considered only after the
  // mode has opted out of Legacy, so the default path cannot move.
  bool debugCamera = false;
  float debugEye[3] = {0.0f, 0.0f, 0.0f};
  float debugPitch = 0.0f;
  float debugYaw = 0.0f;

  // camera.resetToPlayer: re-assert the demo POV for this frame. The adapter
  // sets this from the hotkey latch and clears the latch when resetConsumed is
  // returned true. It is ignored when no usable POV pose exists.
  bool resetToPlayer = false;

  FrameCameraPose pov;
  FrameCameraPose inEye;
  FrameCameraPose firstPerson;

  // Follow. The caller fills the per-frame fields (targetOrigin, alive, ducking,
  // modelScale, targetAnimating, isTrain, isBossNextBot, viewPitch/Yaw/Roll,
  // frameTime). previousDistance and previousEyeOrigin are overwritten from
  // FrameCameraState so the distance is continuous across frames.
  PlayerChaseParams follow;
  PlayerChaseTraceFn followTrace = nullptr;
  void* followTraceUser = nullptr;

  // HLTV. The tick is the demo tick, tickRate is the demo's server tick rate.
  HltvTargetInput hltv;
  std::int32_t hltvTick = 0;
  double hltvTickRate = 0.0;
  HltvHullTraceFn hltvTrace = nullptr;
  void* hltvTraceUser = nullptr;
};

struct FrameCameraState {
  // Persist across frames so the player chase camera grows instead of snapping.
  float followPreviousDistance = 0.0f;
  float followPreviousEyeOrigin[3] = {0.0f, 0.0f, 0.0f};
  // HLTV owns its own distance, target and held-pose state.
  HltvCameraState hltv;
};

struct FrameCameraPlan {
  FrameCameraAction action = FrameCameraAction::Legacy;
  // True for every non-Legacy action, including a deliberate Hold.
  bool ok = false;
  const char* source = "legacy";
  const char* reason = "legacy-default";

  float eye[3] = {0.0f, 0.0f, 0.0f};
  float pitch = 0.0f;
  float yaw = 0.0f;
  float roll = 0.0f;
  float focus[3] = {0.0f, 0.0f, 0.0f};

  bool traceCalled = false;
  bool blocked = false;
  bool debugOverride = false;
  bool resetConsumed = false;
};

// Resolves one frame. Pure: the only state written is FrameCameraState (the
// follow distance/origin and the HLTV state machine). It never calls a renderer.
FrameCameraPlan resolveFrameCamera(const FrameCameraInputs& inputs, FrameCameraState& state);

// True when the caller must issue exactly one camera call for this plan.
bool frameCameraPlanApplies(const FrameCameraPlan& plan);

// The action a caller that has not enabled the new path must take. Kept as a
// named function so a test can assert the default is Legacy.
FrameCameraAction frameCameraLegacyAction();

}  // namespace tf2::native
