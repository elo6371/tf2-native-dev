#include "scene_taunt.h"

#include "LzmaDec.h"
#include "asset_root.h"
#include "vpk_archive.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

namespace tf2::native {
namespace {

constexpr std::uint32_t kMaxBvcdBytes = 2u * 1024u * 1024u;

void* lzmaAlloc(ISzAllocPtr, size_t size) {
  return std::malloc(size);
}

void lzmaFree(ISzAllocPtr, void* ptr) {
  std::free(ptr);
}

std::uint32_t readU32(const std::uint8_t* p) {
  std::uint32_t v = 0;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

std::uint16_t readU16(const std::uint8_t* p) {
  std::uint16_t v = 0;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

std::uint32_t ieeeCrc32(std::string_view data) {
  static const std::array<std::uint32_t, 256> table = []() {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256u; ++i) {
      std::uint32_t c = i;
      for (int k = 0; k < 8; ++k) {
        c = (c & 1u) ? (0xEDB88320u ^ (c >> 1u)) : (c >> 1u);
      }
      t[i] = c;
    }
    return t;
  }();
  std::uint32_t crc = 0xFFFFFFFFu;
  for (unsigned char ch : data) {
    crc = table[(crc ^ ch) & 0xFFu] ^ (crc >> 8u);
  }
  return crc ^ 0xFFFFFFFFu;
}

std::string normalizeSceneKey(std::string_view vcdPath) {
  std::string out;
  out.reserve(vcdPath.size());
  for (char ch : vcdPath) {
    if (ch == '/') {
      out.push_back('\\');
    } else {
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
  }
  return out;
}

std::vector<std::uint8_t> readAssetBytes(const AssetRoot& root, const std::string& path) {
  std::vector<std::filesystem::path> holders;
  const VpkArchiveSet& archives = root.archives();
  archives.collectContaining(path, holders);
  for (const auto& archivePath : holders) {
    const VpkArchive* archive = archives.find(archivePath);
    if (archive == nullptr) continue;
    std::string error;
    auto bytes = archive->read(path, &error);
    if (!bytes.empty()) return bytes;
  }
  std::error_code fileError;
  const auto loose = root.resolve(path);
  if (std::filesystem::is_regular_file(loose, fileError) && !fileError) {
    std::ifstream stream(loose, std::ios::binary);
    if (stream) {
      return std::vector<std::uint8_t>(
          std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    }
  }
  return {};
}

class BvcdReader {
public:
  explicit BvcdReader(const std::vector<std::uint8_t>& buf) : buf_(buf) {}

  bool ok(std::size_t n) const { return pos_ <= buf_.size() && n <= buf_.size() - pos_; }
  bool u8(std::uint8_t& v) {
    if (!ok(1)) return false;
    v = buf_[pos_++];
    return true;
  }
  bool u16(std::uint16_t& v) {
    if (!ok(2)) return false;
    v = readU16(buf_.data() + pos_);
    pos_ += 2;
    return true;
  }
  bool f32(float& v) {
    if (!ok(4)) return false;
    std::memcpy(&v, buf_.data() + pos_, 4);
    pos_ += 4;
    return true;
  }
  bool skip(std::size_t n) {
    if (!ok(n)) return false;
    pos_ += n;
    return true;
  }
  bool skipRamp() {
    std::uint8_t cnt = 0;
    if (!u8(cnt)) return false;
    return skip(static_cast<std::size_t>(cnt) * 5u);
  }
  std::size_t pos() const { return pos_; }
  void setPos(std::size_t p) { pos_ = p; }

private:
  const std::vector<std::uint8_t>& buf_;
  std::size_t pos_ = 0;
};

} // namespace

void SceneTauntResolver::reset(const AssetRoot* root) {
  root_ = root;
  loadAttempted_ = false;
  loaded_ = false;
  std::vector<std::uint8_t>().swap(imageBytes_);
  numStrings_ = 0;
  std::vector<ImageEntry>().swap(entries_);
  cache_.clear();
}

bool SceneTauntResolver::ensureLoaded() {
  if (loaded_) return true;
  if (loadAttempted_) return false;
  loadAttempted_ = true;
  if (!root_ || !root_->valid()) return false;

  std::vector<std::uint8_t> raw = readAssetBytes(*root_, "scenes/scenes.image");
  if (raw.size() < 20u || std::memcmp(raw.data(), "VSIF", 4) != 0) return false;
  const std::uint32_t version = readU32(raw.data() + 4u);
  const std::uint32_t numScenes = readU32(raw.data() + 8u);
  const std::uint32_t numStrings = readU32(raw.data() + 12u);
  const std::uint32_t entryOffset = readU32(raw.data() + 16u);
  if (version != 2u || numScenes == 0u || numStrings == 0u) return false;
  const std::size_t strTabEnd = 20u + static_cast<std::size_t>(numStrings) * 4u;
  const std::size_t entriesEnd = static_cast<std::size_t>(entryOffset)
      + static_cast<std::size_t>(numScenes) * 16u;
  if (strTabEnd > raw.size() || entryOffset > raw.size() || entriesEnd > raw.size()) return false;

  entries_.reserve(numScenes);
  for (std::uint32_t i = 0; i < numScenes; ++i) {
    const std::uint8_t* p = raw.data() + entryOffset + static_cast<std::size_t>(i) * 16u;
    ImageEntry e;
    e.crc = readU32(p);
    e.offset = readU32(p + 4u);
    e.length = readU32(p + 8u);
    e.summaryOffset = readU32(p + 12u);
    if (static_cast<std::size_t>(e.offset) + e.length <= raw.size()) {
      entries_.push_back(e);
    }
  }
  std::sort(entries_.begin(), entries_.end(),
      [](const ImageEntry& a, const ImageEntry& b) { return a.crc < b.crc; });
  numStrings_ = numStrings;
  imageBytes_ = std::move(raw);
  loaded_ = !entries_.empty();
  return loaded_;
}

std::string SceneTauntResolver::stringAt(std::uint16_t index) const {
  if (index >= numStrings_) return {};
  const std::uint32_t off = readU32(imageBytes_.data() + 20u + static_cast<std::size_t>(index) * 4u);
  if (off >= imageBytes_.size()) return {};
  const std::uint8_t* begin = imageBytes_.data() + off;
  const std::uint8_t* end = static_cast<const std::uint8_t*>(
      std::memchr(begin, '\0', imageBytes_.size() - off));
  if (!end) return {};
  return std::string(reinterpret_cast<const char*>(begin), static_cast<std::size_t>(end - begin));
}

bool SceneTauntResolver::decompressEntry(const ImageEntry& entry,
    std::vector<std::uint8_t>& out) const {
  if (entry.length == 0u
      || static_cast<std::size_t>(entry.offset) + entry.length > imageBytes_.size()) {
    return false;
  }
  const std::uint8_t* src = imageBytes_.data() + entry.offset;
  if (entry.length >= 17u && std::memcmp(src, "LZMA", 4) == 0) {
    const std::uint32_t actualSize = readU32(src + 4u);
    const std::uint32_t lzmaSize = readU32(src + 8u);
    if (actualSize == 0u || actualSize > kMaxBvcdBytes
        || lzmaSize > entry.length - 17u) {
      return false;
    }
    out.resize(actualSize);
    SizeT destLen = actualSize;
    SizeT srcLen = lzmaSize;
    ELzmaStatus status = LZMA_STATUS_NOT_SPECIFIED;
    ISzAlloc alloc{lzmaAlloc, lzmaFree};
    const SRes res = LzmaDecode(out.data(), &destLen, src + 17u, &srcLen,
        src + 12u, LZMA_PROPS_SIZE, LZMA_FINISH_ANY, &status, &alloc);
    return res == SZ_OK && destLen == actualSize;
  }
  out.assign(src, src + entry.length);
  return true;
}

bool SceneTauntResolver::parseBvcdSequence(const std::vector<std::uint8_t>& bvcd,
    SceneTauntSequence& out) const {
  if (bvcd.size() < 11u || std::memcmp(bvcd.data(), "bvcd", 4) != 0 || bvcd[4] != 4u) {
    return false;
  }
  BvcdReader r(bvcd);
  r.setPos(9u);

  const auto readEvent = [&]() -> bool {
    std::uint8_t etype = 0;
    std::uint16_t nameIdx = 0, p1Idx = 0, p2Idx = 0, p3Idx = 0;
    float t0 = 0.0f, t1 = 0.0f, dist = 0.0f;
    std::uint8_t flags = 0;
    if (!r.u8(etype) || !r.u16(nameIdx) || !r.f32(t0) || !r.f32(t1)
        || !r.u16(p1Idx) || !r.u16(p2Idx) || !r.u16(p3Idx)
        || !r.skipRamp() || !r.u8(flags) || !r.f32(dist)) {
      return false;
    }
    // bvcd v4 event tag/flex counts verified against tf2_misc scenes.image:
    // relTags(3B), flexTiming(3B), playback(3B), shifted(3B), abs0(3B), flexTracks.
    for (int i = 0; i < 5; ++i) {
      std::uint8_t cnt = 0;
      if (!r.u8(cnt) || !r.skip(static_cast<std::size_t>(cnt) * 3u)) return false;
    }
    std::uint8_t nflex = 0;
    if (!r.u8(nflex)) return false;
    if (etype == 10u) {
      for (std::uint8_t f = 0; f < nflex; ++f) {
        std::uint16_t trackName = 0;
        std::uint8_t trackFlags = 0;
        float rmin = 0.0f, rmax = 0.0f;
        if (!r.u16(trackName) || !r.u8(trackFlags) || !r.f32(rmin) || !r.f32(rmax)
            || !r.skipRamp()) {
          return false;
        }
        if ((trackFlags & 0x01u) != 0u && !r.skipRamp()) return false;
      }
    } else if (nflex > 0u) {
      for (std::uint8_t f = 0; f < nflex; ++f) {
        std::uint16_t trackName = 0;
        std::uint8_t trackFlags = 0;
        if (!r.u16(trackName) || !r.u8(trackFlags) || !r.skipRamp()) return false;
        if ((trackFlags & 0x01u) != 0u && !r.skipRamp()) return false;
      }
    }
    if (etype == 5u) {
      // SPEAK: closecaption type (u8) + token (u16) + flags (u8).
      if (!r.skip(4u)) return false;
    }
    if (etype == 7u && !out.valid) {
      // CChoreoEvent::SEQUENCE: param1 is the exact player MDL sequence label.
      std::string seqLabel = stringAt(p1Idx);
      if (!seqLabel.empty()) {
        out.valid = true;
        out.sequenceLabel = std::move(seqLabel);
        out.startTime = t0;
        out.endTime = t1;
      }
    }
    return true;
  };

  std::uint8_t numSceneEvents = 0;
  if (!r.u8(numSceneEvents)) return false;
  for (std::uint8_t i = 0; i < numSceneEvents; ++i) {
    if (!readEvent()) return out.valid;
  }
  std::uint8_t numActors = 0;
  if (!r.u8(numActors)) return out.valid;
  for (std::uint8_t a = 0; a < numActors; ++a) {
    std::uint16_t actorName = 0;
    std::uint8_t numChannels = 0;
    if (!r.u16(actorName) || !r.u8(numChannels)) return out.valid;
    for (std::uint8_t c = 0; c < numChannels; ++c) {
      std::uint16_t chName = 0;
      std::uint8_t numEvents = 0;
      if (!r.u16(chName) || !r.u8(numEvents)) return out.valid;
      for (std::uint8_t e = 0; e < numEvents; ++e) {
        if (!readEvent()) return out.valid;
        // Taunt body sequences always live in the first channel; stop early once found.
        if (out.valid) return true;
      }
      std::uint8_t chActive = 0;
      if (!r.u8(chActive)) return out.valid;
    }
    std::uint8_t actActive = 0;
    if (!r.u8(actActive)) return out.valid;
  }
  return out.valid;
}

SceneTauntSequence SceneTauntResolver::resolve(const std::string& vcdPath) {
  if (vcdPath.empty()) return {};
  const std::string key = normalizeSceneKey(vcdPath);
  const auto cached = cache_.find(key);
  if (cached != cache_.end()) return cached->second;

  SceneTauntSequence result;
  if (ensureLoaded()) {
    const std::uint32_t crc = ieeeCrc32(key);
    const auto it = std::lower_bound(entries_.begin(), entries_.end(), crc,
        [](const ImageEntry& e, std::uint32_t target) { return e.crc < target; });
    if (it != entries_.end() && it->crc == crc) {
      std::vector<std::uint8_t> bvcd;
      if (decompressEntry(*it, bvcd)) {
        parseBvcdSequence(bvcd, result);
      }
    }
  }
  cache_.emplace(key, result);
  return result;
}

std::string fallbackTauntSequenceForWeapon(std::string_view modelPath,
    std::string_view weaponClassName, std::int64_t itemDefIndex) {
  if (weaponClassName.empty()) return {};
  const bool isScout = modelPath.find("scout.mdl") != std::string_view::npos;
  const bool isSoldier = modelPath.find("soldier.mdl") != std::string_view::npos;
  const bool isPyro = modelPath.find("pyro.mdl") != std::string_view::npos;
  const bool isDemo = modelPath.find("demo.mdl") != std::string_view::npos;
  const bool isHeavy = modelPath.find("heavy.mdl") != std::string_view::npos;
  const bool isEng = modelPath.find("engineer.mdl") != std::string_view::npos;
  const bool isMedic = modelPath.find("medic.mdl") != std::string_view::npos;
  const bool isSniper = modelPath.find("sniper.mdl") != std::string_view::npos;
  const bool isSpy = modelPath.find("spy.mdl") != std::string_view::npos;

  // Special weapon-specific taunts (verified against TF2 CSceneEntity VCD mappings).
  if (isSoldier && (itemDefIndex == 128 || itemDefIndex == 775)) return "taunt05";
  if (isMedic && itemDefIndex == 304) return "taunt03";
  if (isMedic && itemDefIndex == 413) return "taunt01";
  if (isMedic && itemDefIndex == 37) return "taunt08";
  if (isSniper && weaponClassName == "CTFCompoundBow") return "taunt04";
  if (isHeavy && weaponClassName == "CTFLunchBox") return "taunt04";
  if (isHeavy && itemDefIndex == 43) return "taunt05";
  if (isPyro && itemDefIndex == 740) return "taunt_scorch_shot";
  if (isPyro && itemDefIndex == 739) return "taunt_lollichop";
  if (isEng && weaponClassName == "CTFRobotArm") return "taunt09";
  if (isDemo && weaponClassName == "CTFCannon") return "taunt02";
  if (isDemo && weaponClassName == "CTFPipebombLauncher") return "taunt01";

  // Standard slot-based taunts (primary -> taunt01, secondary -> taunt02, melee -> taunt03).
  if (weaponClassName == "CTFScatterGun" || weaponClassName == "CTFRocketLauncher"
      || weaponClassName == "CTFFlameThrower" || weaponClassName == "CTFGrenadeLauncher"
      || weaponClassName == "CTFCannon" || weaponClassName == "CTFMinigun"
      || weaponClassName == "CTFShotgun_Soldier" || weaponClassName == "CTFCrossbow"
      || weaponClassName == "CTFSyringeGun" || weaponClassName == "CTFSniperRifle"
      || weaponClassName == "CTFSniperRifleClassic" || weaponClassName == "CTFSniperRifleDecap"
      || weaponClassName == "CTFRevolver" || (isEng && weaponClassName == "CTFShotgun")) {
    return "taunt01";
  }
  if (weaponClassName == "CTFPistol_Scout" || weaponClassName == "CTFPistol"
      || weaponClassName == "CTFShotgun_Pyro" || weaponClassName == "CTFFlareGun"
      || weaponClassName == "CTFPipebombLauncher" || weaponClassName == "CTFShotgun_HWG"
      || weaponClassName == "CWeaponMedigun" || weaponClassName == "CTFSMG"
      || weaponClassName == "CTFChargedSMG" || weaponClassName == "CTFJar") {
    return isSpy ? "taunt01" : "taunt02";
  }
  if (weaponClassName == "CTFBat" || weaponClassName == "CTFBat_Wood"
      || weaponClassName == "CTFBat_Fish" || weaponClassName == "CTFShovel"
      || weaponClassName == "CTFFireAxe" || weaponClassName == "CTFBottle"
      || weaponClassName == "CTFSword" || weaponClassName == "CTFFists"
      || weaponClassName == "CTFWrench" || weaponClassName == "CTFBonesaw"
      || weaponClassName == "CTFClub" || weaponClassName == "CTFKnife") {
    return "taunt03";
  }
  if (isScout || isSoldier || isPyro || isDemo || isHeavy || isEng || isMedic || isSniper || isSpy) {
    return "taunt01";
  }
  return {};
}

} // namespace tf2::native
