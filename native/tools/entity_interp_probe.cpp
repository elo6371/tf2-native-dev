// CA-02c single-point interpolation core probe (self-test; no D3D, no capture).
// Built as the entity_interp_probe target by native/cmake/tf2-probes-protocol.cmake.
//
// WHY A SELF-TEST. The core is six floats and three operations, but two of its
// properties are load-bearing for gates that do not exist yet:
//   * OFF-INERT: with the switch off (or the pair marked teleported) the answer
//     must be bit-for-bit `curr`. The default-off byte gate compares frames, and
//     any representation drift here moves a pixel with the feature off.
//   * SHORTEST ARC: a yaw crossing 0 must take the 20 degree path, not the 340
//     degree one. A midpoint of 350 -> 10 is 360 (angle-equal to 0), not 180.
// The assertions below write down the expected answer before the code runs, so a
// mistake is a red assertion instead of a player sliding through a wall later.
//
// Usage: entity_interp_probe [--self-test] [--self-test-verbose]
// Exit: 0 = every assertion held; 1 = one did not.

#include "entity_interp.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace {

int g_checks = 0;
int g_failures = 0;
bool g_verboseChecks = false;

// --self-test-verbose turns every assertion into one machine-readable line,
// "CHECK[<ordinal>] <label> = ok|fail", so a mutation runner can match the list
// one by one and cannot be satisfied by a suite that silently ran a shorter one.
void check(bool condition, const char* what) {
  ++g_checks;
  if (g_verboseChecks) {
    std::printf("CHECK[%d] %s = %s\n", g_checks, what, condition ? "ok" : "fail");
  }
  if (condition) return;
  ++g_failures;
  std::printf("SELF-TEST FAILED: %s\n", what);
}

bool sameBits(const float* left, const float* right, int count) {
  return std::memcmp(left, right, sizeof(float) * static_cast<std::size_t>(count)) == 0;
}

bool samePoseBits(const tf2::native::InterpPose& left,
                  const tf2::native::InterpPose& right) {
  return sameBits(left.origin, right.origin, 3) && sameBits(left.angles, right.angles, 3);
}

float shortestDeltaDeg(float fromDeg, float toDeg) {
  return tf2::native::normalizeAngleDeg(toDeg - fromDeg);
}

bool angleNear(float actualDeg, float expectedDeg, float epsDeg) {
  return std::fabs(shortestDeltaDeg(actualDeg, expectedDeg)) <= epsDeg;
}

bool near(float actual, float expected, float eps) {
  return std::fabs(actual - expected) <= eps;
}

bool finitePose(const tf2::native::InterpPose& pose) {
  for (int axis = 0; axis < 3; ++axis) {
    if (!std::isfinite(pose.origin[axis]) || !std::isfinite(pose.angles[axis])) return false;
  }
  return true;
}

tf2::native::InterpPose samePose() {
  tf2::native::InterpPose pose;
  pose.origin[0] = -1.25f; pose.origin[1] = 2.5f;  pose.origin[2] = 1000.0f;
  pose.angles[0] = -89.0f; pose.angles[1] = 179.5f; pose.angles[2] = 0.0f;
  return pose;
}

void testNormalize() {
  using tf2::native::normalizeAngleDeg;
  check(normalizeAngleDeg(0.0f) == 0.0f, "normalize_zero");
  check(normalizeAngleDeg(370.0f) == 10.0f, "normalize_over_turn");
  check(normalizeAngleDeg(-370.0f) == -10.0f, "normalize_under_turn");
  check(normalizeAngleDeg(7203.5f) == 3.5f, "normalize_large");
  check(normalizeAngleDeg(359.5f) == -0.5f, "normalize_just_below_turn");
  check(normalizeAngleDeg(180.0f) == -180.0f, "normalize_half_turn_boundary");
  check(normalizeAngleDeg(-180.0f) == -180.0f, "normalize_negative_half_turn");
  check(std::isnan(normalizeAngleDeg(std::nanf(""))), "normalize_nan_propagates");
}

void testLerpAngle() {
  using tf2::native::lerpAngleDeg;

  // Shortest arc across the seam. 350 -> 10 is +20, so the midpoint is 360,
  // which is the same direction as 0 -- the 340 degree path is the bug.
  const float upMid = lerpAngleDeg(350.0f, 10.0f, 0.5f);
  check(near(upMid, 360.0f, 1e-5f) && angleNear(upMid, 0.0f, 1e-5f), "lerp_seam_up_mid");
  check(angleNear(lerpAngleDeg(350.0f, 10.0f, 0.25f), 355.0f, 1e-5f), "lerp_seam_up_quarter");
  check(angleNear(lerpAngleDeg(350.0f, 10.0f, 0.75f), 5.0f, 1e-5f), "lerp_seam_up_three_quarter");

  // The same seam walked the other way.
  const float downMid = lerpAngleDeg(10.0f, 350.0f, 0.5f);
  check(near(downMid, 0.0f, 1e-5f) && angleNear(downMid, 0.0f, 1e-5f), "lerp_seam_down_mid");

  // 179 -> -179 is the shortest path through 180, not back through 0.
  check(angleNear(lerpAngleDeg(179.0f, -179.0f, 0.5f), 180.0f, 1e-5f), "lerp_seam_180_mid");

  // Endpoints. frac = 0 must reproduce `from` bit for bit; frac = 1 is
  // angle-equivalent to `to` (it may carry a full turn, e.g. -10 for 350).
  const float from = 350.25f;
  const float atZero = lerpAngleDeg(from, 10.0f, 0.0f);
  check(sameBits(&atZero, &from, 1), "lerp_frac_zero_exact");
  check(angleNear(lerpAngleDeg(10.0f, 350.0f, 1.0f), 350.0f, 1e-5f), "lerp_frac_one_equivalent");

  // frac = 0 must return `fromDeg` exactly even when it is -0.0f: from + 0
  // would fold the sign to +0.0f, so the sign bit is the assertion.
  const float negZeroFrom = -0.0f;
  const float negZeroAtZero = lerpAngleDeg(negZeroFrom, 10.0f, 0.0f);
  check(sameBits(&negZeroAtZero, &negZeroFrom, 1), "lerp_frac_zero_preserves_negative_zero");

  // Pitch is not special-cased: one angle rule for all three axes.
  check(near(lerpAngleDeg(-80.0f, 80.0f, 0.5f), 0.0f, 1e-5f), "lerp_pitch_linear_mid");
}

void testEvaluate() {
  using tf2::native::InterpPose;
  using tf2::native::evaluateSinglePointInterp;

  InterpPose prev;
  prev.origin[0] = 2.0f;  prev.origin[1] = 4.0f;  prev.origin[2] = 6.0f;
  prev.angles[0] = 10.0f; prev.angles[1] = 350.0f; prev.angles[2] = -170.0f;

  InterpPose curr;
  curr.origin[0] = 4.0f;  curr.origin[1] = 8.0f;  curr.origin[2] = 10.0f;
  curr.angles[0] = 30.0f; curr.angles[1] = 10.0f;  curr.angles[2] = 170.0f;

  // OFF: `curr` unchanged, bit for bit, whatever the pair looks like.
  const InterpPose off = evaluateSinglePointInterp(prev, curr, 0.5f, false, false);
  check(samePoseBits(off, curr), "off_returns_curr_bits");
  check(off.origin[0] == 4.0f && off.angles[1] == 10.0f, "off_returns_curr_values");

  // OFF wins even with a fraction that would otherwise move every field.
  const InterpPose offQuarter = evaluateSinglePointInterp(prev, curr, 0.25f, false, true);
  check(samePoseBits(offQuarter, curr), "off_and_teleported_returns_curr_bits");

  // ON + teleported: the caller's hold verdict wins over the blend.
  const InterpPose teleport = evaluateSinglePointInterp(prev, curr, 0.5f, true, true);
  check(samePoseBits(teleport, curr), "teleported_returns_curr_bits");

  // ON + frac = 0: the previous pose, bit for bit, both channels.
  const InterpPose zero = evaluateSinglePointInterp(prev, curr, 0.0f, true, false);
  check(samePoseBits(zero, prev), "on_frac_zero_returns_prev_bits");

  // ON + frac = 0.5: position midpoint; yaw 350 -> 10 takes the +20 path and
  // lands on 360 (angle-equal to 0); roll -170 -> 170 takes the -20 shortest
  // path and lands on -180 (angle-equal to 180).
  const InterpPose mid = evaluateSinglePointInterp(prev, curr, 0.5f, true, false);
  check(near(mid.origin[0], 3.0f, 1e-6f) && near(mid.origin[1], 6.0f, 1e-6f)
        && near(mid.origin[2], 8.0f, 1e-6f), "on_mid_origin");
  check(near(mid.angles[0], 20.0f, 1e-5f), "on_mid_pitch_linear");
  check(near(mid.angles[1], 360.0f, 1e-5f) && angleNear(mid.angles[1], 0.0f, 1e-5f),
        "on_mid_yaw_shortest_arc");
  check(near(mid.angles[2], -180.0f, 1e-5f) && angleNear(mid.angles[2], 180.0f, 1e-5f),
        "on_mid_roll_shortest_arc");

  // A pair that already agrees must stay put (adding a zero delta).
  const InterpPose still = samePose();
  const InterpPose stillMid = evaluateSinglePointInterp(still, still, 0.5f, true, false);
  check(samePoseBits(stillMid, still), "on_mid_identical_poses_stay_bits");

  // Purity: the same arguments produce the same bits on every call.
  const InterpPose again = evaluateSinglePointInterp(prev, curr, 0.5f, true, false);
  check(samePoseBits(again, mid), "deterministic_same_args");

  // Non-canonical endpoints survive OFF bit for bit (NaN payload not required
  // to survive arithmetic; it is not arithmetic here).
  InterpPose wildPrev;
  wildPrev.origin[0] = -0.0f; wildPrev.origin[1] = 12345.25f; wildPrev.origin[2] = -3.5f;
  wildPrev.angles[0] = 7203.5f; wildPrev.angles[1] = -7203.5f; wildPrev.angles[2] = 181.0f;
  InterpPose wildCurr = wildPrev;
  wildCurr.angles[0] = 3.5f; wildCurr.angles[1] = -3.5f; wildCurr.angles[2] = -179.0f;
  const InterpPose wildOff = evaluateSinglePointInterp(wildPrev, wildCurr, 0.37f, false, false);
  check(samePoseBits(wildOff, wildCurr), "off_noncanonical_returns_curr_bits");
  const InterpPose wildTeleport = evaluateSinglePointInterp(wildPrev, wildCurr, 0.37f, true, true);
  check(samePoseBits(wildTeleport, wildCurr), "teleported_noncanonical_returns_curr_bits");

  // OFF must also be bit-identical with a NaN endpoint in `curr`: the early
  // return copies `curr`, so no arithmetic ever touches the NaN payload.
  InterpPose nanCurr = curr;
  nanCurr.origin[1] = std::nanf("");
  nanCurr.angles[2] = std::nanf("");
  const InterpPose nanOff = evaluateSinglePointInterp(prev, nanCurr, 0.5f, false, false);
  check(samePoseBits(nanOff, nanCurr), "off_nan_endpoint_returns_curr_bits");

  // ON with a finite pair produces finite fields (no divide, no accumulate).
  check(finitePose(mid), "on_finite_stays_finite");
}

}  // namespace

int main(int argc, char** argv) {
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--self-test-verbose") == 0) {
      g_verboseChecks = true;
    } else if (std::strcmp(argv[i], "--self-test") == 0) {
      // The suite is the default; the flag exists so the gate's command shape
      // matches the other probes.
    }
  }
  testNormalize();
  testLerpAngle();
  testEvaluate();
  std::printf("SELFTEST=%s %d/%d passed\n",
              g_failures == 0 ? "PASS" : "FAIL", g_checks - g_failures, g_checks);
  return g_failures == 0 ? 0 : 1;
}
