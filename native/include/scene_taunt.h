#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tf2::native {

struct AssetRoot;

struct SceneTauntSequence {
  bool valid = false;
  std::string sequenceLabel;
  float startTime = 0.0f;
  float endTime = 0.0f;
};

// Lazily loads scenes/scenes.image (VSIF v2) on the first taunt lookup and
// extracts the exact CChoreoEvent::SEQUENCE clip name referenced by a
// CSceneEntity .vcd path (zero memory overhead when no player taunts).
class SceneTauntResolver {
public:
  void reset(const AssetRoot* root);
  SceneTauntSequence resolve(const std::string& vcdPath);

private:
  struct ImageEntry {
    std::uint32_t crc = 0;
    std::uint32_t offset = 0;
    std::uint32_t length = 0;
    std::uint32_t summaryOffset = 0;
  };

  bool ensureLoaded();
  std::string stringAt(std::uint16_t index) const;
  bool decompressEntry(const ImageEntry& entry, std::vector<std::uint8_t>& out) const;
  bool parseBvcdSequence(const std::vector<std::uint8_t>& bvcd, SceneTauntSequence& out) const;

  const AssetRoot* root_ = nullptr;
  bool loadAttempted_ = false;
  bool loaded_ = false;
  std::vector<std::uint8_t> imageBytes_;
  std::uint32_t numStrings_ = 0;
  std::vector<ImageEntry> entries_;
  std::unordered_map<std::string, SceneTauntSequence> cache_;
};

// Clean fallback when a demo lacks a matching active CSceneEntity (e.g., joined
// mid-taunt or audio-only scene). Returns empty string if no weapon mapping fits.
std::string fallbackTauntSequenceForWeapon(std::string_view modelPath,
    std::string_view weaponClassName, std::int64_t itemDefIndex);

} // namespace tf2::native
