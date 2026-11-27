#include "player_camera.h"

#include <cmath>

namespace tf2::native {
namespace {

constexpr float kDegToRad = 0.01745329251994329577f;

bool finite3(const float v[3]) {
  return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

void copy3(const float from[3], float to[3]) {
  to[0] = from[0];
  to[1] = from[1];
  to[2] = from[2];
}

float length3(const float v[3]) {
  return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

}  // namespace

float playerChaseViewHeight(bool alive, bool ducking, float modelScale) {
  // [S] c_baseplayer.cpp:1436-1449: dead wins; alive ducking uses VEC_DUCK_VIEW_SCALED.
  const float base = alive
      ? (ducking ? kPlayerViewHeightDuck : kPlayerViewHeightStand)
      : kPlayerViewHeightDead;
  return base * modelScale;
}

bool playerChaseForward(float pitchDegrees, float yawDegrees, float outForward[3]) {
  if (outForward == nullptr || !std::isfinite(pitchDegrees)
      || !std::isfinite(yawDegrees)) {
    return false;
  }
  const float sp = std::sin(pitchDegrees * kDegToRad);
  const float cp = std::cos(pitchDegrees * kDegToRad);
  const float sy = std::sin(yawDegrees * kDegToRad);
  const float cy = std::cos(yawDegrees * kDegToRad);
  const float x = cp * cy;
  const float y = cp * sy;
  const float z = -sp;
  const float length = std::sqrt(x * x + y * y + z * z);
  if (!(length > 1e-6f) || !std::isfinite(length)) return false;
  outForward[0] = x / length;
  outForward[1] = y / length;
  outForward[2] = z / length;
  return true;
}

bool calcPlayerChaseCamera(const PlayerChaseParams& params,
    PlayerChaseTraceFn trace, void* traceUser, PlayerChaseResult& out) {
  out = PlayerChaseResult{};
  if (!finite3(params.targetOrigin) || !finite3(params.previousEyeOrigin)
      || !std::isfinite(params.viewPitch) || !std::isfinite(params.viewYaw)
      || !std::isfinite(params.viewRoll) || !std::isfinite(params.frameTime)
      || !std::isfinite(params.previousDistance)
      || !std::isfinite(params.modelScale) || !(params.modelScale > 0.0f)) {
    return false;
  }

  // [S] c_baseplayer.cpp:1482-1484: observer cam origin plus the target view offset.
  const float viewHeight = playerChaseViewHeight(
      params.targetAlive, params.targetDucking, params.modelScale);
  if (!std::isfinite(viewHeight)) return false;
  const float viewOffset[3] = {0.0f, 0.0f, viewHeight};
  float origin[3] = {0.0f, 0.0f, 0.0f};
  for (int axis = 0; axis < 3; ++axis) {
    origin[axis] = params.targetOrigin[axis] + viewOffset[axis];
  }

  // [S] c_baseplayer.cpp:1525: grow the previous distance by 48 units/second.
  float distance = params.previousDistance + params.frameTime * kPlayerChaseGrowRate;
  if (!std::isfinite(distance)) return false;

  // [S] c_baseplayer.cpp:1527-1534.
  float minDistance = kPlayerChaseDistanceMin;
  float maxDistance = kPlayerChaseDistanceMax;
  if (params.isTrain) maxDistance *= 2.5f;

  // [S] c_baseplayer.cpp:1536-1546.
  if (params.targetAnimating) {
    const float scaleSquared = params.modelScale * params.modelScale;
    minDistance *= scaleSquared;
    maxDistance *= scaleSquared;
    distance = maxDistance;
  }

  // [S] c_baseplayer.cpp:1548-1553.
  if (params.isBossNextBot) {
    maxDistance *= 2.5f;
    distance = maxDistance;
  }

  // [S] c_baseplayer.cpp:1555.
  if (distance < minDistance) distance = minDistance;
  if (distance > maxDistance) distance = maxDistance;

  float forward[3] = {0.0f, 0.0f, -1.0f};
  if (!playerChaseForward(params.viewPitch, params.viewYaw, forward)) return false;

  // [S] c_baseplayer.cpp:1561.
  float desired[3] = {0.0f, 0.0f, 0.0f};
  for (int axis = 0; axis < 3; ++axis) {
    desired[axis] = origin[axis] - distance * forward[axis];
  }
  if (!finite3(desired)) return false;

  if (trace == nullptr) return false;
  PlayerChaseTraceResult sweep;
  out.traceCalled = true;
  if (!trace(origin, desired, kPlayerChaseWallHalfExtent, kPlayerChaseMaskSolid,
             traceUser, sweep)) {
    return false;
  }
  if (!std::isfinite(sweep.fraction) || sweep.fraction < 0.0f
      || sweep.fraction > 1.0f || !finite3(sweep.endPosition)) {
    return false;
  }

  // [S] c_baseplayer.cpp:1569-1573: on a hit use endpos and recompute the stored
  // distance from the eyeOrigin passed into the frame, not from the new viewpoint.
  float viewpoint[3] = {0.0f, 0.0f, 0.0f};
  copy3(desired, viewpoint);
  bool blocked = false;
  if (sweep.fraction < 1.0f) {
    blocked = true;
    copy3(sweep.endPosition, viewpoint);
    const float delta[3] = {
        origin[0] - params.previousEyeOrigin[0],
        origin[1] - params.previousEyeOrigin[1],
        origin[2] - params.previousEyeOrigin[2]};
    distance = length3(delta);
    if (!std::isfinite(distance)) return false;
  }

  // [S] c_baseplayer.cpp:1575-1576.
  out.ok = true;
  out.blocked = blocked;
  out.fraction = sweep.fraction;
  out.distance = distance;
  copy3(viewpoint, out.eyeOrigin);
  out.pitch = params.viewPitch;
  out.yaw = params.viewYaw;
  out.roll = params.viewRoll;
  copy3(viewOffset, out.viewOffset);
  copy3(forward, out.forward);
  copy3(origin, out.traceStart);
  copy3(desired, out.traceEnd);
  out.traceWallHalfExtent = kPlayerChaseWallHalfExtent;
  out.traceMask = kPlayerChaseMaskSolid;
  return true;
}

}  // namespace tf2::native
