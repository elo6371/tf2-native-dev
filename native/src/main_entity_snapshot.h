#pragma once

#include "entity_interp_view.h"
#include "entity_snapshot_replay.h"

namespace tf2::native::main_internal {

std::vector<std::uint8_t> interpolateSceneEntities(EntitySnapshotReplay& snapshot,
    const DemoNetworkSummary& summary, const EntityInterpIndex& index,
    const EntityInterpLimits& limits, double playbackTick, std::int32_t serverTick);

}  // namespace tf2::native::main_internal
