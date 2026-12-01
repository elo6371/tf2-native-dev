#include "entity_interp_view.h"

#include "entity_interp_quat.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <utility>

namespace tf2::native {

namespace {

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
    // One shared arithmetic (native/include/entity_interp_quat.h): the bit-equal
    // shortcut and the quaternion slerp live there, so entity_interp.h's
    // single-point core and this view cannot round the same pair differently.
    interp_quat::slerpAnglesDeg(earlier.angles, later.angles, out.frac, out.angles);
  }
  if (!out.hasOrigin && !out.hasAngles) {
    out.source = "hold";
    out.reason = "no-channels";
  }
  return out;
}

// formatEntityInterpTrace lives in src/anim_trace.cpp (G-8 trace destination).

}  // namespace tf2::native
