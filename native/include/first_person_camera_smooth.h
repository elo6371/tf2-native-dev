#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tf2::native {

struct FirstPersonSmoothParams {
  // Critically damped spring time constant for camera eye position (seconds).
  // Smooths alternating packet stalls (e.g. 0 HU / 2x HU in POV) and stair/crouch snaps
  // with zero overshoot and ~30 ms (~2 tick) tracking lag.
  double eyeSmoothSeconds = 0.030;
  // Adaptive angular low-pass time constant: strong smoothing on small quantized steps
  // (SourceTV 8-bit m_angEyeAngles = 1.40625 deg), fast convergence on rapid flicks.
  double angleTauSlowSeconds = 0.030;
  double angleTauFastSeconds = 0.005;
  double angleSlowDeg = 2.5;
  double angleFastDeg = 12.0;
  // Instant-snap cut thresholds so teleports, respawns, target switches, and seeks
  // never swoop across the map.
  double teleportDist = 128.0;
  double angleCutDeg = 90.0;
  std::int32_t maxTickJump = 8;
  double maxDtSeconds = 0.08;
  bool smoothEye = true;
  bool smoothAngles = false;
};

// Pure frame-rate independent first-person camera smoother shared by POV and STV paths.
// Operates strictly on the rendered camera eye (origin + viewOffsetZ combined so mid-air
// crouch-jumps cancel cleanly) and optional view angles. Never modifies demo tick timing,
// entity simulation snapshots, or hit/analysis data.
class FirstPersonCameraSmoother {
 public:
  void reset() {
    initialized_ = false;
    eye_[0] = eye_[1] = eye_[2] = 0.0;
    vel_[0] = vel_[1] = vel_[2] = 0.0;
    pitch_ = 0.0;
    yaw_ = 0.0;
    lastTarget_ = -1;
    lastServerTick_ = -1;
    lastSessionGen_ = 0;
    lastSeeks_ = 0;
    lastReverse_ = false;
    lastSourceKind_ = 0;
  }

  bool initialized() const { return initialized_; }

  static double wrapAngle180(double deg) {
    double wrapped = std::fmod(deg + 180.0, 360.0);
    if (wrapped < 0.0) wrapped += 360.0;
    return wrapped - 180.0;
  }

  // Smooths `eye` (x, y, z) and optionally `angles` (pitch, yaw) in place.
  // sourceKind: 1 = POV, 2 = STV relay (switching resets state cleanly).
  void step(float eye[3],
            float angles[2],
            double wallDtSeconds,
            double playbackSpeed,
            bool reverse,
            std::int32_t targetEntity,
            std::int32_t serverTick,
            std::uint64_t sessionGen,
            std::uint64_t seeks,
            int sourceKind,
            const FirstPersonSmoothParams& params) {
    if (!std::isfinite(eye[0]) || !std::isfinite(eye[1]) || !std::isfinite(eye[2])
        || !std::isfinite(angles[0]) || !std::isfinite(angles[1])) {
      reset();
      return;
    }

    const bool contextChanged = !initialized_
      || sessionGen != lastSessionGen_
      || targetEntity != lastTarget_
      || seeks != lastSeeks_
      || reverse != lastReverse_
      || sourceKind != lastSourceKind_
      || (lastServerTick_ >= 0 && serverTick >= 0
          && std::abs(serverTick - lastServerTick_) > params.maxTickJump);

    bool hardCut = contextChanged;
    if (!hardCut) {
      const double dx = static_cast<double>(eye[0]) - eye_[0];
      const double dy = static_cast<double>(eye[1]) - eye_[1];
      const double dz = static_cast<double>(eye[2]) - eye_[2];
      if (dx * dx + dy * dy + dz * dz > params.teleportDist * params.teleportDist) {
        hardCut = true;
      } else {
        const double dp = static_cast<double>(angles[0]) - pitch_;
        const double dyaw = wrapAngle180(static_cast<double>(angles[1]) - yaw_);
        if (std::hypot(dp, dyaw) > params.angleCutDeg) {
          hardCut = true;
        }
      }
    }

    lastSessionGen_ = sessionGen;
    lastTarget_ = targetEntity;
    lastSeeks_ = seeks;
    lastReverse_ = reverse;
    lastSourceKind_ = sourceKind;
    lastServerTick_ = serverTick;

    if (hardCut) {
      initialized_ = true;
      eye_[0] = eye[0];
      eye_[1] = eye[1];
      eye_[2] = eye[2];
      vel_[0] = vel_[1] = vel_[2] = 0.0;
      pitch_ = std::clamp(static_cast<double>(angles[0]), -89.0, 89.0);
      yaw_ = wrapAngle180(static_cast<double>(angles[1]));
      return;
    }

    if (!std::isfinite(wallDtSeconds) || wallDtSeconds <= 0.0) {
      if (params.smoothEye) {
        eye[0] = static_cast<float>(eye_[0]);
        eye[1] = static_cast<float>(eye_[1]);
        eye[2] = static_cast<float>(eye_[2]);
      }
      if (params.smoothAngles) {
        angles[0] = static_cast<float>(pitch_);
        angles[1] = static_cast<float>(yaw_);
      }
      return;
    }

    // Scale time constant with playback speed so slow-mo stays silky and 4x stays responsive.
    const double speedScale = std::isfinite(playbackSpeed)
      ? std::clamp(playbackSpeed, 0.25, 4.0) : 1.0;
    const double dt = std::clamp(wallDtSeconds * speedScale, 0.0, params.maxDtSeconds);

    if (params.smoothEye && params.eyeSmoothSeconds > 1e-4) {
      // Game Programming Gems 4 critically damped SmoothDamp (zero overshoot).
      const double omega = 2.0 / params.eyeSmoothSeconds;
      const double x = omega * dt;
      const double decay = 1.0 / (1.0 + x + 0.48 * x * x + 0.235 * x * x * x);
      constexpr double kMaxSpringVelocity = 4000.0;
      for (int axis = 0; axis < 3; ++axis) {
        const double target = static_cast<double>(eye[axis]);
        const double change = eye_[axis] - target;
        const double temp = (vel_[axis] + omega * change) * dt;
        vel_[axis] = std::clamp((vel_[axis] - omega * temp) * decay,
          -kMaxSpringVelocity, kMaxSpringVelocity);
        eye_[axis] = target + (change + temp) * decay;
        eye[axis] = static_cast<float>(eye_[axis]);
      }
    } else {
      eye_[0] = eye[0];
      eye_[1] = eye[1];
      eye_[2] = eye[2];
      vel_[0] = vel_[1] = vel_[2] = 0.0;
    }

    if (params.smoothAngles) {
      const double targetPitch = std::clamp(static_cast<double>(angles[0]), -89.0, 89.0);
      const double targetYaw = static_cast<double>(angles[1]);
      const double dp = targetPitch - pitch_;
      const double dyaw = wrapAngle180(targetYaw - yaw_);
      const double mag = std::hypot(dp, dyaw);
      double tau = params.angleTauSlowSeconds;
      if (mag >= params.angleFastDeg) {
        tau = params.angleTauFastSeconds;
      } else if (mag > params.angleSlowDeg && params.angleFastDeg > params.angleSlowDeg) {
        const double t = (mag - params.angleSlowDeg) / (params.angleFastDeg - params.angleSlowDeg);
        tau = params.angleTauSlowSeconds
          + (params.angleTauFastSeconds - params.angleTauSlowSeconds) * t;
      }
      const double alpha = tau > 1e-4 ? (1.0 - std::exp(-dt / tau)) : 1.0;
      pitch_ = std::clamp(pitch_ + dp * alpha, -89.0, 89.0);
      yaw_ = wrapAngle180(yaw_ + dyaw * alpha);
      angles[0] = static_cast<float>(pitch_);
      angles[1] = static_cast<float>(yaw_);
    } else {
      pitch_ = std::clamp(static_cast<double>(angles[0]), -89.0, 89.0);
      yaw_ = wrapAngle180(static_cast<double>(angles[1]));
    }
  }

 private:
  bool initialized_ = false;
  double eye_[3] = {0.0, 0.0, 0.0};
  double vel_[3] = {0.0, 0.0, 0.0};
  double pitch_ = 0.0;
  double yaw_ = 0.0;
  std::int32_t lastTarget_ = -1;
  std::int32_t lastServerTick_ = -1;
  std::uint64_t lastSessionGen_ = 0;
  std::uint64_t lastSeeks_ = 0;
  bool lastReverse_ = false;
  int lastSourceKind_ = 0;
};

} // namespace tf2::native
