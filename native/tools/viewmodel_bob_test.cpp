#include "viewmodel_bob.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {

int g_checks = 0;
int g_failures = 0;

void checkTrue(bool cond, const char* name) {
  ++g_checks;
  if (!cond) {
    ++g_failures;
    std::printf("FAIL %s\n", name);
  }
}

void checkNear(float actual, float expected, float tol, const char* name) {
  ++g_checks;
  if (!std::isfinite(actual) || std::fabs(actual - expected) > tol) {
    ++g_failures;
    std::printf("FAIL %s actual=%.6f expected=%.6f tol=%.6f\n", name, actual, expected, tol);
  }
}

void testCa04FovConversion() {
  float v = 0.0f;
  checkTrue(tf2::native::resolveViewModelVerticalFov(54.0f, v), "ca04_54_valid");
  checkNear(v, 41.8165f, 0.02f, "ca04_54_to_vertical_41_82");

  checkTrue(tf2::native::resolveViewModelVerticalFov(90.0f, v), "ca04_90_valid");
  checkNear(v, 73.7398f, 0.01f, "ca04_90_to_vertical_73_74");

  checkTrue(!tf2::native::resolveViewModelVerticalFov(0.0f, v), "ca04_zero_invalid");
  checkNear(v, 41.8165f, 0.02f, "ca04_zero_fallback_54");

  checkTrue(!tf2::native::resolveViewModelVerticalFov(
    std::numeric_limits<float>::quiet_NaN(), v), "ca04_nan_invalid");
  checkNear(v, 41.8165f, 0.02f, "ca04_nan_fallback_54");

  checkTrue(tf2::native::migrateViewModelFovToDemoDefault(80) == 54, "ca04_migrate_80");
  checkTrue(tf2::native::migrateViewModelFovToDemoDefault(90) == 54, "ca04_migrate_90");
  checkTrue(tf2::native::migrateViewModelFovToDemoDefault(70) == 70, "ca04_preserve_70");
}

void testAngleVectors() {
  std::array<float, 3> fwd{}, right{}, up{};
  tf2::native::viewModelAngleVectors({0.0f, 0.0f, 0.0f}, &fwd, &right, &up);
  checkNear(fwd[0], 1.0f, 1e-5f, "av_zero_fwd_x");
  checkNear(right[1], -1.0f, 1e-5f, "av_zero_right_y");
  checkNear(up[2], 1.0f, 1e-5f, "av_zero_up_z");

  tf2::native::viewModelAngleVectors({0.0f, 90.0f, 0.0f}, &fwd, &right, &up);
  checkNear(fwd[1], 1.0f, 1e-5f, "av_yaw90_fwd_y");
  checkNear(right[0], 1.0f, 1e-5f, "av_yaw90_right_x");
}

void testStationaryAndMovingBob() {
  tf2::native::ViewModelBobState st;
  const float dt = 0.015f;
  for (int t = 0; t < 20; ++t) {
    tf2::native::updateViewModelBob(st, 0.0f, t * dt, dt);
  }
  checkNear(st.verticalBob, 0.0f, 1e-6f, "bob_stationary_vertical_zero");
  checkNear(st.lateralBob, 0.0f, 1e-6f, "bob_stationary_lateral_zero");

  tf2::native::ViewModelBobState moving;
  float minV = 1e9f, maxV = -1e9f, minL = 1e9f, maxL = -1e9f;
  for (int t = 0; t < 120; ++t) {
    tf2::native::updateViewModelBob(moving, 320.0f, t * dt, dt);
    minV = moving.verticalBob < minV ? moving.verticalBob : minV;
    maxV = moving.verticalBob > maxV ? moving.verticalBob : maxV;
    minL = moving.lateralBob < minL ? moving.lateralBob : minL;
    maxL = moving.lateralBob > maxL ? moving.lateralBob : maxL;
  }
  checkTrue(minV >= -7.0f && maxV <= 4.0f, "bob_vertical_clamped");
  checkTrue(minL >= -7.0f && maxL <= 4.0f, "bob_lateral_clamped");
  checkTrue(maxV - minV > 0.5f, "bob_moving_oscillates");

  std::array<float, 3> origin{10.0f, 20.0f, 30.0f};
  std::array<float, 3> angles{0.0f, 0.0f, 0.0f};
  tf2::native::applyViewModelBob(origin, angles, moving);
  checkTrue(origin[0] != 10.0f || origin[1] != 20.0f || origin[2] != 30.0f,
    "bob_modifies_origin");
  checkTrue(angles[0] != 0.0f || angles[1] != 0.0f || angles[2] != 0.0f,
    "bob_modifies_angles");
}

void testBobTickDeterminismAndSeek() {
  const float dt = 1.0f / 66.6666667f;
  auto speedFn = [](std::int32_t tick) -> float {
    return (tick >= 10 && tick <= 50) ? 280.0f : 120.0f;
  };

  tf2::native::ViewModelBobState continuous;
  for (std::int32_t t = 0; t <= 100; ++t) {
    tf2::native::updateViewModelBob(continuous, speedFn(t), t * dt, dt);
  }

  tf2::native::ViewModelBobState seeked;
  tf2::native::advanceViewModelBobTicks(seeked, 0, 100, dt, speedFn);

  checkNear(seeked.lastSpeed, continuous.lastSpeed, 0.0f, "seek_exact_lastSpeed");
  checkNear(seeked.bobTime, continuous.bobTime, 0.0f, "seek_exact_bobTime");
  checkNear(seeked.verticalBob, continuous.verticalBob, 0.0f, "seek_exact_verticalBob");
  checkNear(seeked.lateralBob, continuous.lateralBob, 0.0f, "seek_exact_lateralBob");
}

void testLagDefaultOffAndActive() {
  tf2::native::ViewModelLagState lag;
  std::array<float, 3> origin{1.0f, 2.0f, 3.0f};
  tf2::native::applyViewModelLag(origin, {10.0f, 45.0f, 0.0f}, lag, 1.0f);
  checkNear(origin[0], 1.0f, 0.0f, "lag_default_off_x");
  checkNear(origin[1], 2.0f, 0.0f, "lag_default_off_y");
  checkNear(origin[2], 3.0f, 0.0f, "lag_default_off_z");
  checkTrue(!lag.hasLaggedAngles, "lag_default_off_no_state");

  tf2::native::ViewModelLagConfig activeCfg;
  activeCfg.swayInterp = 0.1f;
  activeCfg.swayScale = 5.0f;
  tf2::native::applyViewModelLag(origin, {0.0f, 0.0f, 0.0f}, lag, 0.0f, activeCfg);
  tf2::native::applyViewModelLag(origin, {0.0f, 30.0f, 0.0f}, lag, 0.1f, activeCfg);
  checkTrue(lag.hasLaggedAngles, "lag_active_records_state");
  checkNear(lag.laggedAngles[1], 0.0f, 1e-4f, "lag_active_interp_100ms");
  checkTrue(std::fabs(origin[0] - 1.0f) > 0.1f || std::fabs(origin[1] - 2.0f) > 0.1f,
    "lag_active_offsets_origin");
}

} // namespace

int main() {
  testCa04FovConversion();
  testAngleVectors();
  testStationaryAndMovingBob();
  testBobTickDeterminismAndSeek();
  testLagDefaultOffAndActive();
  std::printf("SELFTEST=%s %d/%d passed\n",
    g_failures == 0 ? "PASS" : "FAIL", g_checks - g_failures, g_checks);
  return g_failures == 0 ? 0 : 1;
}
