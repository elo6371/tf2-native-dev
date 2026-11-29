#include "entity_interp_view.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <utility>

namespace tf2::native {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDegreesToRadians = kPi / 180.0;
constexpr double kRadiansToDegrees = 180.0 / kPi;

struct Quaternion {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  float w = 1.0f;
};

Quaternion normalizeQuaternion(const Quaternion& q) {
  const double length = std::sqrt(static_cast<double>(q.x) * q.x
                                  + static_cast<double>(q.y) * q.y
                                  + static_cast<double>(q.z) * q.z
                                  + static_cast<double>(q.w) * q.w);
  if (!(length > 0.0)) return Quaternion{};
  const double inverse = 1.0 / length;
  Quaternion normalized;
  normalized.x = static_cast<float>(q.x * inverse);
  normalized.y = static_cast<float>(q.y * inverse);
  normalized.z = static_cast<float>(q.z * inverse);
  normalized.w = static_cast<float>(q.w * inverse);
  return normalized;
}

// Source's AngleQuaternion (mathlib), with QAngle laid out as (pitch, yaw, roll):
// the same order the transform rows store. Angles go through this function and
// back through quaternionAngles, so a blend never introduces a convention of its
// own.
Quaternion angleQuaternion(const float angles[3]) {
  const double halfYaw = static_cast<double>(angles[1]) * kDegreesToRadians * 0.5;
  const double halfPitch = static_cast<double>(angles[0]) * kDegreesToRadians * 0.5;
  const double halfRoll = static_cast<double>(angles[2]) * kDegreesToRadians * 0.5;
  const double sy = std::sin(halfYaw);
  const double cy = std::cos(halfYaw);
  const double sp = std::sin(halfPitch);
  const double cp = std::cos(halfPitch);
  const double sr = std::sin(halfRoll);
  const double cr = std::cos(halfRoll);
  Quaternion q;
  q.x = static_cast<float>(sr * cp * cy - cr * sp * sy);
  q.y = static_cast<float>(cr * sp * cy + sr * cp * sy);
  q.z = static_cast<float>(cr * cp * sy - sr * sp * cy);
  q.w = static_cast<float>(cr * cp * cy + sr * sp * sy);
  return q;
}

// Shortest-path spherical blend. The dot-sign flip is what makes a 350 -> 10
// degree yaw turn travel 20 degrees instead of 340.
Quaternion quaternionSlerp(const Quaternion& a, const Quaternion& b, double t) {
  double bx = b.x;
  double by = b.y;
  double bz = b.z;
  double bw = b.w;
  double dot = static_cast<double>(a.x) * bx + static_cast<double>(a.y) * by
             + static_cast<double>(a.z) * bz + static_cast<double>(a.w) * bw;
  if (dot < 0.0) {
    dot = -dot;
    bx = -bx;
    by = -by;
    bz = -bz;
    bw = -bw;
  }
  if (dot > 1.0) dot = 1.0;
  Quaternion blended;
  if (dot > 0.9995) {
    blended.x = static_cast<float>(a.x + (bx - a.x) * t);
    blended.y = static_cast<float>(a.y + (by - a.y) * t);
    blended.z = static_cast<float>(a.z + (bz - a.z) * t);
    blended.w = static_cast<float>(a.w + (bw - a.w) * t);
    return normalizeQuaternion(blended);
  }
  const double theta = std::acos(dot);
  const double sinTheta = std::sin(theta);
  const double weightA = std::sin((1.0 - t) * theta) / sinTheta;
  const double weightB = std::sin(t * theta) / sinTheta;
  blended.x = static_cast<float>(weightA * a.x + weightB * bx);
  blended.y = static_cast<float>(weightA * a.y + weightB * by);
  blended.z = static_cast<float>(weightA * a.z + weightB * bz);
  blended.w = static_cast<float>(weightA * a.w + weightB * bw);
  return normalizeQuaternion(blended);
}

// Source's QuaternionMatrix + MatrixAngles, so the blend comes back out in the
// same QAngle convention the rows went in with.
void quaternionAngles(const Quaternion& q, float angles[3]) {
  const float xx = q.x * q.x;
  const float yy = q.y * q.y;
  const float zz = q.z * q.z;
  const float m00 = 1.0f - 2.0f * yy - 2.0f * zz;
  const float m01 = 2.0f * q.x * q.y + 2.0f * q.w * q.z;
  const float m02 = 2.0f * q.x * q.z - 2.0f * q.w * q.y;
  const float m10 = 2.0f * q.x * q.y - 2.0f * q.w * q.z;
  const float m11 = 1.0f - 2.0f * xx - 2.0f * zz;
  // m20 and m21 are omitted under /W4 /WX (not read by the Euler extraction
  // below; they match Source's QuaternionMatrix layout).
  const float m12 = 2.0f * q.y * q.z + 2.0f * q.w * q.x;
  const float m22 = 1.0f - 2.0f * xx - 2.0f * yy;
  const float xyDistance = std::sqrt(m00 * m00 + m01 * m01);
  if (xyDistance > 0.001f) {
    angles[1] = static_cast<float>(std::atan2(static_cast<double>(m01),
                                              static_cast<double>(m00)) * kRadiansToDegrees);
    angles[0] = static_cast<float>(std::atan2(-static_cast<double>(m02),
                                              static_cast<double>(xyDistance)) * kRadiansToDegrees);
    angles[2] = static_cast<float>(std::atan2(static_cast<double>(m12),
                                              static_cast<double>(m22)) * kRadiansToDegrees);
    return;
  }
  // Pitch +/-90 degenerates: the xy plane collapses, so yaw and roll are not
  // separable and any particular split is a convention choice. Nothing pins these
  // values (group-c F9 -> NOT COVERED): a wrong but self-consistent split would
  // satisfy whatever number an assertion picked.
  angles[1] = static_cast<float>(std::atan2(-static_cast<double>(m10),
                                            static_cast<double>(m11)) * kRadiansToDegrees);
  angles[0] = static_cast<float>(std::atan2(-static_cast<double>(m02),
                                            static_cast<double>(xyDistance)) * kRadiansToDegrees);
  angles[2] = 0.0f;
}

bool sameFloats(const float left[3], const float right[3]) {
  return std::memcmp(left, right, sizeof(float) * 3u) == 0;
}

// A hold is a copy of the earlier row, floats included, so a hold at an exact
// tick is byte-identical to the retained data.
//
// tickA/tickB record the bracket the caller resolved, not the row that was
// copied: a hold rule that fires inside an existing bracket must leave that
// bracket alone (the reason field names the rule, the bracket names the pair).
// Only the paths that hold without ever resolving a pair -- an exact tick hit or
// an edge -- arrive here with the bracket unset, and those fill it from the row.
void fillHold(EntityInterpolatedTransform& out, const EntityTransformSample& row) {
  out.valid = true;
  out.source = "hold";
  if (out.tickA < 0) out.tickA = row.tick;
  if (out.tickB < 0) out.tickB = row.tick;
  out.frac = 0.0;
  out.hasOrigin = (row.flags & kEntityTransformHasOrigin) != 0;
  out.hasAngles = (row.flags & kEntityTransformHasAngles) != 0;
  if (out.hasOrigin) std::memcpy(out.origin, row.origin, sizeof(out.origin));
  if (out.hasAngles) std::memcpy(out.angles, row.angles, sizeof(out.angles));
}

// Global position (into index.order) of the newest row at or before sceneTick.
// The caller guarantees sceneTick >= firstTick, so a series in tick order always
// answers with at least its first row.
std::size_t lastPositionAtOrBefore(const std::vector<EntityTransformSample>& rows,
                                   const EntityInterpIndex& index,
                                   const EntityInterpSeries& series,
                                   double sceneTick) {
  const std::size_t first = series.firstRow;
  const std::size_t count = series.rowCount;
  if (series.timeOrderBroken) {
    std::size_t best = first;
    for (std::size_t offset = 0; offset < count; ++offset) {
      const std::size_t position = first + offset;
      if (static_cast<double>(rows[index.order[position]].tick) <= sceneTick) best = position;
    }
    return best;
  }
  std::size_t low = 0u;
  std::size_t high = count;
  while (low < high) {
    const std::size_t middle = low + (high - low) / 2u;
    if (static_cast<double>(rows[index.order[first + middle]].tick) <= sceneTick) {
      low = middle + 1u;
    } else {
      high = middle;
    }
  }
  if (low == 0u) return first;
  return first + (low - 1u);
}

}  // namespace

EntityInterpIndex buildEntityInterpIndex(const std::vector<EntityTransformSample>& rows) {
  EntityInterpIndex index;
  if (rows.empty()) return index;

  // Pass 1: assign every lifetime a series id and count its rows.
  std::unordered_map<std::uint64_t, std::uint32_t> ids;
  ids.reserve(rows.size() < 4096u ? rows.size() : 4096u);
  std::vector<std::uint32_t> counts;
  for (std::size_t rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
    const EntityTransformSample& row = rows[rowIndex];
    const std::uint64_t key = (static_cast<std::uint64_t>(row.generation) << 16)
                            | static_cast<std::uint64_t>(row.entityIndex);
    const auto inserted = ids.try_emplace(key, static_cast<std::uint32_t>(index.series.size()));
    if (inserted.second) {
      EntityInterpSeries series;
      series.entityIndex = row.entityIndex;
      series.generation = row.generation;
      index.series.push_back(series);
      counts.push_back(0u);
    }
    ++counts[inserted.first->second];
  }

  std::uint64_t total = 0u;
  for (std::size_t seriesIndex = 0; seriesIndex < index.series.size(); ++seriesIndex) {
    index.series[seriesIndex].firstRow = static_cast<std::uint32_t>(total);
    index.series[seriesIndex].rowCount = counts[seriesIndex];
    total += counts[seriesIndex];
  }
  index.order.assign(static_cast<std::size_t>(total), 0u);

  // Pass 2: fill each series' contiguous slice of the grouped order.
  std::vector<std::uint32_t> cursor(index.series.size());
  for (std::size_t seriesIndex = 0; seriesIndex < index.series.size(); ++seriesIndex) {
    cursor[seriesIndex] = index.series[seriesIndex].firstRow;
  }
  for (std::size_t rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
    const EntityTransformSample& row = rows[rowIndex];
    const std::uint64_t key = (static_cast<std::uint64_t>(row.generation) << 16)
                            | static_cast<std::uint64_t>(row.entityIndex);
    const std::uint32_t seriesId = ids.find(key)->second;
    index.order[cursor[seriesId]] = static_cast<std::uint32_t>(rowIndex);
    ++cursor[seriesId];
  }

  // Per-series facts: tick bounds, player flag, and the defensive ordering check.
  for (EntityInterpSeries& series : index.series) {
    const std::uint32_t first = series.firstRow;
    const std::uint32_t count = series.rowCount;
    std::int32_t previousTick = rows[index.order[first]].tick;
    series.firstTick = previousTick;
    series.lastTick = rows[index.order[first + count - 1u]].tick;
    if ((rows[index.order[first]].flags & kEntityTransformPlayerClass) != 0) {
      series.playerClass = true;
    }
    for (std::uint32_t offset = 1u; offset < count; ++offset) {
      const EntityTransformSample& row = rows[index.order[first + offset]];
      if (row.tick < previousTick) series.timeOrderBroken = true;
      previousTick = row.tick;
      if ((row.flags & kEntityTransformPlayerClass) != 0) series.playerClass = true;
    }
  }

  index.lookup = std::move(ids);
  return index;
}

const EntityInterpSeries* findEntityInterpSeries(const EntityInterpIndex& index,
                                                 std::uint16_t entityIndex,
                                                 std::uint32_t generation) {
  const std::uint64_t key = (static_cast<std::uint64_t>(generation) << 16)
                          | static_cast<std::uint64_t>(entityIndex);
  const auto found = index.lookup.find(key);
  if (found == index.lookup.end()) return nullptr;
  return &index.series[found->second];
}

EntityInterpolatedTransform interpolatedTransform(
    const std::vector<EntityTransformSample>& rows,
    const EntityInterpIndex& index,
    std::uint16_t entityIndex,
    std::uint32_t generation,
    double sceneTick,
    const EntityInterpLimits& limits,
    const EntityInterpDeathQuery* death) {
  EntityInterpolatedTransform out;
  out.entityIndex = entityIndex;
  out.generation = generation;
  if (!limits.enabled) {
    out.reason = "disabled";
    return out;
  }
  const EntityInterpSeries* series = findEntityInterpSeries(index, entityIndex, generation);
  if (series == nullptr || series->rowCount == 0u) {
    out.reason = "no-series";
    return out;
  }
  if (sceneTick < static_cast<double>(series->firstTick)) {
    out.reason = "before-first";
    return out;
  }
  if (sceneTick >= static_cast<double>(series->lastTick)) {
    const std::size_t lastPosition = series->firstRow + series->rowCount - 1u;
    fillHold(out, rows[index.order[lastPosition]]);
    out.reason = "edge";
    return out;
  }
  const std::size_t position = lastPositionAtOrBefore(rows, index, *series, sceneTick);
  const EntityTransformSample& earlier = rows[index.order[position]];
  if (static_cast<double>(earlier.tick) == sceneTick) {
    fillHold(out, earlier);
    out.reason = "ok";
    return out;
  }
  const std::size_t nextPosition = position + 1u;
  const std::size_t seriesEnd = static_cast<std::size_t>(series->firstRow) + series->rowCount;
  if (nextPosition >= seriesEnd) {
    fillHold(out, earlier);
    out.reason = "edge";
    return out;
  }
  const EntityTransformSample& later = rows[index.order[nextPosition]];
  const std::int32_t span = later.tick - earlier.tick;
  if (span <= 0) {
    fillHold(out, earlier);
    out.reason = "span";
    return out;
  }
  out.tickA = earlier.tick;
  out.tickB = later.tick;
  out.frac = (sceneTick - static_cast<double>(earlier.tick)) / static_cast<double>(span);
  if (out.frac < 0.0) out.frac = 0.0;
  if (out.frac > 1.0) out.frac = 1.0;

  // Hold rules, in the order CA-02-INTERP-PLAN section 2.3 lists them. A hold
  // copies the earlier row; the reason names the first rule that fired. There is
  // no generation rule here: both ends come from one series, and a series is
  // keyed by (generation, entity), so the pair can never straddle a lifetime.
  if ((earlier.flags & kEntityTransformDormant) != 0
      || (later.flags & kEntityTransformDormant) != 0) {
    fillHold(out, earlier);
    out.reason = "dormant";
    return out;
  }
  // Parented entities use their parent's frame rather than interpolating their
  // own local placement; invalid EHandles (0xffffffff) are normalized to -1 /
  // no kEntityTransformHasMoveParent by CA-02a so unparented entities still lerp.
  const bool earlierHasValidParent =
      (earlier.flags & kEntityTransformHasMoveParent) != 0 || earlier.moveParent >= 0;
  const bool laterHasValidParent =
      (later.flags & kEntityTransformHasMoveParent) != 0 || later.moveParent >= 0;
  if (earlierHasValidParent || laterHasValidParent
      || earlier.moveParent != later.moveParent
      || earlier.parentAttachment != later.parentAttachment) {
    fillHold(out, earlier);
    out.reason = "parent";
    return out;
  }
  const bool earlierHasOrigin = (earlier.flags & kEntityTransformHasOrigin) != 0;
  const bool laterHasOrigin = (later.flags & kEntityTransformHasOrigin) != 0;
  if (earlierHasOrigin && laterHasOrigin && limits.tickIntervalSeconds > 0.0) {
    const double dx = static_cast<double>(later.origin[0]) - earlier.origin[0];
    const double dy = static_cast<double>(later.origin[1]) - earlier.origin[1];
    const double dz = static_cast<double>(later.origin[2]) - earlier.origin[2];
    const double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    const double seconds = static_cast<double>(span) * limits.tickIntervalSeconds;
    if (seconds > 0.0) {
      const double speed = distance / seconds;
      const double limit = series->playerClass ? limits.playerSpeedLimit : limits.otherSpeedLimit;
      if (speed > limit) {
        fillHold(out, earlier);
        out.reason = "speed";
        return out;
      }
    }
  }
  if (static_cast<std::uint32_t>(span) > limits.maxGapTicks) {
    fillHold(out, earlier);
    out.reason = "gap";
    return out;
  }
  if (death != nullptr
      && (!death->alive(entityIndex, generation, earlier.tick)
          || !death->alive(entityIndex, generation, later.tick))) {
    fillHold(out, earlier);
    out.reason = "dead";
    return out;
  }

  // The blend itself: linear position, quaternion angles, channels independent.
  out.valid = true;
  out.source = "lerp";
  out.reason = "ok";
  if (earlierHasOrigin && laterHasOrigin) {
    out.hasOrigin = true;
    const float t = static_cast<float>(out.frac);
    for (std::size_t channel = 0; channel < 3u; ++channel) {
      out.origin[channel] = earlier.origin[channel]
                          + (later.origin[channel] - earlier.origin[channel]) * t;
    }
  }
  const bool earlierHasAngles = (earlier.flags & kEntityTransformHasAngles) != 0;
  const bool laterHasAngles = (later.flags & kEntityTransformHasAngles) != 0;
  if (earlierHasAngles && laterHasAngles) {
    out.hasAngles = true;
    if (sameFloats(earlier.angles, later.angles)) {
      std::memcpy(out.angles, earlier.angles, sizeof(out.angles));
    } else {
      const Quaternion blend = quaternionSlerp(angleQuaternion(earlier.angles),
                                               angleQuaternion(later.angles),
                                               out.frac);
      quaternionAngles(blend, out.angles);
    }
  }
  if (!out.hasOrigin && !out.hasAngles) {
    out.source = "hold";
    out.reason = "no-channels";
  }
  return out;
}

// formatEntityInterpTrace lives in src/anim_trace.cpp (G-8 trace destination).

}  // namespace tf2::native
