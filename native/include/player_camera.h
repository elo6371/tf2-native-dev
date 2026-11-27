#pragma once

#include <cstdint>

namespace tf2::native {

// R1-c player chase camera math extracted from [S] game/client/c_baseplayer.cpp:1430-1576
// and [S] game/client/c_baseplayer.h:61-63. Pure math plus one injected hull sweep;
// no renderer, main.cpp, collision_world or hltv_camera dependency.

// [S] game/client/c_baseplayer.h:61-63 (CHASE_CAM_DISTANCE_MIN/MAX, WALL_OFFSET).
inline constexpr float kPlayerChaseDistanceMin = 16.0f;
inline constexpr float kPlayerChaseDistanceMax = 96.0f;
inline constexpr float kPlayerChaseWallHalfExtent = 6.0f;

// [S] game/client/c_baseplayer.cpp:1525 (m_flObserverChaseDistance += frametime*48).
inline constexpr float kPlayerChaseGrowRate = 48.0f;

// [S] game/shared/tf/tf_gamerules.cpp:1068-1082 (g_TFViewVectors).
inline constexpr float kPlayerViewHeightStand = 72.0f;
inline constexpr float kPlayerViewHeightDuck = 45.0f;
inline constexpr float kPlayerViewHeightDead = 14.0f;

// [S] public/bspflags.h:106 MASK_SOLID.
inline constexpr std::uint32_t kPlayerChaseMaskSolid = 0x0200400Bu;

struct PlayerChaseTraceResult {
  float fraction = 1.0f;
  float endPosition[3] = {0.0f, 0.0f, 0.0f};
};

// Injected UTIL_TraceHull(-6, +6, MASK_SOLID) callback. Returning false means the
// caller has no collision world and the frame must fail closed.
using PlayerChaseTraceFn = bool (*)(const float origin[3], const float end[3],
    float wallHalfExtent, std::uint32_t contentsMask, void* user,
    PlayerChaseTraceResult& out);

// [S] c_baseplayer.cpp:1430-1454 GetChaseCamViewOffset: alive standing 72, alive
// ducking 45, dead 14, all multiplied by the target's model scale.
float playerChaseViewHeight(bool alive, bool ducking, float modelScale);

// [S] mathlib AngleVectors forward for pitch/yaw; roll does not affect forward.
bool playerChaseForward(float pitchDegrees, float yawDegrees, float outForward[3]);

// Per-frame inputs. viewPitch/viewYaw/viewRoll are the caller's chosen view angles
// ([S] c_baseplayer.cpp:1488-1505); previousEyeOrigin is the eyeOrigin value passed
// into CalcChaseCamView and is used only by the blocked-distance line 1572.
struct PlayerChaseParams {
  float targetOrigin[3] = {0.0f, 0.0f, 0.0f};  // GetObserverCamOrigin()
  bool targetAlive = false;
  bool targetDucking = false;
  float modelScale = 1.0f;
  bool targetAnimating = false;  // target->GetBaseAnimating() != null
  bool isTrain = false;          // target->IsBaseTrain()
  bool isBossNextBot = false;    // !IsPlayer() && IsNextBot()
  float viewPitch = 0.0f;
  float viewYaw = 0.0f;
  float viewRoll = 0.0f;
  float frameTime = 0.0f;
  float previousDistance = 0.0f;
  float previousEyeOrigin[3] = {0.0f, 0.0f, 0.0f};
};

struct PlayerChaseResult {
  bool ok = false;
  bool traceCalled = false;
  float distance = 0.0f;  // m_flObserverChaseDistance after this frame
  float eyeOrigin[3] = {0.0f, 0.0f, 0.0f};
  float pitch = 0.0f;
  float yaw = 0.0f;
  float roll = 0.0f;
  float viewOffset[3] = {0.0f, 0.0f, 0.0f};
  float forward[3] = {0.0f, 0.0f, 0.0f};
  bool blocked = false;  // trace.fraction < 1.0
  float fraction = 1.0f;
  float traceStart[3] = {0.0f, 0.0f, 0.0f};
  float traceEnd[3] = {0.0f, 0.0f, 0.0f};
  float traceWallHalfExtent = kPlayerChaseWallHalfExtent;
  std::uint32_t traceMask = kPlayerChaseMaskSolid;
};

// Pure math of [S] CalcChaseCamView camera part (c_baseplayer.cpp:1525-1576).
// Returns false on non-finite input or a missing/failed trace; no partial pose is
// reported in that case.
bool calcPlayerChaseCamera(const PlayerChaseParams& params,
    PlayerChaseTraceFn trace, void* traceUser, PlayerChaseResult& out);

}  // namespace tf2::native
