// player_camera_test.cpp -- R1-c player chase camera unit matrix.
// Pure C++17; one fake trace callback; no main.cpp / Renderer / collision_world deps.
// ASCII only (safe under MSVC /FC /utf-8 /W4 /WX).

#include "player_camera.h"

#include <cmath>
#include <cstdio>

namespace {

using namespace tf2::native;

int g_checks = 0;
int g_failures = 0;

void checkTrue(bool cond, const char* expr, int line) {
  ++g_checks;
  if (!cond) {
    ++g_failures;
    std::printf("FAIL %s:%d  %s\n", __FILE__, line, expr);
  }
}

void checkNear(double actual, double expected, double tol, const char* expr, int line) {
  ++g_checks;
  if (!std::isfinite(actual) || std::fabs(actual - expected) > tol) {
    ++g_failures;
    std::printf("FAIL %s:%d  %s = %.9f, expected %.9f (tol %.9f)\n",
        __FILE__, line, expr, actual, expected, tol);
  }
}

#define ASSERT_TRUE(cond) checkTrue((cond), #cond, __LINE__)
#define ASSERT_NEAR(actual, expected, tol) checkNear(static_cast<double>(actual), static_cast<double>(expected), static_cast<double>(tol), #actual, __LINE__)

struct MockTrace {
  bool available = true;
  float fraction = 1.0f;
  int calls = 0;
  float lastOrigin[3] = {0.0f, 0.0f, 0.0f};
  float lastEnd[3] = {0.0f, 0.0f, 0.0f};
  float lastWallHalf = 0.0f;
  std::uint32_t lastMask = 0;
};

bool mockTrace(const float origin[3], const float end[3], float wallHalfExtent,
    std::uint32_t contentsMask, void* user, PlayerChaseTraceResult& out) {
  MockTrace* mock = static_cast<MockTrace*>(user);
  if (mock == nullptr || !mock->available) return false;
  ++mock->calls;
  mock->lastWallHalf = wallHalfExtent;
  mock->lastMask = contentsMask;
  for (int axis = 0; axis < 3; ++axis) {
    mock->lastOrigin[axis] = origin[axis];
    mock->lastEnd[axis] = end[axis];
  }
  out = PlayerChaseTraceResult{};
  out.fraction = mock->fraction;
  for (int axis = 0; axis < 3; ++axis) {
    out.endPosition[axis] = origin[axis] + (end[axis] - origin[axis]) * mock->fraction;
  }
  return true;
}

PlayerChaseParams baseParams() {
  PlayerChaseParams params;
  params.targetOrigin[0] = 100.0f;
  params.targetOrigin[1] = 200.0f;
  params.targetOrigin[2] = 300.0f;
  params.targetAlive = true;
  params.targetDucking = false;
  params.modelScale = 1.0f;
  params.targetAnimating = false;
  params.viewPitch = 0.0f;
  params.viewYaw = 0.0f;
  params.viewRoll = 0.0f;
  params.frameTime = 0.0f;
  params.previousDistance = 0.0f;
  params.previousEyeOrigin[0] = 100.0f - 16.0f;
  params.previousEyeOrigin[1] = 200.0f;
  params.previousEyeOrigin[2] = 372.0f;
  return params;
}

void testConstantsAndViewHeight() {
  // [S] tf_gamerules.cpp:1068-1082: 72 standing, 45 ducking, 14 dead; dead wins.
  ASSERT_NEAR(playerChaseViewHeight(true, false, 1.0f), 72.0f, 1e-6);
  ASSERT_NEAR(playerChaseViewHeight(true, true, 1.0f), 45.0f, 1e-6);
  ASSERT_NEAR(playerChaseViewHeight(false, false, 1.0f), 14.0f, 1e-6);
  ASSERT_NEAR(playerChaseViewHeight(false, true, 1.0f), 14.0f, 1e-6);
  ASSERT_NEAR(playerChaseViewHeight(true, false, 0.5f), 36.0f, 1e-6);
  ASSERT_NEAR(playerChaseViewHeight(true, true, 2.0f), 90.0f, 1e-6);
  ASSERT_NEAR(playerChaseViewHeight(false, false, 2.0f), 28.0f, 1e-6);

  // [S] AngleVectors: pitch/yaw, roll does not affect forward.
  float forward[3] = {0.0f, 0.0f, 0.0f};
  ASSERT_TRUE(playerChaseForward(0.0f, 0.0f, forward));
  ASSERT_NEAR(forward[0], 1.0f, 1e-6);
  ASSERT_NEAR(forward[1], 0.0f, 1e-6);
  ASSERT_NEAR(forward[2], 0.0f, 1e-6);
  ASSERT_TRUE(playerChaseForward(0.0f, 90.0f, forward));
  ASSERT_NEAR(forward[0], 0.0f, 1e-6);
  ASSERT_NEAR(forward[1], 1.0f, 1e-6);
  ASSERT_NEAR(forward[2], 0.0f, 1e-6);
  ASSERT_TRUE(playerChaseForward(-90.0f, 0.0f, forward));
  ASSERT_NEAR(forward[0], 0.0f, 1e-6);
  ASSERT_NEAR(forward[1], 0.0f, 1e-6);
  ASSERT_NEAR(forward[2], 1.0f, 1e-6);
  ASSERT_TRUE(!playerChaseForward(0.0f, 0.0f, nullptr));
  ASSERT_TRUE(!playerChaseForward(std::nanf(""), 0.0f, forward));
}

void testDistanceClampAndNoWallLine() {
  // Non-animating player: 0 -> 16 floor, 1000 -> 96 cap, 10 + 0.1*48 -> 16.
  {
    PlayerChaseParams params = baseParams();
    MockTrace mock;
    PlayerChaseResult out;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_TRUE(out.ok);
    ASSERT_NEAR(out.distance, 16.0f, 1e-5);
    ASSERT_TRUE(!out.blocked);
    ASSERT_NEAR(out.fraction, 1.0f, 1e-6);
    ASSERT_TRUE(mock.calls == 1);

    params.previousDistance = 1000.0f;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.distance, 96.0f, 1e-5);
    ASSERT_TRUE(out.distance >= 16.0f && out.distance <= 96.0f);

    params.previousDistance = 10.0f;
    params.frameTime = 0.1f;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.distance, 16.0f, 1e-5);

    params.previousDistance = 50.0f;
    params.frameTime = 0.1f;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.distance, 54.8f, 1e-4);
    ASSERT_TRUE(out.distance >= 16.0f && out.distance <= 96.0f);
  }

  // No wall: camera point is exactly origin - distance*forward on the sight line.
  {
    PlayerChaseParams params = baseParams();
    params.previousDistance = 1000.0f;  // desired 96
    MockTrace mock;
    PlayerChaseResult out;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    const float* origin = out.traceStart;
    const float* eye = out.eyeOrigin;
    ASSERT_NEAR(origin[2], 372.0f, 1e-5);  // target origin + standing eye 72
    ASSERT_NEAR(eye[0], origin[0] - 96.0f, 1e-5);
    ASSERT_NEAR(eye[1], origin[1], 1e-5);
    ASSERT_NEAR(eye[2], origin[2], 1e-5);

    // Collinearity: (eye-origin) x forward == 0 and the dot is negative.
    const float delta[3] = {eye[0] - origin[0], eye[1] - origin[1], eye[2] - origin[2]};
    const float cross[3] = {
        delta[1] * out.forward[2] - delta[2] * out.forward[1],
        delta[2] * out.forward[0] - delta[0] * out.forward[2],
        delta[0] * out.forward[1] - delta[1] * out.forward[0]};
    ASSERT_NEAR(cross[0], 0.0f, 1e-5);
    ASSERT_NEAR(cross[1], 0.0f, 1e-5);
    ASSERT_NEAR(cross[2], 0.0f, 1e-5);
    const float dot = delta[0] * out.forward[0] + delta[1] * out.forward[1]
        + delta[2] * out.forward[2];
    ASSERT_NEAR(dot, -96.0f, 1e-5);

    // The one sweep request is origin -> that same point with +/-6 and MASK_SOLID.
    ASSERT_NEAR(mock.lastWallHalf, 6.0f, 1e-6);
    ASSERT_TRUE(mock.lastMask == 0x0200400Bu);
    ASSERT_NEAR(mock.lastOrigin[0], origin[0], 1e-6);
    ASSERT_NEAR(mock.lastEnd[0], eye[0], 1e-6);
  }

  // Animating target (a player is C_BaseAnimating) snaps to max 96.
  {
    PlayerChaseParams params = baseParams();
    params.targetAnimating = true;
    params.previousDistance = 0.0f;
    MockTrace mock;
    PlayerChaseResult out;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.distance, 96.0f, 1e-5);
  }

  // Scale 2: min 64, max 384; animating snaps to 384.
  {
    PlayerChaseParams params = baseParams();
    params.targetAnimating = true;
    params.modelScale = 2.0f;
    MockTrace mock;
    PlayerChaseResult out;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.distance, 384.0f, 1e-4);
    ASSERT_NEAR(out.eyeOrigin[0], params.targetOrigin[0] - 384.0f, 1e-4);
  }
}

void testFractionThirtyPercent() {
  // [S] c_baseplayer.cpp:1569-1573: fraction 0.3 moves the eye to the 30% point;
  // the stored distance is |origin - eyeOrigin passed into the frame|, not 30% of 96.
  PlayerChaseParams params = baseParams();
  params.targetAnimating = true;  // desired 96
  params.previousEyeOrigin[0] = 100.0f - 16.0f;  // |origin - previousEye| = 16
  params.previousEyeOrigin[2] = 372.0f;
  MockTrace mock;
  mock.fraction = 0.3f;
  PlayerChaseResult out;
  ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));

  ASSERT_TRUE(out.ok);
  ASSERT_TRUE(out.blocked);
  ASSERT_NEAR(out.fraction, 0.3f, 1e-6);
  ASSERT_NEAR(out.eyeOrigin[0], 100.0f - 96.0f * 0.3f, 1e-4);
  ASSERT_NEAR(out.eyeOrigin[1], 200.0f, 1e-4);
  ASSERT_NEAR(out.eyeOrigin[2], 372.0f, 1e-4);
  ASSERT_NEAR(out.distance, 16.0f, 1e-4);
  ASSERT_TRUE(out.distance >= 16.0f && out.distance <= 96.0f);
  ASSERT_NEAR(mock.lastEnd[0], 100.0f - 96.0f, 1e-4);  // sweep still 96 long

  // A second blocked frame with previousEye at the 30% point records 28.8, the
  // distance from origin to that point (not 96 and not 16).
  params.previousEyeOrigin[0] = 100.0f - 96.0f * 0.3f;
  ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
  ASSERT_NEAR(out.distance, 28.8f, 1e-4);
}

void testOffsetsAndTraceFailClosed() {
  // Standing / ducking / dead view offsets are folded into the trace start.
  {
    PlayerChaseParams params = baseParams();
    MockTrace mock;
    PlayerChaseResult out;

    params.targetAlive = true;
    params.targetDucking = false;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.traceStart[2], 372.0f, 1e-5);

    params.targetDucking = true;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.traceStart[2], 345.0f, 1e-5);

    params.targetAlive = false;
    params.targetDucking = true;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.traceStart[2], 314.0f, 1e-5);

    // Pitch and roll are passed through; only pitch/yaw drive forward.
    params.targetAlive = true;
    params.targetDucking = false;
    params.viewPitch = 10.0f;
    params.viewYaw = 90.0f;
    params.viewRoll = 5.0f;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.pitch, 10.0f, 1e-6);
    ASSERT_NEAR(out.yaw, 90.0f, 1e-6);
    ASSERT_NEAR(out.roll, 5.0f, 1e-6);
    const float expectedForwardY = std::cos(10.0f * 3.14159265358979323846f / 180.0f);
    ASSERT_NEAR(out.forward[1], expectedForwardY, 1e-5);
  }

  // Missing / failed / invalid trace never returns a successful pose.
  {
    PlayerChaseParams params = baseParams();
    PlayerChaseResult out;
    ASSERT_TRUE(!calcPlayerChaseCamera(params, nullptr, nullptr, out));
    ASSERT_TRUE(!out.ok);

    MockTrace unavailable;
    unavailable.available = false;
    ASSERT_TRUE(!calcPlayerChaseCamera(params, mockTrace, &unavailable, out));
    ASSERT_TRUE(!out.ok);

    MockTrace badFraction;
    badFraction.fraction = 1.5f;
    ASSERT_TRUE(!calcPlayerChaseCamera(params, mockTrace, &badFraction, out));
    ASSERT_TRUE(!out.ok);

    MockTrace negativeFraction;
    negativeFraction.fraction = -0.1f;
    ASSERT_TRUE(!calcPlayerChaseCamera(params, mockTrace, &negativeFraction, out));
    ASSERT_TRUE(!out.ok);
  }

  // Train and boss branches follow [S] c_baseplayer.cpp:1530-1553.
  {
    PlayerChaseParams params = baseParams();
    params.isTrain = true;
    params.previousDistance = 0.0f;
    MockTrace mock;
    PlayerChaseResult out;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.distance, 16.0f, 1e-5);  // train only widens max
    params.previousDistance = 1000.0f;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.distance, 240.0f, 1e-4);

    params.isTrain = false;
    params.isBossNextBot = true;
    params.previousDistance = 0.0f;
    ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, out));
    ASSERT_NEAR(out.distance, 240.0f, 1e-4);  // boss branch snaps to max
  }
}

void testDeterminism() {
  PlayerChaseParams params = baseParams();
  params.viewYaw = 37.0f;
  params.viewPitch = -5.0f;
  params.frameTime = 0.25f;
  params.previousDistance = 50.0f;
  MockTrace mock;
  PlayerChaseResult first;
  PlayerChaseResult second;
  ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, first));
  ASSERT_TRUE(calcPlayerChaseCamera(params, mockTrace, &mock, second));
  for (int axis = 0; axis < 3; ++axis) {
    ASSERT_NEAR(first.eyeOrigin[axis], second.eyeOrigin[axis], 0.0);
    ASSERT_NEAR(first.traceStart[axis], second.traceStart[axis], 0.0);
    ASSERT_NEAR(first.traceEnd[axis], second.traceEnd[axis], 0.0);
  }
  ASSERT_NEAR(first.distance, second.distance, 0.0);
}

}  // namespace

int main() {
  testConstantsAndViewHeight();
  testDistanceClampAndNoWallLine();
  testFractionThirtyPercent();
  testOffsetsAndTraceFailClosed();
  testDeterminism();

  if (g_failures == 0) {
    std::printf("SELFTEST=PASS %d/%d passed\n", g_checks, g_checks);
    return 0;
  }
  std::printf("SELFTEST=FAIL %d failures of %d checks\n", g_failures, g_checks);
  return 1;
}
