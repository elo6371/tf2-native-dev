#include "frame_camera.h"

#include <cmath>

namespace tf2::native {
namespace {

bool finite3(const float value[3]) {
  return std::isfinite(value[0]) && std::isfinite(value[1]) && std::isfinite(value[2]);
}

bool finitePose(const FrameCameraPose& pose) {
  return finite3(pose.origin) && std::isfinite(pose.pitch) && std::isfinite(pose.yaw)
      && std::isfinite(pose.roll) && std::isfinite(pose.modelScale);
}

void copy3(const float from[3], float to[3]) {
  to[0] = from[0];
  to[1] = from[1];
  to[2] = from[2];
}

FrameCameraPlan hold(const char* source, const char* reason) {
  FrameCameraPlan plan;
  plan.action = FrameCameraAction::HoldCurrent;
  plan.ok = true;
  plan.source = source;
  plan.reason = reason;
  return plan;
}

FrameCameraPlan setDemoView(const char* source, const char* reason, const float eye[3],
    float pitch, float yaw, float roll) {
  FrameCameraPlan plan;
  plan.action = FrameCameraAction::SetDemoView;
  plan.ok = true;
  plan.source = source;
  plan.reason = reason;
  copy3(eye, plan.eye);
  plan.pitch = pitch;
  plan.yaw = yaw;
  plan.roll = roll;
  return plan;
}

FrameCameraPlan setEyeFromPose(const FrameCameraPose& pose, const char* source,
    const char* reason) {
  if (!pose.hasPose || !finitePose(pose)) return hold(source, "invalid-pose");
  const float height = playerChaseViewHeight(pose.alive, pose.ducking, pose.modelScale);
  if (!std::isfinite(height)) return hold(source, "invalid-view-height");
  const float eye[3] = {pose.origin[0], pose.origin[1], pose.origin[2] + height};
  if (!finite3(eye)) return hold(source, "invalid-view-height");
  return setDemoView(source, reason, eye, pose.pitch, pose.yaw, pose.roll);
}

FrameCameraPlan resolveFollow(const FrameCameraInputs& inputs, FrameCameraState& state) {
  if (inputs.followTrace == nullptr) return hold("follow", "no-collision-world");
  if (!std::isfinite(inputs.follow.frameTime) || inputs.follow.frameTime < 0.0f) {
    return hold("follow", "invalid-frame-time");
  }

  PlayerChaseParams params = inputs.follow;
  params.previousDistance = state.followPreviousDistance;
  copy3(state.followPreviousEyeOrigin, params.previousEyeOrigin);
  PlayerChaseResult result;
  if (!calcPlayerChaseCamera(params, inputs.followTrace, inputs.followTraceUser, result)) {
    return hold("follow", "trace-unavailable");
  }
  if (!finite3(result.eyeOrigin) || !std::isfinite(result.pitch)
      || !std::isfinite(result.yaw) || !std::isfinite(result.roll)) {
    return hold("follow", "invalid-pose");
  }

  state.followPreviousDistance = result.distance;
  copy3(result.eyeOrigin, state.followPreviousEyeOrigin);
  FrameCameraPlan plan = setDemoView("follow", result.blocked ? "blocked" : "clear",
      result.eyeOrigin, result.pitch, result.yaw, result.roll);
  plan.traceCalled = result.traceCalled;
  plan.blocked = result.blocked;
  return plan;
}

FrameCameraPlan resolveHltv(const FrameCameraInputs& inputs, FrameCameraState& state) {
  if (!(inputs.hltvTickRate > 0.0) || !std::isfinite(inputs.hltvTickRate)) {
    return hold("hltv", "invalid-tick-rate");
  }
  const HltvStepOutput step = stepHltvChaseCamera(state.hltv, inputs.hltv,
      inputs.hltvTick, inputs.hltvTickRate, inputs.hltvTrace, inputs.hltvTraceUser);
  switch (step.action) {
    case HltvStepAction::Applied:
      if (!step.poseUpdated || !step.hasPose || !finite3(step.eye)
          || !std::isfinite(step.pitch) || !std::isfinite(step.yaw)) {
        return hold("hltv", "invalid-pose");
      }
      return setDemoView("hltv", "applied", step.eye, step.pitch, step.yaw, 0.0f);
    case HltvStepAction::Hold:
      return hold("hltv", "hold");
    case HltvStepAction::Skip:
      return hold("hltv", "skip-no-target");
    case HltvStepAction::Refused:
      return hold("hltv", "refused");
  }
  return hold("hltv", "unknown-action");
}

}  // namespace

FrameCameraAction frameCameraLegacyAction() {
  return FrameCameraAction::Legacy;
}

bool frameCameraPlanApplies(const FrameCameraPlan& plan) {
  return plan.action == FrameCameraAction::SetDemoView
      || plan.action == FrameCameraAction::SetOrbitFocus;
}

FrameCameraPlan resolveFrameCamera(const FrameCameraInputs& inputs, FrameCameraState& state) {
  // Default / kill switch: no new behavior at all.
  if (inputs.mode == FrameCameraMode::Legacy) {
    FrameCameraPlan plan;
    plan.action = FrameCameraAction::Legacy;
    plan.ok = false;
    plan.source = "legacy";
    plan.reason = "legacy-default";
    return plan;
  }

  bool resetConsumed = false;
  FrameCameraMode mode = inputs.mode;
  if (inputs.resetToPlayer && inputs.pov.hasPose) {
    mode = FrameCameraMode::Pov;
    resetConsumed = true;
  }

  FrameCameraPlan plan;
  if (inputs.debugCamera) {
    if (!finite3(inputs.debugEye) || !std::isfinite(inputs.debugPitch)
        || !std::isfinite(inputs.debugYaw)) {
      plan = hold("debug", "invalid-view");
    } else {
      plan = setDemoView("debug", "diagnostic-override", inputs.debugEye,
          inputs.debugPitch, inputs.debugYaw, 0.0f);
      plan.debugOverride = true;
    }
    plan.resetConsumed = resetConsumed;
    return plan;
  }

  switch (mode) {
    case FrameCameraMode::InEye:
      plan = setEyeFromPose(inputs.inEye, "in-eye", "target-eye");
      break;
    case FrameCameraMode::FirstPerson:
      plan = setEyeFromPose(inputs.firstPerson, "first-person", "local-eye");
      break;
    case FrameCameraMode::Pov:
      if (!inputs.pov.hasPose || !finitePose(inputs.pov)) {
        plan = hold("pov", "no-usable-pov");
      } else {
        plan = setDemoView("pov", resetConsumed ? "reset-to-player" : "netprop-eye",
            inputs.pov.origin, inputs.pov.pitch, inputs.pov.yaw, inputs.pov.roll);
      }
      break;
    case FrameCameraMode::Hltv:
      plan = resolveHltv(inputs, state);
      break;
    case FrameCameraMode::Follow:
      plan = resolveFollow(inputs, state);
      break;
    case FrameCameraMode::Free:
      plan = hold("free", "free-look-holds-orbit");
      plan.action = FrameCameraAction::FreezeCurrent;
      plan.ok = true;
      break;
    case FrameCameraMode::Legacy:
      // Handled above; keep the switch exhaustive without a second behavior.
      plan = hold("legacy", "legacy-default");
      plan.action = FrameCameraAction::Legacy;
      plan.ok = false;
      break;
  }
  plan.resetConsumed = resetConsumed;
  return plan;
}

}  // namespace tf2::native
