#include "pose_accumulate.h"

#include <cmath>

namespace tf2::native {
namespace {

constexpr float kMinNormalLength = 1.0e-8f;

float dot4(const std::array<float, 4>& a, const std::array<float, 4>& b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
}

} // namespace

void quaternionScale(const std::array<float, 4>& p, float t, std::array<float, 4>& out) {
  // Source's QuaternionScale (mathlib/quaternion.cpp): the angle comes from asin
  // of |xyz| -- so it is in [0, 180] -- and the quaternion is first flipped into
  // the w >= 0 hemisphere; the result is then returned to the INPUT's hemisphere.
  // Scaling a rotation past 180 degrees therefore halves its long-way
  // representation: 200 degrees at t = 0.5 is -80 degrees (Source halves the
  // -160 degree shortest arc), not +100, and w stays negative at t = 0.5 and
  // t = 1. The manager's 200-degree fixture pins exactly this.
  float x = p[0];
  float y = p[1];
  float z = p[2];
  float w = p[3];
  const bool longWay = w < 0.0f;
  if (longWay) {
    // Source flips into w >= 0 before reading the angle back.
    x = -x;
    y = -y;
    z = -z;
    w = -w;
  }
  const float xyz = std::sqrt(x * x + y * y + z * z);
  if (!(xyz > kMinNormalLength)) {
    // Zero or 360 degrees: the axis is undefined, so keep the identity in the
    // input's own hemisphere, which is what the flip above leaves.
    out = std::array<float, 4>{{0.0f, 0.0f, 0.0f, longWay ? -1.0f : 1.0f}};
    return;
  }
  // A unit quaternion has |xyz| <= 1; clamp so asin cannot produce a NaN.
  const float sinHalf = xyz > 1.0f ? 1.0f : xyz;
  const float half = std::asin(sinHalf);
  const float scaledHalf = half * t;
  const float factor = std::sin(scaledHalf) / sinHalf;
  out[0] = x * factor;
  out[1] = y * factor;
  out[2] = z * factor;
  out[3] = std::cos(scaledHalf);
  if (longWay) {
    for (std::size_t axis = 0; axis < 4; ++axis) out[axis] = -out[axis];
  }
}

void quaternionMult(const std::array<float, 4>& a, const std::array<float, 4>& b,
    std::array<float, 4>& out) {
  // q and -q are the same rotation, but they are different points on the
  // sphere; composing across that sign boundary takes the long way round. Align
  // b with a first so the product is always the short arc.
  const float sign = dot4(a, b) < 0.0f ? -1.0f : 1.0f;
  const float bx = b[0] * sign;
  const float by = b[1] * sign;
  const float bz = b[2] * sign;
  const float bw = b[3] * sign;
  out[0] = a[3] * bx + a[0] * bw + a[1] * bz - a[2] * by;
  out[1] = a[3] * by - a[0] * bz + a[1] * bw + a[2] * bx;
  out[2] = a[3] * bz + a[0] * by - a[1] * bx + a[2] * bw;
  out[3] = a[3] * bw - a[0] * bx - a[1] * by - a[2] * bz;
}

void quaternionSM(float s, const std::array<float, 4>& p, const std::array<float, 4>& q,
    std::array<float, 4>& out) {
  for (std::size_t axis = 0; axis < 4; ++axis) out[axis] = s * p[axis] + q[axis];
}

void quaternionMA(const std::array<float, 4>& p, float s, const std::array<float, 4>& q,
    std::array<float, 4>& out) {
  for (std::size_t axis = 0; axis < 4; ++axis) out[axis] = p[axis] + s * q[axis];
}

void quaternionNormalize(const std::array<float, 4>& in, std::array<float, 4>& out) {
  const float length = std::sqrt(dot4(in, in));
  if (!(length > kMinNormalLength)) {
    out = std::array<float, 4>{{0.0f, 0.0f, 0.0f, 1.0f}};
    return;
  }
  for (std::size_t axis = 0; axis < 4; ++axis) out[axis] = in[axis] / length;
}

void radianEulerToQuat(float roll, float pitch, float yaw, std::array<float, 4>& out) {
  const float halfRoll = roll * 0.5f;
  const float halfPitch = pitch * 0.5f;
  const float halfYaw = yaw * 0.5f;
  const float sr = std::sin(halfRoll);
  const float cr = std::cos(halfRoll);
  const float sp = std::sin(halfPitch);
  const float cp = std::cos(halfPitch);
  const float sy = std::sin(halfYaw);
  const float cy = std::cos(halfYaw);
  out[0] = sr * cp * cy - cr * sp * sy;
  out[1] = cr * sp * cy + sr * cp * sy;
  out[2] = cr * cp * sy - sr * sp * cy;
  out[3] = cr * cp * cy + sr * sp * sy;
}

} // namespace tf2::native
