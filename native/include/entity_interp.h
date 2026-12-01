#pragma once

// ============================================================================
// CA-02c -- THE SINGLE-POINT INTERPOLATION CORE
//
// WHY THIS FILE EXISTS. CA-02a retains an entity's placement per packet and
// CA-02b answers "what pose does entity E have at scene time T". CA-02c is the
// one arithmetic step every consumer shares: given the two bracketing poses and
// the fraction between them, produce the ONE pose the body, its cosmetics, its
// weapon attachment, the overlay, the spectate relay and the dynamic brush
// consumers all read. Two consumers must never blend the same pair on their own,
// because a second lerp is free to round differently and put a hat 0.1 units off
// the head it belongs to.
//
// This header is deliberately arithmetic only: no rows, no index, no switch
// state, no clock. The CA-02b view decides WHICH two poses bracket the frame,
// and its hold rules decide whether a blend is allowed at all; this core only
// evaluates the blend the caller already decided to take. Keeping it a pure
// function of its arguments means a probe can pin it without a demo, and the
// product cannot grow a second, subtly different interpolation beside it.
//
// OPEN DESIGN DECISION -- TWO ARITHMETIC ANSWERS, NOT YET RECONCILED.
// This file blends Euler angles by shortest arc. The already-merged CA-02b view
// (native/src/entity_interp_view.cpp:398) blends the same bracket by converting
// to quaternions and slerping. These are TWO different arithmetic answers for
// the same pair: they agree in direction but not bit for bit, and can differ
// near the half-turn and across the seam. Nothing here resolves that. F must
// pick the SINGLE answer every consumer shares (including cosmetics, weapon
// attachment, overlay, spectate relay and dynamic brush) BEFORE wiring those
// consumers; do not let one path use Euler and another quaternion and do not
// silently declare them equivalent.
//
// CONTRACT
//   * InterpPose carries origin in map units and angles in DEGREES. There is no
//     per-axis table: pitch, yaw and roll all go through lerpAngleDeg().
//   * lerpAngleDeg() takes the SHORTEST arc. 350 -> 10 at 0.5 is 360, which is
//     the same angle as 0 and not a 340 degree turn through the back. The
//     returned number can therefore lie outside the interval the endpoints use
//     (360 instead of 0, -10 instead of 350); consumers compare angles by
//     difference, never by numeric equality.
//   * frac is the caller's blend position, normally in [0, 1]. The core does not
//     clamp or extrapolate: CA-02b already decides that a blend is legal and a
//     no-blend answer is a hold, and inventing a second clamp here would let the
//     two layers disagree. frac = 0 reproduces the previous pose bit for bit
//     (angles included), which is the "at an exact row tick" answer.
//   * OFF-INERT. `!interpEnabled || teleported` returns `curr` unchanged, so a
//     disabled switch, or a pair the caller marked as a teleport, is bit-for-bit
//     the pose the caller already had. This is the default-off byte gate's
//     requirement: no consumer may see a moved value while the switch is off.
//
// normalizeAngleDeg() maps an angle in degrees into [-180, 180); the Source
// AngleNormalize convention. The 180 boundary maps to -180, and a full turn is
// removed, so 370 -> 10 and 7203.5 -> 3.5. Non-finite input propagates (the
// caller reads live floats and reports them rather than inventing a fallback).
//
// No constant beyond a full turn and its half is used; every other number is an
// argument.
// ============================================================================

#include <cmath>

namespace tf2::native {

// One pose in the shape every consumer already has: m_vecOrigin, and angles in
// degrees from m_angEyeAngles / m_angRotation.
struct InterpPose {
  float origin[3] = {0.0f, 0.0f, 0.0f};
  float angles[3] = {0.0f, 0.0f, 0.0f};
};

// Wrap an angle in degrees into [-180, 180). 360 is a full turn; 180 and -180
// are the same direction, and the canonical representative is -180.
inline float normalizeAngleDeg(float angleDeg) {
  float wrapped = std::fmod(angleDeg, 360.0f);
  if (wrapped >= 180.0f) wrapped -= 360.0f;
  if (wrapped < -180.0f) wrapped += 360.0f;
  return wrapped;
}

// Shortest-arc angle interpolation, in degrees.
//
// Written as from + shortestDelta * frac rather than as an interpolation of
// normalized endpoints. frac = 0 returns `fromDeg` exactly -- including the sign
// of a -0.0f endpoint, which `from + delta * 0` would not preserve under
// round-to-nearest -- so the "bit for bit at frac = 0" claim holds. The explicit
// early return does not alter any 0 < frac <= 1 result.
inline float lerpAngleDeg(float fromDeg, float toDeg, float frac) {
  if (frac == 0.0f) return fromDeg;
  return fromDeg + normalizeAngleDeg(toDeg - fromDeg) * frac;
}

// The single evaluation point. Returns `curr` unchanged when interpolation is
// off or the caller has marked the pair as a teleport (CA-02b's hold verdict);
// otherwise blends position linearly and angles by shortest arc.
inline InterpPose evaluateSinglePointInterp(const InterpPose& prev,
                                            const InterpPose& curr,
                                            float frac,
                                            bool interpEnabled,
                                            bool teleported) {
  if (!interpEnabled || teleported) return curr;

  InterpPose blended;
  for (int axis = 0; axis < 3; ++axis) {
    blended.origin[axis] =
        prev.origin[axis] + (curr.origin[axis] - prev.origin[axis]) * frac;
    blended.angles[axis] = lerpAngleDeg(prev.angles[axis], curr.angles[axis], frac);
  }
  return blended;
}

}  // namespace tf2::native
