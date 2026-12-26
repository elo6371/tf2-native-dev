#include "vpk_archive.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <limits>
#include <string_view>

namespace tf2::native {

struct VpkArchive::CachedVolume {
  HANDLE handle = INVALID_HANDLE_VALUE;
  std::uint64_t fileSize = 0;
  std::mutex ioMutex;

  ~CachedVolume() {
    if (handle != INVALID_HANDLE_VALUE) {
      CloseHandle(handle);
      handle = INVALID_HANDLE_VALUE;
    }
  }
};

VpkArchive::~VpkArchive() = default;

namespace {
constexpr std::uint32_t kSignature = 0x55aa1234;
constexpr std::uint16_t kDirectoryArchive = 0x7fff;

std::string normalize(std::string value) {
  std::replace(value.begin(), value.end(), '\\', '/');
  while (!value.empty() && value.front() == '/') value.erase(value.begin());
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

bool validPath(const std::string& path) {
  if (path.empty() || path.find('\0') != std::string::npos) return false;
  std::size_t start = 0;
  while (start <= path.size()) {
    const auto end = path.find('/', start);
    const auto part = path.substr(start, end == std::string::npos ? end : end - start);
    if (part.empty() || part == "." || part == "..") return false;
    if (end == std::string::npos) break;
    start = end + 1;
  }
  return true;
}

template <typename T>
bool readValue(const std::vector<std::uint8_t>& bytes, std::size_t offset, T& value) {
  // Subtraction rather than addition: `offset + sizeof(T)` wraps for an offset
  // near SIZE_MAX, and a wrapped bound passes the comparison it was written to
  // fail. This is the only guard between a directory-tree field and a read.
  if (offset > bytes.size() || sizeof(T) > bytes.size() - offset) return false;
  value = 0;
  for (std::size_t i = 0; i < sizeof(T); ++i) {
    value |= static_cast<T>(bytes[offset + i]) << (i * 8);
  }
  return true;
}

bool readFile(const std::filesystem::path& path, std::vector<std::uint8_t>& bytes) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  if (!file) return false;
  const auto size = file.tellg();
  if (size < 0) return false;
  bytes.resize(static_cast<std::size_t>(size));
  file.seekg(0);
  return bytes.empty() || static_cast<bool>(file.read(
    reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())));
}
}

bool VpkArchive::open(const std::filesystem::path& directoryFile, std::string* error) {
  entries_.clear();
  pathPool_.clear();
  preloadPool_.clear();
  directoryFile_.clear();
  volumeFiles_.clear();
  {
    std::lock_guard<std::mutex> lock(volumeHandleMutex_);
    volumeHandles_.clear();
  }
  const auto resetOnFailure = [&]() {
    std::vector<Entry>{}.swap(entries_);
    std::string{}.swap(pathPool_);
    std::vector<std::uint8_t>{}.swap(preloadPool_);
    return false;
  };
  std::vector<std::uint8_t> bytes;
  if (!readFile(directoryFile, bytes)) {
    if (error) *error = "cannot read VPK directory file";
    return false;
  }
  std::uint32_t signature = 0;
  std::uint32_t version = 0;
  std::uint32_t treeSize = 0;
  // Four distinct header outcomes, because they ask for four different fixes and
  // the old single reason covered all of them:
  //   empty file        -> the path is wrong or a fixture was never written
  //   truncated header  -> fewer than 12 bytes, cannot even hold a v1 header
  //   unsupported       -> present and long enough, but not a VPK we read
  //   empty tree        -> a valid header that declares no entries at all
  if (bytes.empty()) {
    if (error) *error = "empty VPK file";
    return false;
  }
  if (!readValue(bytes, 0, signature) || !readValue(bytes, 4, version)) {
    if (error) *error = "truncated VPK header";
    return false;
  }
  if (signature != kSignature || (version != 1 && version != 2)) {
    if (error) *error = "unsupported VPK header";
    return false;
  }
  const std::size_t headerSize = version == 2 ? 28u : 12u;
  if (headerSize > bytes.size() || !readValue(bytes, 8, treeSize)) {
    if (error) *error = "truncated VPK header";
    return false;
  }
  if (treeSize == 0) {
    if (error) *error = "empty VPK directory tree";
    return false;
  }
  if (headerSize + static_cast<std::size_t>(treeSize) > bytes.size()) {
    if (error) *error = "truncated VPK directory tree";
    return false;
  }
  const auto treeEnd = headerSize + static_cast<std::size_t>(treeSize);
  std::size_t cursor = headerSize;
  pathPool_.reserve(static_cast<std::size_t>(treeSize));
  entries_.reserve(static_cast<std::size_t>(treeSize) / 48u + 64u);
  const auto readString = [&](std::string& out) {
    const auto start = cursor;
    while (cursor < treeEnd && bytes[cursor] != 0) ++cursor;
    if (cursor >= treeEnd) return false;
    out.assign(reinterpret_cast<const char*>(bytes.data() + start), cursor - start);
    ++cursor;
    return true;
  };
  bool sawExtensionTerminator = false;
  decltype(volumeFiles_) volumeFiles;
  const auto parent = directoryFile.parent_path();
  auto baseName = directoryFile.filename().wstring();
  constexpr std::wstring_view directorySuffix = L"_dir.vpk";
  if (baseName.size() >= directorySuffix.size()
      && baseName.compare(baseName.size() - directorySuffix.size(),
        directorySuffix.size(), directorySuffix) == 0) {
    baseName.resize(baseName.size() - directorySuffix.size());
  }
  while (cursor < treeEnd) {
    std::string extension;
    if (!readString(extension)) {
      if (error) *error = "truncated VPK extension table";
      return resetOnFailure();
    }
    if (extension.empty()) { sawExtensionTerminator = true; break; }
    while (cursor < treeEnd) {
      std::string path;
      if (!readString(path)) {
        if (error) *error = "truncated VPK path table";
        return resetOnFailure();
      }
      if (path.empty()) break;
      while (cursor < treeEnd) {
        std::string filename;
        if (!readString(filename)) {
          if (error) *error = "truncated VPK filename table";
          return resetOnFailure();
        }
        if (filename.empty()) break;
        if (cursor + 18 > treeEnd) {
          if (error) *error = "truncated VPK entry";
          return resetOnFailure();
        }
        cursor += 4;
        std::uint16_t preloadLength = 0;
        std::uint16_t archiveIndex = 0;
        std::uint32_t offset = 0;
        std::uint32_t length = 0;
        if (!readValue(bytes, cursor, preloadLength)) { if (error) *error = "truncated VPK preload length"; return resetOnFailure(); } cursor += 2;
        if (!readValue(bytes, cursor, archiveIndex)) { if (error) *error = "truncated VPK archive index"; return resetOnFailure(); } cursor += 2;
        if (!readValue(bytes, cursor, offset)) { if (error) *error = "truncated VPK entry offset"; return resetOnFailure(); } cursor += 4;
        if (!readValue(bytes, cursor, length)) { if (error) *error = "truncated VPK entry length"; return resetOnFailure(); } cursor += 4;
        std::uint16_t terminator = 0;
        if (!readValue(bytes, cursor, terminator)) { if (error) *error = "truncated VPK entry terminator"; return resetOnFailure(); }
        if (terminator != 0xffff) { if (error) *error = "invalid VPK entry terminator"; return resetOnFailure(); }
        cursor += 2;
        if (cursor + preloadLength > treeEnd) { if (error) *error = "truncated VPK preload data"; return resetOnFailure(); }
        Entry entry{};
        entry.length = length;
        entry.archiveIndex = archiveIndex;
        const std::size_t preloadCursor = cursor;
        cursor += preloadLength;
        if (archiveIndex == kDirectoryArchive) {
          // The old code stored `treeEnd + offset` in a uint32 and wrapped when
          // the sum passed 4 GiB, so a tree could name an offset that reads from
          // somewhere else entirely and still look like a success. Widened, then
          // checked against the bytes we actually hold: an inline entry that
          // points outside its own directory file is a self-contradicting tree.
          const std::uint64_t absolute = static_cast<std::uint64_t>(treeEnd) + offset;
          if (length != 0 && (absolute > bytes.size()
              || length > bytes.size() - static_cast<std::size_t>(absolute))) {
            if (error) *error = "VPK entry range outside directory archive";
            return resetOnFailure();
          }
          entry.offset = absolute;
        } else {
          const auto [volume, inserted] = volumeFiles.try_emplace(archiveIndex);
          if (inserted) {
            volume->second = parent
              / (baseName + L"_" + (archiveIndex < 10 ? L"00" : archiveIndex < 100 ? L"0" : L"")
                + std::to_wstring(archiveIndex) + L".vpk");
          }
          entry.offset = static_cast<std::uint64_t>(offset);
        }
        const auto key = normalize(path == " " ? "" : path + "/")
          + normalize(filename) + (extension == " " ? "" : "." + normalize(extension));
        if (validPath(key)
            && pathPool_.size() <= (std::numeric_limits<std::uint32_t>::max)() - key.size()
            && preloadPool_.size() <= (std::numeric_limits<std::uint32_t>::max)() - preloadLength) {
          entry.pathOffset = static_cast<std::uint32_t>(pathPool_.size());
          entry.pathLen = static_cast<std::uint32_t>(key.size());
          pathPool_.append(key);
          entry.preloadOffset = static_cast<std::uint32_t>(preloadPool_.size());
          entry.preloadLen = preloadLength;
          if (preloadLength > 0u) {
            preloadPool_.insert(preloadPool_.end(),
              bytes.begin() + static_cast<std::ptrdiff_t>(preloadCursor),
              bytes.begin() + static_cast<std::ptrdiff_t>(preloadCursor + preloadLength));
          }
          entries_.push_back(entry);
        }
      }
    }
  }
  if (!sawExtensionTerminator) {
    if (error) *error = "VPK directory tree has no terminal extension";
    return resetOnFailure();
  }
  // Sort once for O(log N) binary search and naturally ordered list(); stable_sort +
  // unique keeps the first entry on duplicate paths (matching unordered_map::emplace).
  std::stable_sort(entries_.begin(), entries_.end(),
    [this](const Entry& a, const Entry& b) { return entryPath(a) < entryPath(b); });
  entries_.erase(std::unique(entries_.begin(), entries_.end(),
    [this](const Entry& a, const Entry& b) { return entryPath(a) == entryPath(b); }),
    entries_.end());
  entries_.shrink_to_fit();
  pathPool_.shrink_to_fit();
  preloadPool_.shrink_to_fit();
  directoryFile_ = directoryFile;
  volumeFiles_ = std::move(volumeFiles);
  return true;
}

const VpkArchive::Entry* VpkArchive::findEntry(std::string_view normalizedPath) const noexcept {
  const auto it = std::lower_bound(entries_.begin(), entries_.end(), normalizedPath,
    [this](const Entry& entry, std::string_view key) { return entryPath(entry) < key; });
  if (it == entries_.end() || entryPath(*it) != normalizedPath) return nullptr;
  return &(*it);
}

bool VpkArchive::contains(const std::string& path) const {
  return findEntry(normalize(path)) != nullptr;
}

std::vector<std::string> VpkArchive::list(const std::string& prefix,
  const std::string& extension) const {
  const std::string normalizedPrefix = normalize(prefix);
  std::string normalizedExtension = normalize(extension);
  if (!normalizedExtension.empty() && normalizedExtension.front() != '.') normalizedExtension.insert(normalizedExtension.begin(), '.');
  std::vector<std::string> result;
  auto it = normalizedPrefix.empty()
    ? entries_.begin()
    : std::lower_bound(entries_.begin(), entries_.end(), std::string_view(normalizedPrefix),
        [this](const Entry& entry, std::string_view key) { return entryPath(entry) < key; });
  if (normalizedPrefix.empty()) result.reserve(entries_.size());
  for (; it != entries_.end(); ++it) {
    const std::string_view path = entryPath(*it);
    if (!normalizedPrefix.empty()) {
      const bool exact = path == normalizedPrefix;
      const bool child = path.size() > normalizedPrefix.size()
        && path.compare(0, normalizedPrefix.size(), normalizedPrefix) == 0
        && path[normalizedPrefix.size()] == '/';
      if (!exact && !child) {
        if (path.compare(0, std::min(path.size(), normalizedPrefix.size()), normalizedPrefix) > 0) break;
        continue;
      }
    }
    if (!normalizedExtension.empty()) {
      if (path.size() < normalizedExtension.size()
          || path.compare(path.size() - normalizedExtension.size(),
            normalizedExtension.size(), normalizedExtension) != 0) continue;
    }
    result.emplace_back(path);
  }
  return result;
}

VpkArchive::ReadResult VpkArchive::readEntry(const std::string& path) const {
  ReadResult result;
  const Entry* found = findEntry(normalize(path));
  // A name that is not in the tree is not a refusal -- it is the normal answer
  // for a lookup that misses, and it must stay distinguishable from "the entry
  // is here but its bytes are not readable".
  if (!found) return result;
  result.found = true;
  const Entry& entry = *found;
  if (entry.preloadLen > 0u) {
    result.bytes.assign(preloadPool_.begin() + static_cast<std::ptrdiff_t>(entry.preloadOffset),
      preloadPool_.begin() + static_cast<std::ptrdiff_t>(entry.preloadOffset + entry.preloadLen));
  }
  const bool inlineData = entry.archiveIndex == kDirectoryArchive;
  result.store = inlineData ? Store::DirectoryData : Store::NumberedVolume;
  if (entry.length == 0) {
    result.store = Store::PreloadOnly;
    return result;
  }
  const auto& dataFile = inlineData ? directoryFile_ : volumeFiles_.at(entry.archiveIndex);
  std::shared_ptr<CachedVolume> volume;
  {
    std::lock_guard<std::mutex> lock(volumeHandleMutex_);
    const auto cached = volumeHandles_.find(entry.archiveIndex);
    if (cached != volumeHandles_.end()) {
      volume = cached->second;
    } else {
      HANDLE h = CreateFileW(dataFile.c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, nullptr);
      if (h == INVALID_HANDLE_VALUE) {
        result.error = "missing VPK data archive";
        return result;
      }
      LARGE_INTEGER sz{};
      if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 0) {
        CloseHandle(h);
        result.error = "cannot size VPK data archive";
        return result;
      }
      auto created = std::make_shared<CachedVolume>();
      created->handle = h;
      created->fileSize = static_cast<std::uint64_t>(sz.QuadPart);
      volumeHandles_.emplace(entry.archiveIndex, created);
      volume = std::move(created);
    }
  }
  const std::uint64_t available = volume->fileSize;
  if (entry.offset > available || entry.length > available - entry.offset) {
    result.error = "VPK entry range outside data archive";
    return result;
  }
  const auto preloadSize = result.bytes.size();
  if (entry.length > result.bytes.max_size() - preloadSize) {
    result.error = "VPK entry too large";
    return result;
  }
  result.bytes.resize(preloadSize + entry.length);
  std::uint8_t* dst = result.bytes.data() + preloadSize;
  std::uint64_t curOffset = entry.offset;
  std::uint32_t remaining = entry.length;
  bool readOk = true;
  {
    std::lock_guard<std::mutex> ioLock(volume->ioMutex);
    while (remaining > 0) {
      const DWORD chunk = static_cast<DWORD>((std::min<std::uint32_t>)(remaining, 64u * 1024u * 1024u));
      OVERLAPPED ov{};
      ov.Offset = static_cast<DWORD>(curOffset & 0xFFFFFFFFULL);
      ov.OffsetHigh = static_cast<DWORD>(curOffset >> 32);
      DWORD bytesRead = 0;
      if (!ReadFile(volume->handle, dst, chunk, &bytesRead, &ov) || bytesRead != chunk) {
        readOk = false;
        break;
      }
      dst += bytesRead;
      curOffset += bytesRead;
      remaining -= bytesRead;
    }
  }
  if (!readOk) {
    result.bytes.assign(preloadPool_.begin() + static_cast<std::ptrdiff_t>(entry.preloadOffset),
      preloadPool_.begin() + static_cast<std::ptrdiff_t>(entry.preloadOffset + entry.preloadLen));
    result.error = "truncated VPK data entry";
  }
  return result;
}

std::vector<std::uint8_t> VpkArchive::read(const std::string& path, std::string* error) const {
  ReadResult result = readEntry(path);
  if (error) *error = result.error;
  return std::move(result.bytes);
}

VpkArchiveSet VpkArchiveSet::openDirectory(const std::filesystem::path& tfDirectory,
    const std::vector<std::shared_ptr<const VpkArchive>>& mounted) {
  VpkArchiveSet set;
  const auto mount = [&set, &mounted](const std::filesystem::path& directory) {
    std::error_code walkError;
    for (const auto& entry : std::filesystem::directory_iterator(directory, walkError)) {
      if (walkError) break;
      if (!entry.is_regular_file(walkError) || walkError) continue;
      const auto name = entry.path().filename().string();
      if (name.size() < 8 || name.substr(name.size() - 8) != "_dir.vpk") continue;
      const auto existing = std::find_if(mounted.begin(), mounted.end(), [&](const auto& archive) {
        return archive && archive->directoryFile() == entry.path();
      });
      if (existing != mounted.end()) {
        set.archives_.push_back(*existing);
        continue;
      }
      auto archive = std::make_shared<VpkArchive>();
      if (archive->open(entry.path())) set.archives_.push_back(std::move(archive));
    }
  };
  mount(tfDirectory);
  // N07 (2026-11-15): TF2 mounts the base game's content, and a map's DEV, PROPS
  // and GLASS materials live in hl2/hl2_misc_dir.vpk, not in tf2_misc. Without
  // this set every such material read as absent -- measured on sultry: 10 names,
  // including DEV/REFLECTIVITY_30B, PROPS/HAZARDSTRIP001A and
  // GLASS/GLASSWINDOW008D -- and the world pass drew them flat. Mounted AFTER tf
  // so tf2's own files still win, which is the same order the engine uses.
  if (tfDirectory.has_parent_path()) mount(tfDirectory.parent_path() / "hl2");
  return set;
}

void VpkArchiveSet::collectContaining(const std::string& normalizedPath,
    std::vector<std::filesystem::path>& out) const {
  for (const auto& held : archives_) {
    if (held->contains(normalizedPath)) out.push_back(held->directoryFile());
  }
}

const VpkArchive* VpkArchiveSet::find(const std::filesystem::path& archivePath) const {
  return findShared(archivePath).get();
}

std::shared_ptr<const VpkArchive> VpkArchiveSet::findShared(
    const std::filesystem::path& archivePath) const {
  for (const auto& held : archives_) {
    if (held->directoryFile() == archivePath) return held;
  }
  return {};
}

std::size_t VpkArchiveSet::totalEntryCount() const {
  std::size_t total = 0;
  for (const auto& held : archives_) total += held->entryCount();
  return total;
}

} // namespace tf2::native
