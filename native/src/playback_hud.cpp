#include "playback_hud.h"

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

} // namespace tf2::native
