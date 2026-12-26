#include "main_internal.h"

#include "asset_lookup.h"
#include "asset_root.h"
#include "vpk_archive.h"

#include <algorithm>
#include <cwctype>
#include <mutex>
#include <unordered_map>

namespace tf2::native::main_internal {

namespace {

struct CachedMountedVpk {
  std::uintmax_t fileSize = 0;
  std::filesystem::file_time_type mtime{};
  std::shared_ptr<const VpkArchive> archive;
};

std::wstring vpkCacheKey(const std::filesystem::path& path) {
  std::wstring key = path.lexically_normal().wstring();
  for (wchar_t& ch : key) {
    if (ch == L'/') ch = L'\\';
    else ch = static_cast<wchar_t>(std::towlower(ch));
  }
  return key;
}

std::shared_ptr<const VpkArchive> getOrOpenSharedVpk(
    const std::filesystem::path& path, std::string* error, bool& cacheHit) {
  cacheHit = false;
  std::error_code ec;
  const auto sz = std::filesystem::file_size(path, ec);
  if (ec) {
    auto archive = std::make_shared<VpkArchive>();
    if (!archive->open(path, error)) return {};
    return archive;
  }
  const auto mt = std::filesystem::last_write_time(path, ec);
  const std::wstring key = vpkCacheKey(path);
  static std::mutex s_vpkCacheMutex;
  static std::unordered_map<std::wstring, CachedMountedVpk> s_vpkCache;
  if (!ec) {
    std::lock_guard<std::mutex> lock(s_vpkCacheMutex);
    const auto it = s_vpkCache.find(key);
    if (it != s_vpkCache.end() && it->second.archive
        && it->second.fileSize == sz && it->second.mtime == mt) {
      cacheHit = true;
      return it->second.archive;
    }
  }
  auto archive = std::make_shared<VpkArchive>();
  if (!archive->open(path, error)) return {};
  if (!ec) {
    std::lock_guard<std::mutex> lock(s_vpkCacheMutex);
    s_vpkCache[key] = CachedMountedVpk{sz, mt, archive};
  }
  return archive;
}

}  // namespace

std::vector<std::shared_ptr<const VpkArchive>> mountReplayArchives(
    AssetRoot& assets, AssetStoreChain& chain, std::size_t& refusedCount) {
  std::vector<std::shared_ptr<const VpkArchive>> soundArchives;
  std::size_t reused = 0;
  chain.setLookupOrder(AssetLookupOrder::MapPakfileCustomDownloadVpk);
  const auto mount = [&](const std::filesystem::path& path,
      std::string* error) -> std::shared_ptr<const VpkArchive> {
    if (assets.vpkArchives) {
      if (auto existing = assets.vpkArchives->findShared(path)) {
        ++reused;
        return existing;
      }
    }
    bool sharedHit = false;
    auto archive = getOrOpenSharedVpk(path, error, sharedHit);
    if (sharedHit) ++reused;
    return archive;
  };

  // T4.3: tf/custom/* (loose folders + .vpk packs) and tf/download/* precede official VPKs.
  if (!assets.tfDirectory.empty()) {
    std::error_code ec;
    const auto customDir = assets.tfDirectory / L"custom";
    if (std::filesystem::is_directory(customDir, ec) && !ec) {
      std::vector<std::filesystem::path> customSubdirs;
      std::vector<std::filesystem::path> customVpks;
      for (const auto& entry : std::filesystem::directory_iterator(
          customDir, std::filesystem::directory_options::skip_permission_denied, ec)) {
        if (ec) break;
        std::error_code itemEc;
        if (entry.is_directory(itemEc) && !itemEc) {
          customSubdirs.push_back(entry.path());
          for (const auto& inner : std::filesystem::directory_iterator(
              entry.path(), std::filesystem::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            std::error_code fEc;
            if (!inner.is_regular_file(fEc) || fEc) continue;
            const auto name = inner.path().filename().string();
            if (name.size() >= 8 && name.compare(name.size() - 8, 8, "_dir.vpk") == 0) {
              customVpks.push_back(inner.path());
            }
          }
        } else if (entry.is_regular_file(itemEc) && !itemEc) {
          const auto ext = entry.path().extension().string();
          if (ext == ".vpk" || ext == ".VPK") customVpks.push_back(entry.path());
        }
      }
      std::sort(customSubdirs.begin(), customSubdirs.end());
      std::sort(customVpks.begin(), customVpks.end());
      for (const auto& vpkPath : customVpks) {
        if (auto archive = mount(vpkPath, nullptr)) {
          chain.addCustomArchive(archive, vpkPath);
          soundArchives.push_back(std::move(archive));
        }
      }
      for (const auto& sub : customSubdirs) {
        chain.addCustomOrDownloadRoot(sub);
      }
    }
    const auto downloadDir = assets.tfDirectory / L"download";
    if (std::filesystem::is_directory(downloadDir, ec) && !ec) {
      chain.addCustomOrDownloadRoot(downloadDir);
    }
  }

  for (const auto* name : {L"pak01_dir.vpk", L"tf2_misc_dir.vpk", L"tf2_textures_dir.vpk",
      L"tf2_sound_misc_dir.vpk", L"tf2_sound_vo_english_dir.vpk"}) {
    const auto path = assets.tfDirectory / name;
    std::string error;
    if (auto archive = mount(path, &error)) {
      chain.addArchive(archive, path);
      soundArchives.push_back(std::move(archive));
      continue;
    }

    std::error_code presentError;
    if (!std::filesystem::is_regular_file(path, presentError) || presentError) continue;
    ++refusedCount;
    const std::string filename = path.filename().string();
    if (error.empty()) error = "open failed without a reason";
    const char* attribution = "open_failed";
    if (error == "unsupported VPK header") attribution = "unsupported";
    else if (error.rfind("truncated", 0) == 0) attribution = "truncated";
    else if (error == "cannot read VPK directory file") attribution = "unreadable";
    traceFmt("vpk: refused file=%s reason=%s", filename.c_str(), error.c_str());
    traceFmt("vpk: refused attribution=%s file=%s", attribution, filename.c_str());
  }
  traceFmt("vpk: archives opened=%zu refused=%zu", soundArchives.size(), refusedCount);
  const auto baseSoundPath = assets.tfDirectory.parent_path() / L"hl2" / L"hl2_sound_misc_dir.vpk";
  auto baseSound = mount(baseSoundPath, nullptr);
  traceFmt("audio: base archive mounted=%d name=hl2_sound_misc_dir.vpk", baseSound ? 1 : 0);
  if (baseSound) soundArchives.push_back(std::move(baseSound));
  assets.mountedArchives = soundArchives;
  traceFmt("vpk: mount reused=%zu opened=%zu", reused, soundArchives.size() - reused);
  return soundArchives;
}

}  // namespace tf2::native::main_internal
