#include "demo_playback_cache.h"

#include "entity_snapshot_replay.h"
#include "wearable_instance.h"
#include <Windows.h>
#include <bcrypt.h>
#include <compressapi.h>
#pragma comment(lib, "Cabinet.lib")

#include <algorithm>
#include <array>
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <type_traits>

namespace tf2_build_identity {
extern const char kSourceContent[];
}

namespace tf2::native {
namespace {

constexpr std::uint32_t kVersion = 0x36435044;  // DPC6 (compact props + parallel XPRESS_HUFF)
constexpr std::uint32_t kContainerMagic = 0x36435044;  // DPC6
constexpr std::size_t kChunkBytes = 4u * 1024u * 1024u;
constexpr std::uint64_t kMaxDecompressedBytes = 1024ull * 1024ull * 1024ull;
constexpr std::uint64_t kCacheMaxTotalBytes = 512ull * 1024ull * 1024ull;
constexpr std::uint64_t kCacheTargetBytes = 400ull * 1024ull * 1024ull;
constexpr std::size_t kMaxElements = 16u * 1024u * 1024u;
using Digest = std::array<std::uint8_t, 32>;

class CompressedChunkWriter {
public:
  static constexpr std::size_t kBatchChunks = 4u;
  CompressedChunkWriter(std::ofstream& output, std::uint32_t profile) : out_(output) {
    buf_.reserve(kChunkBytes);
    const std::uint32_t magic = kContainerMagic;
    const std::uint64_t zeroSize = 0;
    out_.write(reinterpret_cast<const char*>(&magic), sizeof(magic));
    out_.write(reinterpret_cast<const char*>(&profile), sizeof(profile));
    out_.write(reinterpret_cast<const char*>(&zeroSize), sizeof(zeroSize));
    ok_ = static_cast<bool>(out_);
  }
  bool write(const void* data, std::size_t length) {
    if (!ok_) return false;
    const auto* p = static_cast<const std::uint8_t*>(data);
    while (length > 0) {
      const std::size_t space = kChunkBytes - buf_.size();
      const std::size_t take = (std::min)(space, length);
      buf_.insert(buf_.end(), p, p + take);
      p += take;
      length -= take;
      totalRaw_ += take;
      if (buf_.size() == kChunkBytes) {
        pending_.push_back(std::move(buf_));
        buf_.clear();
        buf_.reserve(kChunkBytes);
        if (pending_.size() >= kBatchChunks && !flushBatch()) return false;
      }
    }
    return true;
  }
  bool finish() {
    if (!ok_) return false;
    if (!buf_.empty()) {
      pending_.push_back(std::move(buf_));
      buf_.clear();
    }
    if (!pending_.empty() && !flushBatch()) return false;
    out_.seekp(8, std::ios::beg);
    out_.write(reinterpret_cast<const char*>(&totalRaw_), sizeof(totalRaw_));
    out_.seekp(0, std::ios::end);
    ok_ = static_cast<bool>(out_);
    return ok_;
  }
private:
  bool flushBatch() {
    const std::size_t n = pending_.size();
    if (n == 0) return true;
    std::vector<std::vector<std::uint8_t>> comp(n);
    std::vector<std::uint32_t> compLens(n, 0);
    auto compressOne = [&](std::size_t i) {
      COMPRESSOR_HANDLE h = nullptr;
      if (!CreateCompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &h) || !h) return;
      SIZE_T outSize = 0;
      const auto& raw = pending_[i];
      if (!Compress(h, raw.data(), raw.size(), nullptr, 0, &outSize)
          && GetLastError() == ERROR_INSUFFICIENT_BUFFER && outSize > 0) {
        comp[i].resize(outSize);
        SIZE_T written = 0;
        if (Compress(h, raw.data(), raw.size(), comp[i].data(), comp[i].size(), &written)
            && written > 0 && written < raw.size()) {
          compLens[i] = static_cast<std::uint32_t>(written);
        }
      }
      CloseCompressor(h);
    };
    if (n == 1) {
      compressOne(0);
    } else {
      std::vector<std::thread> workers;
      workers.reserve(n);
      for (std::size_t i = 0; i < n; ++i) workers.emplace_back(compressOne, i);
      for (auto& w : workers) w.join();
    }
    for (std::size_t i = 0; i < n; ++i) {
      const auto rawLen = static_cast<std::uint32_t>(pending_[i].size());
      const auto compLen = compLens[i];
      out_.write(reinterpret_cast<const char*>(&rawLen), sizeof(rawLen));
      out_.write(reinterpret_cast<const char*>(&compLen), sizeof(compLen));
      if (compLen > 0) {
        out_.write(reinterpret_cast<const char*>(comp[i].data()), compLen);
      } else {
        out_.write(reinterpret_cast<const char*>(pending_[i].data()), rawLen);
      }
    }
    pending_.clear();
    ok_ = static_cast<bool>(out_);
    return ok_;
  }
  std::ofstream& out_;
  std::vector<std::uint8_t> buf_;
  std::vector<std::vector<std::uint8_t>> pending_;
  std::uint64_t totalRaw_ = 0;
  bool ok_ = false;
};

void pruneDemoCacheDirectory(const std::filesystem::path& dir, const std::filesystem::path& keepPath) {
  std::error_code ec;
  struct Entry {
    std::filesystem::path path;
    std::uint64_t size = 0;
    std::filesystem::file_time_type mtime{};
  };
  std::vector<Entry> entries;
  std::uint64_t total = 0;
  const std::string keepName = keepPath.filename().string();
  const std::string keepSha = keepName.size() >= 64 ? keepName.substr(0, 64) : keepName;
  for (const auto& it : std::filesystem::directory_iterator(dir, ec)) {
    if (ec || !it.is_regular_file(ec)) continue;
    const auto ext = it.path().extension().string();
    if (ext != ".playback" && ext != ".analysis") continue;
    const auto sz = it.file_size(ec);
    if (ec) continue;
    const auto mt = it.last_write_time(ec);
    total += sz;
    const std::string itName = it.path().filename().string();
    if (it.path() == keepPath || (!keepSha.empty() && itName.rfind(keepSha, 0) == 0)) continue;
    entries.push_back({it.path(), sz, mt});
  }
  if (total <= kCacheMaxTotalBytes) return;
  std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
    return a.mtime < b.mtime;
  });
  for (const auto& e : entries) {
    if (total <= kCacheTargetBytes) break;
    std::error_code rmEc;
    if (std::filesystem::remove(e.path, rmEc) && !rmEc) {
      total = total >= e.size ? total - e.size : 0;
    }
  }
}

bool hashBytes(const void* bytes, std::size_t length, Digest& digest) {
  if (length > (std::numeric_limits<ULONG>::max)()) return false;
  BCRYPT_ALG_HANDLE algo = nullptr;
  if (BCryptOpenAlgorithmProvider(&algo, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return false;
  const auto status = BCryptHash(algo, nullptr, 0,
    const_cast<PUCHAR>(static_cast<const UCHAR*>(bytes)), static_cast<ULONG>(length),
    digest.data(), static_cast<ULONG>(digest.size()));
  BCryptCloseAlgorithmProvider(algo, 0);
  return status == 0;
}

template<class Archive, class Value>
bool fields(Archive& archive, Value& v) {
  using Type = std::remove_cv_t<Value>;
#include "demo_playback_cache_fields.inc"
}

template<bool Reading>
class CacheArchive {
  template<class T> static constexpr bool scalar =
    std::is_arithmetic_v<T> || std::is_enum_v<T>;

public:
  explicit CacheArchive(CompressedChunkWriter& output) : out_(&output) {}
  CacheArchive(std::shared_ptr<const void> mapped, std::size_t length)
      : owner_(std::move(mapped)), cursor_(static_cast<const std::uint8_t*>(owner_.get())),
        remaining_(length), allocationLimit_(std::clamp<std::size_t>(
          length * 4ull, 1024ull * 1024ull * 1024ull, 8ull * 1024ull * 1024ull * 1024ull)) {}

  template<class... T> bool operator()(T&... values) { return (field(values) && ...); }
  std::size_t remaining() const { return remaining_; }

private:
  CompressedChunkWriter* out_ = nullptr;
  std::shared_ptr<const void> owner_;
  const std::uint8_t* cursor_ = nullptr;
  std::size_t remaining_ = 0;
  std::size_t allocationLimit_ = 0;
  std::size_t allocation_ = 0;
  unsigned depth_ = 0;
  std::unordered_map<const EntityState*, std::uint32_t> writtenStates_;
  std::vector<std::shared_ptr<const EntityState>> readStates_;

  bool take(std::size_t length, const std::uint8_t*& data) {
    if (length > remaining_) return false;
    data = cursor_;
    cursor_ += length;
    remaining_ -= length;
    return true;
  }

  bool charge(std::size_t count, std::size_t element) {
    // The in-memory maps and strings have per-entry overhead absent from the file.
    if (count > kMaxElements || count > remaining_ || count > (allocationLimit_ - allocation_) / element) {
      std::fprintf(stderr, "playback-cache: allocation rejected count=%zu element=%zu used=%zu remaining=%zu\n",
        count, element, allocation_, remaining_);
      return false;
    }
    allocation_ += count * element;
    return true;
  }

  template<class T> bool bytes(T* data, std::size_t length) {
    if (length == 0) return true;
    if constexpr (Reading) {
      const std::uint8_t* source = nullptr;
      if (!take(length, source)) return false;
      std::memcpy(data, source, length);
      return true;
    } else {
      return out_->write(data, length);
    }
  }

  template<class T> bool field(T& value) {
    using Type = std::remove_cv_t<T>;
    if constexpr (std::is_same_v<Type, bool>) {
      std::uint8_t byte = value ? 1 : 0;
      if (!field(byte) || byte > 1) return false;
      if constexpr (Reading) value = byte != 0;
      return true;
    } else if constexpr (scalar<Type>) {
      return bytes(&value, sizeof(value));
    } else {
      if (depth_ >= 32) return false;
      ++depth_;
      const bool ok = fields(*this, value);
      --depth_;
      return ok;
    }
  }

  template<class T, std::size_t N> bool field(T (&value)[N]) {
    if constexpr (scalar<std::remove_cv_t<T>> && !std::is_same_v<std::remove_cv_t<T>, bool>) {
      return bytes(value, sizeof(value));
    } else {
      for (auto& item : value) if (!field(item)) return false;
      return true;
    }
  }
  template<class T, std::size_t N> bool field(std::array<T, N>& value) {
    for (auto& item : value) if (!field(item)) return false;
    return true;
  }
  template<class T, std::size_t N> bool field(const std::array<T, N>& value) {
    for (const auto& item : value) if (!field(item)) return false;
    return true;
  }
  template<class A, class B> bool field(std::pair<A, B>& value) {
    return (*this)(value.first, value.second);
  }
  template<class A, class B> bool field(const std::pair<A, B>& value) {
    return (*this)(value.first, value.second);
  }

  bool field(std::string& value) {
    std::uint32_t count = 0;
    if (!field(count) || !charge(count, 1)) return false;
    value.resize(count);
    return bytes(value.data(), count);
  }
  bool field(const std::string& value) {
    return value.size() <= kMaxElements && field(static_cast<std::uint32_t>(value.size()))
      && bytes(value.data(), value.size());
  }
  bool field(const std::uint32_t&& value) { return bytes(&value, sizeof(value)); }

  template<class T> bool field(std::vector<T>& value) {
    std::uint32_t count = 0;
    if (!field(count) || !charge(count, sizeof(T))) return false;
    if constexpr (scalar<T> && !std::is_same_v<T, bool>) {
      if (count > remaining_ / sizeof(T)) return false;
      value.resize(count);
      return bytes(value.data(), count * sizeof(T));
    } else {
      value.resize(count);
      for (auto& item : value) if (!field(item)) return false;
      return true;
    }
  }
  template<class T> bool field(const std::vector<T>& value) {
    if (value.size() > kMaxElements || !field(static_cast<std::uint32_t>(value.size()))) return false;
    if constexpr (scalar<T> && !std::is_same_v<T, bool>) {
      return bytes(value.data(), value.size() * sizeof(T));
    } else {
      for (const auto& item : value) if (!field(item)) return false;
      return true;
    }
  }

  template<class Map> bool readMap(Map& value) {
    std::uint32_t count = 0;
    if (!field(count) || !charge(count, sizeof(typename Map::value_type) + 32)) return false;
    for (std::uint32_t i = 0; i < count; ++i) {
      typename Map::key_type key{};
      typename Map::mapped_type item{};
      if (!(*this)(key, item) || !value.emplace(std::move(key), std::move(item)).second) return false;
    }
    return true;
  }
  template<class Map> bool writeMap(const Map& value) {
    if (value.size() > kMaxElements || !field(static_cast<std::uint32_t>(value.size()))) return false;
    for (const auto& [key, item] : value) if (!(*this)(key, item)) return false;
    return true;
  }
  template<class K, class V, class... P> bool field(std::map<K, V, P...>& value) {
    return readMap(value);
  }
  template<class K, class V, class... P> bool field(const std::map<K, V, P...>& value) {
    return writeMap(value);
  }
  template<class K, class V, class... P> bool field(std::unordered_map<K, V, P...>& value) {
    return readMap(value);
  }
  template<class K, class V, class... P> bool field(const std::unordered_map<K, V, P...>& value) {
    return writeMap(value);
  }
  template<class K, class... P> bool field(std::unordered_set<K, P...>& value) {
    std::uint32_t count = 0;
    if (!field(count) || !charge(count, sizeof(K) + 32)) return false;
    for (std::uint32_t i = 0; i < count; ++i) {
      K key{};
      if (!field(key) || !value.emplace(std::move(key)).second) return false;
    }
    return true;
  }
  template<class K, class... P> bool field(const std::unordered_set<K, P...>& value) {
    if (value.size() > kMaxElements || !field(static_cast<std::uint32_t>(value.size()))) return false;
    for (const auto& key : value) if (!field(key)) return false;
    return true;
  }

  bool field(std::shared_ptr<const EntityState>& value) {
    std::uint32_t id = 0;
    if (!field(id)) return false;
    if (id == 0) return true;
    if (id > readStates_.size() + 1) return false;
    if (id == readStates_.size() + 1) {
      if (readStates_.size() == kMaxElements || !charge(1, sizeof(EntityState) + sizeof(value) + 32)) return false;
      auto state = std::make_shared<EntityState>();
      if (!field(*state)) return false;
      readStates_.push_back(std::move(state));
    }
    value = readStates_[id - 1];
    return true;
  }
  bool field(const std::shared_ptr<const EntityState>& value) {
    if (!value) return field(std::uint32_t{0});
    const auto [entry, inserted] = writtenStates_.try_emplace(value.get(),
      static_cast<std::uint32_t>(writtenStates_.size() + 1));
    return entry->second <= kMaxElements && field(entry->second) && (!inserted || field(*value));
  }
  bool field(std::shared_ptr<const ArchivedEntityStates>& value) {
    std::uint32_t length = 0;
    if (!field(length)) return false;
    if (length == 0) return true;
    const std::uint8_t* data = nullptr;
    if (!take(length, data)) return false;
    auto owned = std::make_shared<std::vector<std::uint8_t>>(data, data + length);
    value = restoreEntityArchive(std::shared_ptr<const void>(owned, owned->data()), length);
    return static_cast<bool>(value);
  }
  bool field(const std::shared_ptr<const ArchivedEntityStates>& value) {
    if (!value) return field(std::uint32_t{0});
    std::uint32_t length = 0;
    const auto data = mapEntityArchiveBytes(*value, length);
    return data && field(length)
      && bytes(static_cast<const std::uint8_t*>(data.get()), length);
  }
};

}  // namespace

bool loadDemoPlaybackCache(const std::filesystem::path& path, std::uint32_t profile,
    DemoNetworkSummary& summary, WearableSlotCapture& wearables) {
  std::size_t length = 0;
  auto mapped = mapPlaybackCacheFile(path, length);
  Digest digest{};
  if (!mapped || length <= digest.size()) return false;
  length -= digest.size();
  if (!hashBytes(mapped.get(), length, digest)
      || std::memcmp(static_cast<const std::uint8_t*>(mapped.get()) + length,
        digest.data(), digest.size()) != 0) return false;

  if (length < 16) return false;
  const auto* src = static_cast<const std::uint8_t*>(mapped.get());
  std::uint32_t magic = 0;
  std::uint32_t hdrProfile = 0;
  std::uint64_t totalRaw = 0;
  std::memcpy(&magic, src, 4);
  std::memcpy(&hdrProfile, src + 4, 4);
  std::memcpy(&totalRaw, src + 8, 8);
  if (magic != kContainerMagic || hdrProfile != profile
      || totalRaw == 0 || totalRaw > kMaxDecompressedBytes) return false;
  struct ChunkDesc {
    std::size_t inOffset = 0;
    std::size_t outOffset = 0;
    std::uint32_t rawLen = 0;
    std::uint32_t compLen = 0;
  };
  std::vector<ChunkDesc> chunks;
  std::size_t inPos = 16;
  std::size_t outPos = 0;
  while (inPos < length) {
    if (inPos + 8 > length) return false;
    std::uint32_t rawLen = 0;
    std::uint32_t compLen = 0;
    std::memcpy(&rawLen, src + inPos, 4);
    std::memcpy(&compLen, src + inPos + 4, 4);
    inPos += 8;
    const std::size_t payloadLen = compLen > 0 ? compLen : rawLen;
    if (rawLen == 0 || outPos + rawLen > totalRaw || inPos + payloadLen > length) return false;
    chunks.push_back({inPos, outPos, rawLen, compLen});
    inPos += payloadLen;
    outPos += rawLen;
  }
  if (outPos != totalRaw) return false;
  auto rawVec = std::make_shared<std::vector<std::uint8_t>>(static_cast<std::size_t>(totalRaw));
  const unsigned hw = std::thread::hardware_concurrency();
  const std::size_t workerCount = (std::max)(std::size_t{1}, (std::min)(chunks.size(), static_cast<std::size_t>(hw > 0 ? (std::min)(hw, 4u) : 4u)));
  std::atomic<std::size_t> nextChunk{0};
  std::atomic<bool> decompOk{true};
  auto workerFn = [&]() {
    DECOMPRESSOR_HANDLE h = nullptr;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &h) || !h) {
      decompOk.store(false, std::memory_order_relaxed);
      return;
    }
    while (decompOk.load(std::memory_order_relaxed)) {
      const std::size_t idx = nextChunk.fetch_add(1, std::memory_order_relaxed);
      if (idx >= chunks.size()) break;
      const auto& c = chunks[idx];
      if (c.compLen == 0) {
        std::memcpy(rawVec->data() + c.outOffset, src + c.inOffset, c.rawLen);
      } else {
        SIZE_T written = 0;
        if (!Decompress(h, src + c.inOffset, c.compLen,
              rawVec->data() + c.outOffset, c.rawLen, &written)
            || written != c.rawLen) {
          decompOk.store(false, std::memory_order_relaxed);
          break;
        }
      }
    }
    CloseDecompressor(h);
  };
  if (workerCount == 1) {
    workerFn();
  } else {
    std::vector<std::thread> workers;
    workers.reserve(workerCount);
    for (std::size_t i = 0; i < workerCount; ++i) workers.emplace_back(workerFn);
    for (auto& w : workers) w.join();
  }
  if (!decompOk.load(std::memory_order_relaxed)) return false;
  mapped.reset();
  const std::size_t rawTotalLen = rawVec->size();
  std::shared_ptr<const void> rawOwner(rawVec, rawVec->data());
  CacheArchive<true> archive(std::move(rawOwner), rawTotalLen);
  std::uint32_t version = 0;
  std::uint32_t cachedProfile = 0;
  std::string source;
  if (!archive(version, cachedProfile, source) || version != kVersion || cachedProfile != profile
      || source != tf2_build_identity::kSourceContent) return false;
  DemoNetworkSummary parsed;
  WearableSlotCapture slots;
  if (!archive(parsed, slots.entries) || archive.remaining() != 0 || parsed.packetsScanned == 0
      || parsed.packetServerTickKnown.size() != parsed.packetServerTicks.size()) {
    std::fprintf(stderr, "playback-cache: invalid playback data at byte %zu of %zu\n",
      rawTotalLen - archive.remaining(), rawTotalLen);
    return false;
  }
  initializeRestoredEntityArchives(parsed);
  summary = std::move(parsed);
  wearables = std::move(slots);
  return true;
}

bool saveDemoPlaybackCache(const std::filesystem::path& path, std::uint32_t profile,
    const DemoNetworkSummary& summary, const WearableSlotCapture& wearables) {
  std::error_code error;
  std::filesystem::create_directories(path.parent_path(), error);
  if (error) return false;
  wchar_t temp[MAX_PATH]{};
  if (!GetTempFileNameW(path.parent_path().c_str(), L"tfp", 0, temp)) return false;
  const std::filesystem::path temporary(temp);
  const auto write = [&] {
    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    CompressedChunkWriter writer(output, profile);
    CacheArchive<false> archive(writer);
    const auto& optionBits = profile;
    const std::string source(tf2_build_identity::kSourceContent);
    if (!archive(kVersion, optionBits, source, summary, wearables.entries) || !writer.finish()) return false;
    output.close();
    if (!output) return false;
    Digest digest{};
    {
      std::size_t length = 0;
      const auto mapped = mapPlaybackCacheFile(temporary, length);
      if (!mapped || !hashBytes(mapped.get(), length, digest)) return false;
    }
    std::ofstream trailer(temporary, std::ios::binary | std::ios::app);
    trailer.write(reinterpret_cast<const char*>(digest.data()), digest.size());
    trailer.close();
    return static_cast<bool>(trailer);
  };
  if (write() && MoveFileExW(temp, path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    pruneDemoCacheDirectory(path.parent_path(), path);
    return true;
  }
  DeleteFileW(temp);
  return false;
}

}  // namespace tf2::native
