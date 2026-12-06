#include "main_entity_snapshot.h"

#include "main_internal.h"

namespace tf2::native::main_internal {

std::vector<std::uint8_t> interpolateSceneEntities(EntitySnapshotReplay& snapshot,
    const DemoNetworkSummary& summary, const EntityInterpIndex& index,
    const EntityInterpLimits& limits, double playbackTick, std::int32_t serverTick) {
  const auto sample = mapPlaybackTickToServerTick(
      summary.packetServerTicks, summary.packetServerTickKnown, playbackTick);
  const double interpTick = sample.known ? sample.tick : static_cast<double>(serverTick);
  const auto& states = snapshot.states();
  std::vector<std::uint8_t> interpolatedOrigin(states.size());
  for (std::size_t slot = 0; slot < states.size(); ++slot) {
    if (states[slot].classId < 0) continue;
    const auto bracket = entityInterpBracketAt(summary.entityTransformSamples, index,
        static_cast<std::uint16_t>(slot), interpTick, limits);
    if (limits.trace) traceFmt("%s", formatEntityInterpBracketTrace(bracket).c_str());
    if (!bracket.valid || (!bracket.hasOrigin && !bracket.hasAngles)) continue;
    const auto pose = evaluateSinglePointInterp(
        bracket.prev, bracket.curr, static_cast<float>(bracket.frac), true, false);
    snapshot.applyPose(slot, pose.origin, bracket.hasOrigin, pose.angles, bracket.hasAngles);
    interpolatedOrigin[slot] = bracket.hasOrigin ? 1u : 0u;
  }
  return interpolatedOrigin;
}

}  // namespace tf2::native::main_internal
