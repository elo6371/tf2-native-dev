#pragma once

#include "animation_sequence_match.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace tf2::native {

struct PlayerAirSequences {
  int takeoff = -1;
  int airborne = -1;
  int landing = -1;
};

template<class LabelAt, class FrameCountAt>
PlayerAirSequences choosePlayerAirSequences(std::size_t count, std::string family,
    const LabelAt& labelAt, const FrameCountAt& frameCountAt) {
  using sequence_label_detail::asciiLowerCopy;
  std::transform(family.begin(), family.end(), family.begin(), asciiLowerCopy);
  const auto select = [&](std::string_view pose) {
    const std::string prefix = std::string(pose) + "_";
    const std::string name = prefix + family;
    int fallback = -1;
    for (std::size_t i = 0; i < count; ++i) {
      std::string label(labelAt(i));
      std::transform(label.begin(), label.end(), label.begin(), asciiLowerCopy);
      if (label.compare(0, prefix.size(), prefix) != 0 || frameCountAt(i) < 2) continue;
      if (label == name) return static_cast<int>(i);
      if (fallback < 0 || label == prefix + "primary") fallback = static_cast<int>(i);
    }
    return fallback;
  };
  const auto find = [&](std::string_view primary, std::string_view alternate) {
    const int sequence = select(primary);
    return sequence >= 0 ? sequence : select(alternate);
  };
  PlayerAirSequences result;
  result.takeoff = find("jump_start", "jumpstart");
  if (result.takeoff < 0) result.takeoff = select("a_jumpstart");
  result.airborne = find("jump_float", "jumpfloat");
  if (result.airborne < 0) result.airborne = select("airwalk");
  result.landing = find("jump_land", "jumpland");
  return result;
}

enum class PlayerAirPhase { Unknown, Ground, Takeoff, Airborne, Landing };

struct PlayerAirAnimation {
  PlayerAirPhase phase = PlayerAirPhase::Unknown;
  std::int32_t observedTick = -1;
  std::int32_t phaseTick = -1;

  PlayerAirPhase update(std::int32_t tick, bool known, bool grounded, bool reset, float tickRate) {
    if (!known) {
      *this = {};
      return phase;
    }
    if (reset || observedTick < 0 || tick < observedTick
        || static_cast<float>(tick - observedTick) > tickRate * 0.25f) {
      phase = grounded ? PlayerAirPhase::Ground : PlayerAirPhase::Airborne;
      phaseTick = tick;
    } else if (tick > observedTick) {
      const float elapsed = static_cast<float>(tick - phaseTick);
      if (grounded) {
        if (phase == PlayerAirPhase::Takeoff || phase == PlayerAirPhase::Airborne) {
          phase = PlayerAirPhase::Landing;
          phaseTick = tick;
        } else if (phase == PlayerAirPhase::Landing && elapsed >= tickRate * 0.25f) {
          phase = PlayerAirPhase::Ground;
        }
      } else if (phase == PlayerAirPhase::Ground || phase == PlayerAirPhase::Landing) {
        phase = PlayerAirPhase::Takeoff;
        phaseTick = tick;
      } else if (phase == PlayerAirPhase::Takeoff && elapsed >= tickRate * 0.2f) {
        phase = PlayerAirPhase::Airborne;
        phaseTick = tick;
      }
    }
    observedTick = tick;
    return phase;
  }
};

}  // namespace tf2::native
