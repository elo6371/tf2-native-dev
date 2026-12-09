#include "playback_hud.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

namespace tf2::native {
namespace {

const EntityPropertyValue* findNamed(const EntityState& state, const char* key) {
  const std::string token = key;
  const EntityPropertyValue* exact = nullptr;
  const EntityPropertyValue* dotted = nullptr;
  for (const auto& entry : state.properties) {
    if (entry.first == token) {
      exact = &entry.second;
    } else if (entry.first.size() > token.size()
        && entry.first[entry.first.size() - token.size() - 1] == '.'
        && entry.first.compare(entry.first.size() - token.size(), token.size(), token) == 0) {
      dotted = &entry.second;
    }
  }
  return exact ? exact : dotted;
}

bool readIntProperty(const EntityState& state, const char* key, std::int32_t& out) {
  const EntityPropertyValue* value = findNamed(state, key);
  if (!value || value->type != SendPropType::Int) return false;
  if (value->intValue < static_cast<std::int64_t>(std::numeric_limits<std::int32_t>::min())
      || value->intValue > static_cast<std::int64_t>(std::numeric_limits<std::int32_t>::max())) return false;
  out = static_cast<std::int32_t>(value->intValue);
  return true;
}

} // namespace

PlaybackHudState readPlaybackHud(const std::vector<EntityState>& states, std::int32_t viewEntity) {
  PlaybackHudState hud;
  if (viewEntity < 0 || static_cast<std::size_t>(viewEntity) >= states.size()) return hud;
  const EntityState& state = states[static_cast<std::size_t>(viewEntity)];
  hud.healthKnown = readIntProperty(state, "m_iHealth", hud.health);
  hud.teamKnown = readIntProperty(state, "m_iTeamNum", hud.team);
  hud.classKnown = readIntProperty(state, "m_iClass", hud.playerClass);
  std::int32_t activeWeapon = -1;
  if (readIntProperty(state, "m_hActiveWeapon", activeWeapon)) {
    constexpr std::uint32_t kEntityHandleIndexMask = 0x7ffu;
    const auto weaponIndex = static_cast<std::uint32_t>(activeWeapon) & kEntityHandleIndexMask;
    if (activeWeapon >= 0 && weaponIndex > 0u && weaponIndex < kEntityHandleIndexMask
        && weaponIndex < states.size() && states[weaponIndex].classId >= 0) {
      const auto& weapon = states[weaponIndex];
      hud.clipKnown = readIntProperty(weapon, "m_iClip1", hud.clip) && hud.clip >= 0;
      std::int32_t ammoType = -1;
      if (readIntProperty(weapon, "m_iPrimaryAmmoType", ammoType) && ammoType > 0 && ammoType < 256) {
        const auto* ammo = findNamed(state, "m_iAmmo");
        if (ammo && static_cast<std::size_t>(ammoType) < ammo->arrayElements.size()) {
          const auto& count = ammo->arrayElements[static_cast<std::size_t>(ammoType)];
          if (count.type == SendPropType::Int && count.intValue >= 0 && count.intValue <= INT32_MAX) {
            hud.reserveAmmoKnown = true;
            hud.reserveAmmo = static_cast<std::int32_t>(count.intValue);
          }
        } else {
          const std::string digits = std::to_string(ammoType);
          const std::string element = "m_iAmmo." + std::string(3u - digits.size(), '0') + digits;
          hud.reserveAmmoKnown = readIntProperty(state, element.c_str(), hud.reserveAmmo)
            && hud.reserveAmmo >= 0;
        }
      }
    }
  } else {
    hud.clipKnown = readIntProperty(state, "m_iClip1", hud.clip) && hud.clip >= 0;
  }
  if (const EntityPropertyValue* charge = findNamed(state, "m_flChargeLevel")) {
    if (charge->type == SendPropType::Float && std::isfinite(charge->x)) {
      hud.uberKnown = true;
      hud.uberCharge = charge->x;
    }
  }
  return hud;
}

PlaybackRoundClock readPlaybackRoundClock(const std::vector<EntityState>& states,
    const DemoNetworkSummary& summary, std::int32_t serverTick, double tickRate) {
  std::int32_t timerClass = -1;
  std::int32_t objectiveClass = -1;
  for (const auto& schema : summary.serverClassSchemas) {
    if (schema.name == "CTeamRoundTimer") timerClass = schema.id;
    if (schema.name == "CTFObjectiveResource" || schema.name == "CTeamObjectiveResource") {
      objectiveClass = schema.id;
    }
  }
  if (timerClass < 0) return {};
  const EntityState* selected = nullptr;
  if (objectiveClass >= 0) {
    for (const auto& state : states) {
      if (state.classId != objectiveClass) continue;
      std::int32_t index = 0;
      if (!readIntProperty(state, "m_iTimerToShowInHUD", index)) continue;
      if (index <= 0 || static_cast<std::size_t>(index) >= states.size()
          || states[index].classId != timerClass) return {};
      selected = &states[index];
      break;
    }
  }
  const auto flag = [](const EntityState& state, const char* name) {
    std::int32_t value = 0;
    return readIntProperty(state, name, value) && value != 0;
  };
  if (!selected) {
    for (const auto& state : states) {
      if (state.classId != timerClass || flag(state, "m_bIsDisabled")
          || !flag(state, "m_bShowInHUD")) continue;
      if (selected) return {};
      selected = &state;
    }
  }
  if (!selected || flag(*selected, "m_bIsDisabled")) return {};
  const bool paused = flag(*selected, "m_bTimerPaused");
  const bool captureWatch = flag(*selected, "m_bStopWatchTimer")
    && flag(*selected, "m_bInCaptureWatchState");
  const auto* value = findNamed(*selected, captureWatch ? "m_flTotalTime"
    : paused ? "m_flTimeRemaining" : "m_flTimerEndTime");
  if (!value || value->type != SendPropType::Float || !std::isfinite(value->x)) return {};
  double seconds = value->x;
  if (!paused && !captureWatch) {
    if (serverTick < 0 || !(tickRate > 0.0) || !std::isfinite(tickRate)) return {};
    seconds -= static_cast<double>(serverTick) / tickRate;
  }
  return {true, paused, (std::max)(0.0, seconds)};
}

} // namespace tf2::native
