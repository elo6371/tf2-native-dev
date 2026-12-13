#include "demo_header.h"

#include "demo_tick_audit.h"
#include "entity_model.h"
#include "entity_snapshot_replay.h"
// task-40: the slot-lifetime capture is defined here, and the two sites below are
// the only two that advance the per-slot counter. Including it keeps the capture
// type out of demo_header.h, which only forward declares it.
#include "wearable_instance.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <mutex>
#include <Windows.h>
#include <queue>
#include <chrono>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include "demo_header_internal.h"

namespace tf2::native {

struct ArchivedEntityStates {
  HANDLE file = INVALID_HANDLE_VALUE;
  DWORD size = 0;
  std::shared_ptr<const void> cachedBytes;

  ~ArchivedEntityStates() {
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
  }
};

struct ArchivedEntityStateCache {
  std::mutex mutex;
  std::weak_ptr<const ArchivedEntityStates> file;
  std::vector<EntityState> states;
};

namespace {

struct EntityScanProfile {
  bool enabled = false;
  double preserveMs = 0.0;
  double enterMs = 0.0;
  double leaveDelMs = 0.0;
  double projVisMs = 0.0;
  double transformMs = 0.0;
  double appendHistMs = 0.0;
  double archiveDiskMs = 0.0;
  double checkpointPushMs = 0.0;
  double tailMs = 0.0;
};
thread_local EntityScanProfile g_entProf;

}  // namespace

void demoEntityResetScanProfile(bool enabled) {
  g_entProf = EntityScanProfile{};
  g_entProf.enabled = enabled;
}

void demoEntityPrintScanProfile() {
  if (!g_entProf.enabled) return;
  std::fprintf(stderr,
    "entity-scan-profile: preserve=%.1f enter=%.1f leaveDel=%.1f projVis=%.1f "
    "transform=%.1f appendHist=%.1f (ckptCopy=%.1f archiveDisk=%.1f) tail=%.1f\n",
    g_entProf.preserveMs, g_entProf.enterMs, g_entProf.leaveDelMs, g_entProf.projVisMs,
    g_entProf.transformMs, g_entProf.appendHistMs, g_entProf.checkpointPushMs,
    g_entProf.archiveDiskMs, g_entProf.tailMs);
}

namespace {

const std::string& entityPropertyKey(const SendPropSchema& prop, std::string& scratch) {
  if (prop.ownerTable.empty()) return prop.name;
  scratch.assign(prop.ownerTable);
  scratch.push_back('.');
  scratch.append(prop.name);
  return scratch;
}

}  // namespace

bool readEntityPropUpdates(MessageBits& bits, const SendTableSchema* table, EntityState& state, DemoNetworkSummary* summary,
    std::int32_t packetTick, std::int32_t entityIndex, const char* stage,
    std::vector<EntityPropChange>* changes) {
  const bool isTempStage = summary != nullptr && std::strcmp(stage, "temp") == 0;
  auto recordTempFailure = [&](const char* name, const SendPropSchema* prop) {
    if (!isTempStage || summary->firstTempEntityFailureTick >= 0) return;
    summary->firstTempEntityFailureTick = packetTick;
    summary->firstTempEntityFailureClass = state.classId;
    summary->firstTempEntityFailureStage = stage;
    summary->firstTempEntityFailureName = name;
    if (prop) {
      summary->firstTempEntityFailureType = static_cast<std::int32_t>(prop->type);
      summary->firstTempEntityFailureFlags = prop->flags;
      summary->firstTempEntityFailureBits = prop->bitCount;
    }
  };
  std::int32_t lastProp = -1;
  if (!table) {
    if (summary) {
      ++summary->entityPropMissingTableFailures;
      recordTempFailure("<missing-table>", nullptr);
      if (summary->firstEntityPropFailureTick < 0) { summary->firstEntityPropFailureClass = state.classId; summary->firstEntityPropFailureTick = packetTick; summary->firstEntityPropFailureEntity = entityIndex; summary->firstEntityPropFailureStage = stage; }
    }
    return false;
  }
  std::string keyScratch;
  while (bits.remaining() > 0) {
    std::uint32_t hasProp = 0;
    if (!bits.read(1, hasProp)) return false;
    if (!hasProp) return true;
    std::uint32_t diff = 0;
    if (!bits.readBitVar(diff)) return false;
    lastProp += static_cast<std::int32_t>(diff) + 1;
    if (lastProp < 0 || static_cast<std::size_t>(lastProp) >= table->flattenedProps.size()) {
      if (summary) {
        ++summary->entityPropIndexFailures;
        recordTempFailure("index", nullptr);
        if (summary->firstEntityPropFailureTick < 0) {
          summary->firstEntityPropFailureClass = state.classId; summary->firstEntityPropFailureIndex = lastProp; summary->firstEntityPropFailureTick = packetTick; summary->firstEntityPropFailureEntity = entityIndex; summary->firstEntityPropFailureStage = stage; summary->firstEntityPropFailureName = "index";
        }
      }
      return false;
    }
    const auto& prop = table->flattenedProps[static_cast<std::size_t>(lastProp)];
    EntityPropertyValue value;
    if (!readSendPropValue(bits, prop, value)) {
      if (summary) {
        ++summary->entityPropValueFailures;
        recordTempFailure(prop.name.c_str(), &prop);
        if (summary->firstEntityPropFailureTick < 0) {
          summary->firstEntityPropFailureClass = state.classId; summary->firstEntityPropFailureIndex = lastProp; summary->firstEntityPropFailureTick = packetTick; summary->firstEntityPropFailureEntity = entityIndex; summary->firstEntityPropFailureStage = stage; summary->firstEntityPropFailureName = prop.name; summary->firstEntityPropFailureType = static_cast<std::int32_t>(prop.type); summary->firstEntityPropFailureFlags = prop.flags; summary->firstEntityPropFailureBits = prop.bitCount;
        }
      }
      return false;
    }
    // Stamp before the copy below, so the history record carries the same tick as
    // the state: a replayed value must not look fresher than it is. One stamp here
    // covers all four call sites (preserve / baseline / enter / temp) because they
    // all pass their packet tick into this function.
    value.lastWriteTick = packetTick;
    if (changes) {
      EntityPropChange change;
      change.propIndex = static_cast<std::uint32_t>(lastProp);
      change.value = value;  // copy for the history record; the state takes the original
      changes->push_back(std::move(change));
    }
    const auto& key = prop.fullName.empty() ? entityPropertyKey(prop, keyScratch) : prop.fullName;
    const auto property = state.properties.insert_or_assign(key, std::move(value)).first;
    // task-35: one hook per written property, so the audit sees the same delta
    // stream the renderer does. The capture filters on the property name; the
    // pointer test keeps the cost at one branch when no audit was requested.
    if (summary != nullptr && entityIndex >= 0 && summary->tickAuditCapture != nullptr) {
      summary->tickAuditCapture->observeEntityProperty(*summary, packetTick, entityIndex,
          state.classId, prop.name.c_str(), property->second);
    }
  }
  return false;
}
namespace {

constexpr std::size_t kMaxArchivedEntityBytes = 64u * 1024u * 1024u;
constexpr std::size_t kArchivePropertyHeaderBytes =
    sizeof(SendPropType) + sizeof(std::int32_t) + sizeof(std::uint8_t);

struct ArchiveWriter {
  std::unique_ptr<std::uint8_t[]> bytes;
  std::size_t size = 0;
  std::size_t capacity = 0;

  std::uint8_t* append(std::size_t count) {
    if (count > kMaxArchivedEntityBytes - size) return nullptr;
    const auto needed = size + count;
    if (needed > capacity) {
      const auto grown = std::min(kMaxArchivedEntityBytes, capacity + capacity / 2u);
      capacity = std::max({needed, grown, std::size_t{512u * 1024u}});
      std::unique_ptr<std::uint8_t[]> next(new std::uint8_t[capacity]);
      if (size != 0) std::memcpy(next.get(), bytes.get(), size);
      bytes = std::move(next);
    }
    auto* result = bytes.get() + size;
    size = needed;
    return result;
  }

  bool write(const void* data, std::size_t count) {
    if (count == 0) return true;
    auto* target = append(count);
    if (!target) return false;
    std::memcpy(target, data, count);
    return true;
  }
};

struct ArchiveReader {
  const std::uint8_t* next;
  std::size_t remaining;

  bool read(void* data, std::size_t size) {
    if (size > remaining) return false;
    std::memcpy(data, next, size);
    next += size;
    remaining -= size;
    return true;
  }
};

bool writeArchiveString(ArchiveWriter& writer, const std::string& text) {
  if (text.size() > kMaxArchivedEntityBytes) return false;
  const auto length = static_cast<std::uint32_t>(text.size());
  auto* target = writer.append(sizeof(length) + length);
  if (!target) return false;
  std::memcpy(target, &length, sizeof(length));
  std::memcpy(target + sizeof(length), text.data(), length);
  return true;
}

bool readArchiveString(ArchiveReader& reader, std::string& text) {
  std::uint32_t length = 0;
  if (!reader.read(&length, sizeof(length)) || length > reader.remaining) return false;
  text.assign(reinterpret_cast<const char*>(reader.next), length);
  reader.next += length;
  reader.remaining -= length;
  return true;
}

enum ArchivePropertyField : std::uint8_t {
  ArchiveInt = 1u << 0,
  ArchiveX = 1u << 1,
  ArchiveY = 1u << 2,
  ArchiveZ = 1u << 3,
  ArchiveString = 1u << 4,
  ArchiveArray = 1u << 5
};

bool writeArchiveProperty(ArchiveWriter& writer, const EntityPropertyValue& value) {
  if (value.arrayElements.size() > kMaxArchivedEntityBytes) return false;
  // These archives are temporary files owned by this replay session. Store
  // only populated fields, keeping the bit patterns of negative zero and NaNs.
  const std::uint8_t fields = (value.intValue != 0 ? ArchiveInt : 0)
    | (value.x != 0.0f || std::signbit(value.x) ? ArchiveX : 0)
    | (value.y != 0.0f || std::signbit(value.y) ? ArchiveY : 0)
    | (value.z != 0.0f || std::signbit(value.z) ? ArchiveZ : 0)
    | (!value.stringValue.empty() ? ArchiveString : 0)
    | (!value.arrayElements.empty() ? ArchiveArray : 0);
  const auto put = [&writer](const auto& field) { return writer.write(&field, sizeof(field)); };
  if (!put(value.type) || !put(value.lastWriteTick) || !put(fields)
      || ((fields & ArchiveInt) && !put(value.intValue))
      || ((fields & ArchiveX) && !put(value.x))
      || ((fields & ArchiveY) && !put(value.y))
      || ((fields & ArchiveZ) && !put(value.z))
      || ((fields & ArchiveString) && !writeArchiveString(writer, value.stringValue))) return false;
  if (fields & ArchiveArray) {
    const auto elements = static_cast<std::uint32_t>(value.arrayElements.size());
    if (!put(elements)) return false;
    for (const auto& element : value.arrayElements) {
      if (!writeArchiveProperty(writer, element)) return false;
    }
  }
  return true;
}

bool readArchiveProperty(ArchiveReader& reader, EntityPropertyValue& value, unsigned depth = 0) {
  std::uint8_t fields = 0;
  const auto get = [&reader](auto& field) { return reader.read(&field, sizeof(field)); };
  if (depth > 16 || !get(value.type) || !get(value.lastWriteTick) || !get(fields)
      || (fields & 0xc0u) != 0
      || ((fields & ArchiveInt) && !get(value.intValue))
      || ((fields & ArchiveX) && !get(value.x))
      || ((fields & ArchiveY) && !get(value.y))
      || ((fields & ArchiveZ) && !get(value.z))
      || ((fields & ArchiveString) && !readArchiveString(reader, value.stringValue))) return false;
  if (!(fields & ArchiveArray)) return true;

  std::uint32_t elements = 0;
  if (!get(elements) || elements > reader.remaining / kArchivePropertyHeaderBytes) return false;
  value.arrayElements.resize(elements);
  for (auto& element : value.arrayElements) {
    if (!readArchiveProperty(reader, element, depth + 1)) return false;
  }
  return true;
}

bool writeArchiveState(ArchiveWriter& writer, const EntityState& state) {
  const auto properties = static_cast<std::uint32_t>(state.properties.size());
  if (!writer.write(&state.classId, sizeof(state.classId))
      || !writer.write(&properties, sizeof(properties))) return false;
  for (const auto& property : state.properties) {
    if (!writeArchiveString(writer, property.first)
        || !writeArchiveProperty(writer, property.second)) return false;
  }
  return true;
}

bool readArchiveState(ArchiveReader& reader, EntityState& state) {
  std::uint32_t properties = 0;
  if (!reader.read(&state.classId, sizeof(state.classId))
      || !reader.read(&properties, sizeof(properties))
      || properties > reader.remaining / (kArchivePropertyHeaderBytes + sizeof(std::uint32_t))) return false;
  state.properties.reserve(properties);
  for (std::uint32_t index = 0; index < properties; ++index) {
    std::string key;
    EntityPropertyValue value;
    if (!readArchiveString(reader, key) || !readArchiveProperty(reader, value)) return false;
    if (!state.properties.emplace(std::move(key), std::move(value)).second) return false;
  }
  return true;
}

std::shared_ptr<const ArchivedEntityStates> writeArchiveFile(const ArchiveWriter& writer) {
  wchar_t directory[MAX_PATH]{};
  const DWORD directoryLength = GetTempPathW(MAX_PATH, directory);
  if (directoryLength == 0 || directoryLength >= MAX_PATH) return {};
  wchar_t path[MAX_PATH]{};
  if (!GetTempFileNameW(directory, L"tfc", 0, path)) return {};

  auto archive = std::make_shared<ArchivedEntityStates>();
  archive->file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
      FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  if (archive->file == INVALID_HANDLE_VALUE) {
    DeleteFileW(path);
    return {};
  }
  archive->size = static_cast<DWORD>(writer.size);
  DWORD written = 0;
  if (!WriteFile(archive->file, writer.bytes.get(), archive->size, &written, nullptr)
      || written != archive->size) return {};
  return archive;
}

std::shared_ptr<const ArchivedEntityStates> writeArchivedStates(const EntityHistoryCheckpoint& checkpoint) {
  ArchiveWriter writer;
  const auto slots = static_cast<std::uint32_t>(checkpoint.sharedStates.empty()
      ? checkpoint.states.size() : checkpoint.sharedStates.size());
  if (!writer.write(&slots, sizeof(slots))) return {};
  const EntityState absent;
  for (std::size_t slot = 0; slot < slots; ++slot) {
    const auto& state = checkpoint.sharedStates.empty() ? checkpoint.states[slot]
        : checkpoint.sharedStates[slot] ? *checkpoint.sharedStates[slot] : absent;
    if (!writeArchiveState(writer, state)) return {};
  }
  return writeArchiveFile(writer);
}

void copyCheckpointStates(const EntityHistoryCheckpoint& checkpoint, std::vector<EntityState>& states) {
  if (checkpoint.sharedStates.empty()) {
    states = checkpoint.states;
    return;
  }
  states.clear();
  states.resize(checkpoint.sharedStates.size());
  for (std::size_t slot = 0; slot < states.size(); ++slot) {
    if (checkpoint.sharedStates[slot]) states[slot] = *checkpoint.sharedStates[slot];
  }
}

void releaseCheckpointStates(EntityHistoryCheckpoint& checkpoint) {
  std::vector<EntityState>{}.swap(checkpoint.states);
  std::vector<std::shared_ptr<const EntityState>>{}.swap(checkpoint.sharedStates);
}

void unmapArchive(const void* address) { if (address) UnmapViewOfFile(address); }
std::shared_ptr<const void> mapArchive(const ArchivedEntityStates& archive) {
  if (archive.cachedBytes) return archive.cachedBytes;
  const HANDLE mapping = CreateFileMappingW(archive.file, nullptr, PAGE_READONLY, 0, 0, nullptr);
  const void* view = mapping ? MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, archive.size) : nullptr;
  if (mapping) CloseHandle(mapping);
  return view ? std::shared_ptr<const void>(view, unmapArchive) : nullptr;
}

bool readArchivedStates(const ArchivedEntityStates& archive, std::vector<EntityState>& states) {
  const auto mapped = mapArchive(archive);
  if (!mapped) return false;
  ArchiveReader reader{static_cast<const std::uint8_t*>(mapped.get()), archive.size};
  std::uint32_t slots = 0;
  if (!reader.read(&slots, sizeof(slots)) || slots > 2048u) return false;

  std::vector<EntityState> decoded(slots);
  for (auto& state : decoded) {
    if (!readArchiveState(reader, state)) return false;
  }
  if (reader.remaining != 0) return false;
  states.swap(decoded);
  return true;
}

// The caller holds cache.mutex while loading and copying the cached state.
bool loadCachedStates(ArchivedEntityStateCache& cache,
                      const std::shared_ptr<const ArchivedEntityStates>& diskStates) {
  if (cache.file.lock() == diskStates) return true;
  if (!readArchivedStates(*diskStates, cache.states)) return false;
  cache.file = diskStates;
  return true;
}

// One gap between two retained checkpoints, ordered so that a max-heap yields
// the widest tick gap first. Ties break on the left index, so the retained set is
// a pure function of the input and two runs cannot disagree.
struct HistoryGap {
  std::int32_t width = 0;
  std::size_t left = 0;
  std::size_t right = 0;
};
struct HistoryGapWider {
  bool operator()(const HistoryGap& left, const HistoryGap& right) const {
    if (left.width != right.width) return left.width < right.width;
    return left.left > right.left;
  }
};

void thinHistoryArchive(std::vector<EntityHistoryCheckpoint>& archive, std::size_t maxCount) {
  if (archive.size() <= maxCount || maxCount < 2) return;
  // Keep the two endpoints and spend every remaining slot splitting whichever gap
  // is currently the widest *in ticks*. That is the quantity a caller feels: a
  // query for a tick outside the live window is answered with the newest retained
  // checkpoint at or before it, so the worst answer quality over the whole demo is
  // the largest tick gap between two neighbours that survived.
  //
  // The previous rule divided the *index* range evenly
  // (`index = (last * slot) / (maxCount - 1)`). It only ever runs in the state
  // where maxCount is just above the archive size, because it runs on every flush;
  // there floor() maps the earliest slots onto their own index, so the head of the
  // archive is pinned verbatim while everything after it is decimated again and
  // again. Measured on bagel: 19 checkpoints frozen inside 56148..57829 (1681
  // ticks), then a 54392-tick hole up to 112221, then the recent tail. The hole is
  // not caused by uneven entity activity -- it reproduces on a supply that emits
  // one checkpoint every 128 ticks with no variation at all.
  const std::size_t last = archive.size() - 1;
  std::vector<char> kept(archive.size(), 0);
  kept[0] = 1;
  kept[last] = 1;
  std::size_t used = 2;
  std::priority_queue<HistoryGap, std::vector<HistoryGap>, HistoryGapWider> gaps;
  gaps.push(HistoryGap{archive[last].tick - archive[0].tick, 0, last});
  while (used < maxCount && !gaps.empty()) {
    const HistoryGap gap = gaps.top();
    gaps.pop();
    if (gap.right <= gap.left + 1) continue;  // no candidate left inside it
    // Nearest candidate to the tick midpoint. `archive` is tick-ordered, so this
    // is a binary search rather than a scan.
    const std::int64_t midpoint =
        (static_cast<std::int64_t>(archive[gap.left].tick) + archive[gap.right].tick) / 2;
    const auto lower = std::lower_bound(
        archive.begin() + static_cast<std::ptrdiff_t>(gap.left + 1),
        archive.begin() + static_cast<std::ptrdiff_t>(gap.right), midpoint,
        [](const EntityHistoryCheckpoint& item, std::int64_t value) { return item.tick < value; });
    std::size_t pick = static_cast<std::size_t>(lower - archive.begin());
    if (pick > gap.left + 1) {
      const std::size_t before = pick - 1;
      const std::int64_t distanceBefore = midpoint - archive[before].tick;
      const std::int64_t distanceAt = pick < gap.right
          ? archive[pick].tick - midpoint : std::numeric_limits<std::int64_t>::max();
      if (distanceBefore <= distanceAt) pick = before;
    }
    if (pick <= gap.left) pick = gap.left + 1;
    if (pick >= gap.right) pick = gap.right - 1;
    kept[pick] = 1;
    ++used;
    gaps.push(HistoryGap{archive[pick].tick - archive[gap.left].tick, gap.left, pick});
    gaps.push(HistoryGap{archive[gap.right].tick - archive[pick].tick, pick, gap.right});
  }
  std::vector<EntityHistoryCheckpoint> reduced;
  reduced.reserve(used);
  for (std::size_t index = 0; index < archive.size(); ++index) {
    if (kept[index]) reduced.push_back(std::move(archive[index]));
  }
  archive = std::move(reduced);
}

std::shared_ptr<const ArchivedEntityStates> writeArchivedDeltas(const DemoNetworkSummary& summary) {
  ArchiveWriter writer;
  for (const auto& packet : summary.entityHistoryPackets) {
    if (packet.packetOrdinal == summary.entityHistoryCheckpoints.front().packetOrdinal
        || packet.eventCount == 0) continue;
    for (std::size_t i = packet.firstEvent; i < packet.firstEvent + packet.eventCount; ++i) {
      const auto& event = summary.entityHistoryEvents[i];
      const std::uint8_t flags = (event.removed ? 1u : 0u) | (event.dormant ? 2u : 0u)
          | (event.fullState ? 4u : 0u);
      if (!writer.write(&packet.tick, sizeof(packet.tick))
          || !writer.write(&event.entityIndex, sizeof(event.entityIndex))
          || !writer.write(&flags, sizeof(flags))) return {};
      if (event.removed || event.dormant) continue;
      if (event.fullState) {
        if (!writeArchiveState(writer, event.state)) return {};
        continue;
      }
      const auto changes = static_cast<std::uint32_t>(event.changes.size());
      if (!writer.write(&event.classId, sizeof(event.classId))
          || !writer.write(&changes, sizeof(changes))) return {};
      for (const auto& change : event.changes) {
        if (!writer.write(&change.propIndex, sizeof(change.propIndex))
            || !writeArchiveProperty(writer, change.value)) return {};
      }
    }
  }
  // An empty stream still needs a file to distinguish it from a failed write.
  const std::int32_t endTick = -1;
  if (!writer.write(&endTick, sizeof(endTick))) return {};
  return writeArchiveFile(writer);
}

bool readArchivedDelta(ArchiveReader& reader, EntityHistoryEvent& event) {
  std::uint8_t flags = 0;
  if (!reader.read(&event.entityIndex, sizeof(event.entityIndex))
      || event.entityIndex >= 2048u || !reader.read(&flags, sizeof(flags))) return false;
  event.removed = (flags & 1u) != 0;
  event.dormant = (flags & 2u) != 0;
  event.fullState = (flags & 4u) != 0;
  if (!event.removed && !event.dormant) {
    if (event.fullState) {
      if (!readArchiveState(reader, event.state)) return false;
    } else {
      std::uint32_t changes = 0;
      if (!reader.read(&event.classId, sizeof(event.classId))
          || !reader.read(&changes, sizeof(changes))
          || changes > reader.remaining / (sizeof(std::uint32_t) + kArchivePropertyHeaderBytes)) return false;
      event.changes.resize(changes);
      for (auto& change : event.changes) {
        if (!reader.read(&change.propIndex, sizeof(change.propIndex))
            || !readArchiveProperty(reader, change.value)) return false;
      }
    }
  }
  return true;
}

void retainArchivedHistory(DemoNetworkSummary& summary, std::int32_t endTick) {
  if (!summary.entityHistoryLimits.archiveOnDisk || !summary.entityHistoryLimits.retainArchivedDeltas || summary.entityHistoryCheckpoints.empty()) return;
  auto& base = summary.entityHistoryCheckpoints.front();
  if (endTick < base.tick) return;
  const auto deltas = writeArchivedDeltas(summary);
  if (deltas && !base.diskStates) base.diskStates = writeArchivedStates(base);
  if (!deltas || !base.diskStates) {
    ++summary.entityArchiveDiskFallbacks;
    return;
  }
  releaseCheckpointStates(base);
  if (!summary.archivedEntityStateCache) {
    summary.archivedEntityStateCache = std::make_shared<ArchivedEntityStateCache>();
  }
  ++summary.entityArchiveDiskWrites;
  summary.archivedEntityHistory.push_back({base, endTick, deltas});
}

std::string_view renderPropertyName(std::string_view name) {
  const auto dot = name.find_last_of('.');
  return dot == std::string_view::npos ? name : name.substr(dot + 1);
}

void captureRenderTrackRows(DemoNetworkSummary& summary, std::int32_t tick,
    bool reset, const std::vector<EntityHistoryEvent>& events) {
  if (!summary.captureRenderTrack || tick < 0 || summary.renderTrackLimitTick >= 0
      || !summary.renderTrackOrdered) return;
  if (tick < summary.renderTrackLastTick) {
    summary.renderTrackOrdered = false;
    return;
  }
  summary.renderTrackLastTick = tick;
  constexpr std::size_t maxRows = (32u * 1024u * 1024u) / sizeof(RenderTrackSample);
  const auto append = [&](std::uint16_t slot, const RenderTrackSample& sample) {
    if (summary.renderTrackLimitTick >= 0) return;
    auto found = summary.renderTrack.find(slot);
    if (sample.classId < 0 && found == summary.renderTrack.end()) return;
    auto& rows = summary.renderTrack[slot];
    if (!rows.empty()) {
      auto& previous = rows.back();
      if (previous.tick == tick) {
        previous = sample;
        return;
      }
      if (previous.classId == sample.classId && previous.modelIndex == sample.modelIndex
          && previous.sequence == sample.sequence && previous.effects == sample.effects
          && previous.hasCycle == sample.hasCycle && previous.hasPlaybackRate == sample.hasPlaybackRate
          && std::memcmp(&previous.cycle, &sample.cycle, sizeof(float)) == 0
          && std::memcmp(&previous.playbackRate, &sample.playbackRate, sizeof(float)) == 0) return;
    }
    if (summary.renderTrackRows == maxRows) {
      summary.renderTrackLimitTick = tick;
      return;
    }
    rows.push_back(sample);
    ++summary.renderTrackRows;
  };
  const auto captureSlot = [&](std::uint16_t slot) {
    RenderTrackSample sample{tick};
    if (slot < summary.entityStates.size()) {
      const auto& state = summary.entityStates[slot];
      const EntityPropertyValue* model = nullptr;
      const EntityPropertyValue* sequence = nullptr;
      const EntityPropertyValue* cycle = nullptr;
      const EntityPropertyValue* rate = nullptr;
      const EntityPropertyValue* effects = nullptr;
      bool ambiguous = false;
      for (const auto& property : state.properties) {
        const auto name = renderPropertyName(property.first);
        auto** field = name == "m_nModelIndex" ? &model
          : name == "m_nSequence" ? &sequence : name == "m_flCycle" ? &cycle
          : name == "m_flPlaybackRate" ? &rate : name == "m_fEffects" ? &effects : nullptr;
        if (!field) continue;
        if (*field) { ambiguous = true; break; }
        *field = &property.second;
      }
      if (!ambiguous && state.classId >= 0 && model && model->type == SendPropType::Int
          && model->intValue > 0 && model->intValue <= 0xffff
          && (!sequence || (sequence->type == SendPropType::Int
                    && sequence->intValue >= INT32_MIN && sequence->intValue <= INT32_MAX))
          && (!cycle || cycle->type == SendPropType::Float)
          && (!rate || rate->type == SendPropType::Float)
          && (!effects || (effects->type == SendPropType::Int
                    && effects->intValue >= 0 && effects->intValue <= UINT32_MAX))) {
        sample.classId = state.classId;
        sample.modelIndex = static_cast<std::int32_t>(model->intValue);
        if (sequence) sample.sequence = static_cast<std::int32_t>(sequence->intValue);
        if (cycle) { sample.hasCycle = true; sample.cycle = cycle->x; }
        if (rate) { sample.hasPlaybackRate = true; sample.playbackRate = rate->x; }
        if (effects) sample.effects = static_cast<std::uint32_t>(effects->intValue);
      }
    }
    append(slot, sample);
  };

  if (reset) {
    for (const auto& entry : summary.renderTrack) {
      if (entry.first >= summary.entityStates.size()) append(entry.first, RenderTrackSample{tick});
    }
    for (std::uint16_t slot = 0; slot < summary.entityStates.size() && slot < 2048; ++slot) {
      captureSlot(slot);
    }
    return;
  }
  std::array<bool, 2048> sampled{};
  for (const auto& event : events) {
    const auto slot = event.entityIndex;
    if (slot >= sampled.size() || sampled[slot]) continue;
    if (event.dormant || event.removed) {
      append(slot, RenderTrackSample{tick});
      continue;
    }
    const auto* table = event.classId >= 0
      ? tableForClass(summary, static_cast<std::uint32_t>(event.classId)) : nullptr;
    if (!event.fullState && table && summary.renderTrack.count(slot) &&
        std::none_of(event.changes.begin(), event.changes.end(), [&](const EntityPropChange& change) {
          if (change.propIndex >= table->flattenedProps.size()) return true;
          const auto name = renderPropertyName(table->flattenedProps[change.propIndex].name);
          return name == "m_nModelIndex" || name == "m_nSequence" || name == "m_flCycle"
            || name == "m_flPlaybackRate" || name == "m_fEffects";
        })) continue;
    sampled[slot] = true;
    captureSlot(slot);
  }
}

void appendEntityHistory(DemoNetworkSummary& summary, std::int32_t tick, bool isDelta,
                         std::int32_t deltaFrom, std::vector<EntityHistoryEvent>&& events) {
  // T-28: every packet that reaches the decoder moves the stream's high-water mark,
  // including the ones this function is about to refuse (a delta during a gap is
  // still a tick the demo contains). The query path needs it to tell "past the end
  // of the recording" from "inside it but between retained snapshots".
  if (tick > summary.entityHistoryLastTick) summary.entityHistoryLastTick = tick;
  const std::size_t maxEvents = std::max<std::size_t>(1, summary.entityHistoryLimits.maxEvents);
  const std::size_t maxCheckpoints = std::max<std::size_t>(1, summary.entityHistoryLimits.maxCheckpoints);
  const std::size_t stride = std::max<std::size_t>(1, summary.entityHistoryLimits.checkpointStride);
  const std::size_t archiveMax = std::max<std::size_t>(2, summary.entityHistoryLimits.archiveMax);
  bool recoveredFromGap = false;
  if (summary.entityHistoryHasGap) {
    // PARSE-2: source keeps summary.entityStates live across incomplete packets,
    // so the next complete packet (even when delta-encoded) re-establishes a
    // live history checkpoint instead of dropping all subsequent packets.
    summary.entityHistoryHasGap = false;
    recoveredFromGap = true;
  }
  std::uint32_t packetOrdinal = static_cast<std::uint32_t>(summary.entityHistoryPackets.size());
  if (summary.entityHistoryEvents.size() + events.size() > maxEvents ||
      (packetOrdinal > 0 && packetOrdinal % stride == 0 &&
       summary.entityHistoryCheckpoints.size() >= maxCheckpoints)) {
    // The live entity table already contains the state after this packet. Keep
    // the checkpoints we are about to drop so a tick anywhere in the demo can
    // resolve to the newest retained snapshot. The open window still replays
    // its own events exactly. Ticks between archived snapshots are Checkpoint,
    // not a second full event log.
    ++summary.entityHistoryDroppedPackets;
    ++summary.entityHistoryFlushes;
    retainArchivedHistory(summary, tick - 1);
    summary.entityHistoryArchive.insert(summary.entityHistoryArchive.end(),
        std::make_move_iterator(summary.entityHistoryCheckpoints.begin()),
        std::make_move_iterator(summary.entityHistoryCheckpoints.end()));
    thinHistoryArchive(summary.entityHistoryArchive, archiveMax);
    if (summary.entityHistoryLimits.archiveOnDisk) {
      if (!summary.archivedEntityStateCache) {
        summary.archivedEntityStateCache = std::make_shared<ArchivedEntityStateCache>();
      }
      for (auto& checkpoint : summary.entityHistoryArchive) {
        if (checkpoint.diskStates || (checkpoint.states.empty() && checkpoint.sharedStates.empty())) continue;
        const auto t0 = g_entProf.enabled ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        checkpoint.diskStates = writeArchivedStates(checkpoint);
        if (g_entProf.enabled) {
          g_entProf.archiveDiskMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        }
        if (checkpoint.diskStates) {
          releaseCheckpointStates(checkpoint);
          ++summary.entityArchiveDiskWrites;
        } else {
          ++summary.entityArchiveDiskFallbacks;
        }
      }
    }
    summary.entityHistoryEvents.clear();
    summary.entityHistoryPackets.clear();
    summary.entityHistoryCheckpoints.clear();
    packetOrdinal = 0;
    // The checkpoint for this packet is pushed by the rule below, which fires on
    // packetOrdinal == 0. Pushing one here as well put two checkpoints on the same
    // tick (bagel: every duplicate pair in the archive tick list, e.g. 56489
    // 56489 and 124508 124508), spending half the archive budget on a copy of a
    // tick that was already represented.
  }
  const std::size_t firstEvent = summary.entityHistoryEvents.size();
  for (auto& event : events) event.packetOrdinal = packetOrdinal;
  if (isDelta && !recoveredFromGap) {
    const auto base = std::lower_bound(
        summary.entityHistoryPackets.begin(), summary.entityHistoryPackets.end(),
        deltaFrom,
        [](const EntityHistoryPacket& packet, std::int32_t tick) {
          return packet.tick < tick;
        });
    if (base == summary.entityHistoryPackets.end() || base->tick != deltaFrom) {
      ++summary.entityHistoryDeltaBaseMisses;
    }
  }
  captureRenderTrackRows(summary, tick, !isDelta, events);
  summary.entityHistoryEvents.insert(summary.entityHistoryEvents.end(),
                                     std::make_move_iterator(events.begin()),
                                     std::make_move_iterator(events.end()));
  summary.entityHistoryPackets.push_back({tick, deltaFrom, packetOrdinal, firstEvent,
                                           events.size(), isDelta});
  if (summary.entityHistoryCheckpoints.empty() ||
      packetOrdinal % stride == 0) {
    const auto t0 = g_entProf.enabled ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    EntityHistoryCheckpoint checkpoint{tick, packetOrdinal, summary.entityClassByIndex,
        {}, summary.entityDormant, {}, {}};
    if (summary.entityHistoryLimits.archiveOnDisk && summary.entityHistoryLimits.retainArchivedDeltas) {
      const std::size_t slotCount = summary.entityStates.size();
      const auto& checkpoints = summary.entityHistoryCheckpoints;
      if (!checkpoints.empty()) {
        const auto& previous = checkpoints.back();
        checkpoint.sharedStates = previous.sharedStates;
        // The previous snapshot already includes its own packet. Invalidate
        // only slots whose data was written after that snapshot.
        const auto& previousPacket = summary.entityHistoryPackets[previous.packetOrdinal];
        const std::size_t begin = previousPacket.firstEvent + previousPacket.eventCount;
        for (std::size_t i = begin; i < summary.entityHistoryEvents.size(); ++i) {
          const auto& event = summary.entityHistoryEvents[i];
          if (!event.dormant && event.entityIndex < checkpoint.sharedStates.size()) {
            checkpoint.sharedStates[event.entityIndex].reset();
          }
        }
      }
      checkpoint.sharedStates.resize(slotCount);
      for (std::size_t slot = 0; slot < slotCount; ++slot) {
        const auto& state = summary.entityStates[slot];
        if (!checkpoint.sharedStates[slot] && (state.classId >= 0 || !state.properties.empty())) {
          checkpoint.sharedStates[slot] = std::make_shared<const EntityState>(state);
        }
      }
    } else {
      checkpoint.states = summary.entityStates;
    }
    summary.entityHistoryCheckpoints.push_back(std::move(checkpoint));
    if (g_entProf.enabled) {
      g_entProf.checkpointPushMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
  }
}
std::uint32_t readProjectileInt(const EntityState& state, const char* name) {
  const auto* value = findPropertyCandidate(state, name);
  return value && value->type == SendPropType::Int && value->intValue >= 0
      && value->intValue <= UINT32_MAX ? static_cast<std::uint32_t>(value->intValue) : 0u;
}

void appendProjectileModel(DemoNetworkSummary& summary, std::uint16_t slot,
    ProjectileModelSample sample) {
  if (summary.projectileModelLimitTick >= 0) return;
  const auto found = summary.projectileModels.find(slot);
  if (found == summary.projectileModels.end() && sample.modelIndex == 0) return;
  auto& rows = summary.projectileModels[slot];
  if (!rows.empty()) {
    const auto& last = rows.back();
    if (sample.tick < last.tick) return;
    if (last.modelIndex > 0 && sample.modelIndex > 0 && last.classId == sample.classId) {
      sample.spawnTick = last.spawnTick;
    }
    if (sample.modelIndex == last.modelIndex && sample.skin == last.skin
        && sample.body == last.body && sample.classId == last.classId
        && sample.spawnTick == last.spawnTick && sample.hideSeconds == last.hideSeconds
        && sample.matrix == last.matrix) return;
    if (sample.tick == last.tick) {
      rows.back() = sample;
      return;
    }
  }
  constexpr std::size_t maxRows = 131072;
  if (summary.projectileModelRows >= maxRows) {
    summary.projectileModelLimitTick = sample.tick;
    return;
  }
  rows.push_back(sample);
  ++summary.projectileModelRows;
}

float projectileClientHideSeconds(const std::string& className) {
  if (className == "CTFProjectile_Rocket"
      || className == "CTFProjectile_SentryRocket"
      || className == "CTFProjectile_EnergyBall") {
    return 0.2f;
  }
  return 0.1f;
}

void captureProjectileModels(DemoNetworkSummary& summary, std::int32_t tick,
    const std::vector<EntityHistoryEvent>& events, bool reset) {
  if (!summary.captureProjectileModels || tick < 0 || summary.projectileModelLimitTick >= 0) return;
  if (reset) {
    for (auto& entry : summary.projectileModels) {
      appendProjectileModel(summary, entry.first, ProjectileModelSample{tick});
    }
  }
  if (summary.projectileTrackClassMask.size() != summary.serverClassSchemas.size()) {
    summary.projectileTrackClassMask.assign(summary.serverClassSchemas.size(), 0);
    for (const auto& schema : summary.serverClassSchemas) {
      if (schema.id >= summary.projectileTrackClassMask.size()) continue;
      summary.projectileTrackClassMask[schema.id] = isProjectileTrackClass(schema.name) ? 1 : 0;
    }
  }
  for (const auto& event : events) {
    ProjectileModelSample sample{tick};
    const auto slot = event.entityIndex;
    if (!event.removed && !event.dormant && slot < summary.entityStates.size()) {
      const auto& state = summary.entityStates[slot];
      const auto classIndex = static_cast<std::size_t>(state.classId);
      if (classIndex < summary.projectileTrackClassMask.size()
          && summary.projectileTrackClassMask[classIndex]
          && (readProjectileInt(state, "m_fEffects") & 0x20u) == 0) {
        const auto modelIndex = readProjectileInt(state, "m_nModelIndex");
        std::string reason;
        if (modelIndex > 0 && modelIndex <= UINT16_MAX
            && resolveEntityWorldMatrix(summary.entityStates, slot, sample.matrix, reason)) {
          sample.spawnTick = tick;
          sample.classId = state.classId;
          sample.modelIndex = static_cast<std::uint16_t>(modelIndex);
          sample.skin = readProjectileInt(state, "m_nSkin");
          sample.body = readProjectileInt(state, "m_nBody");
          sample.hideSeconds = projectileClientHideSeconds(
            summary.serverClassSchemas[classIndex].name);
          summary.projectileModelIndices.insert(sample.modelIndex);
        }
      }
    }
    if (sample.modelIndex == 0) sample.matrix = {};
    appendProjectileModel(summary, slot, sample);
  }
}

void captureViewModelSequenceChanges(DemoNetworkSummary& summary, std::int32_t tick,
    const std::vector<EntityHistoryEvent>& events, bool reset) {
  if (!summary.captureViewModelSequences || tick < 0 || summary.viewModelSequenceLimitTick >= 0) return;
  const auto append = [&](std::uint16_t slot, const ViewModelSequenceSample& sample) {
    auto& rows = summary.viewModelSequences[slot];
    if (!rows.empty()) {
      const auto& previous = rows.back();
      if (tick < previous.tick) return;
      if (tick == previous.tick) { rows.back() = sample; return; }
      if (sample.owner == previous.owner && sample.weapon == previous.weapon
          && sample.model == previous.model && sample.sequence == previous.sequence
          && sample.weaponModel == previous.weaponModel && sample.weaponClass == previous.weaponClass
          && sample.viewModelIndex == previous.viewModelIndex && sample.hidden == previous.hidden
          && sample.startTick == previous.startTick && sample.hasCycle == previous.hasCycle
          && sample.cycle == previous.cycle && sample.hasPlaybackRate == previous.hasPlaybackRate
          && sample.playbackRate == previous.playbackRate) return;
    }
    constexpr std::size_t maxRows = 65536;
    if (summary.viewModelSequenceRows >= maxRows) {
      summary.viewModelSequenceLimitTick = tick;
      return;
    }
    rows.push_back(sample);
    ++summary.viewModelSequenceRows;
  };
  if (reset) {
    for (const auto& entry : summary.viewModelSequences) {
      append(entry.first, ViewModelSequenceSample{tick});
    }
  }
  for (const auto& event : events) {
    if (summary.viewModelSequenceLimitTick >= 0) break;
    const auto slot = event.entityIndex;
    const bool tracked = summary.viewModelSequences.count(slot) != 0;
    ViewModelSequenceSample sample{tick};
    if (!event.removed && !event.dormant && slot < summary.entityStates.size()) {
      const auto& state = summary.entityStates[slot];
      const auto classIndex = static_cast<std::size_t>(state.classId);
      if (classIndex < summary.serverClassSchemas.size()
          && summary.serverClassSchemas[classIndex].name.find("ViewModel") != std::string::npos) {
        const auto read = [&](const char* name) {
          return findPropertyCandidate(state, name);
        };
        const auto* sequence = read("m_nSequence");
        if (sequence && sequence->type == SendPropType::Int) {
          sample.sequence = static_cast<std::int32_t>(sequence->intValue);
          const auto* parity = read("m_nAnimationParity");
          const auto* newParity = read("m_nNewSequenceParity");
          const auto* weaponProp = read("m_hWeapon");
          const auto* modelProp = read("m_nModelIndex");
          sample.startTick = std::max({
            sequence->lastWriteTick,
            parity ? parity->lastWriteTick : -1,
            newParity ? newParity->lastWriteTick : -1,
            weaponProp ? weaponProp->lastWriteTick : -1,
            modelProp ? modelProp->lastWriteTick : -1
          });
          sample.owner = readProjectileInt(state, "m_hOwner");
          sample.weapon = readProjectileInt(state, "m_hWeapon");
          sample.model = readProjectileInt(state, "m_nModelIndex");
          sample.viewModelIndex = static_cast<std::uint8_t>(readProjectileInt(state, "m_nViewModelIndex"));
          constexpr std::uint32_t kNoDraw = 0x20u;  // EF_NODRAW
          sample.hidden = (readProjectileInt(state, "m_fEffects") & kNoDraw) != 0;
          const auto weaponSlot = static_cast<std::size_t>(sample.weapon & 0x7ffu);
          if (sample.weapon != 0 && weaponSlot != 0x7ffu && weaponSlot < summary.entityStates.size()) {
            const auto& weaponState = summary.entityStates[weaponSlot];
            sample.weaponClass = weaponState.classId;
            if (sample.weaponClass >= 0) {
              sample.weaponModel = readProjectileInt(weaponState, "m_iWorldModelIndex");
            }
          }
          const auto* rate = read("m_flPlaybackRate");
          if (rate && rate->type == SendPropType::Float) {
            sample.hasPlaybackRate = true;
            sample.playbackRate = rate->x;
          }
          const auto* cycle = read("m_flCycle");
          if (cycle && cycle->type == SendPropType::Float) {
            sample.hasCycle = true;
            sample.cycle = cycle->x;
          }
        }
      }
    }
    if (tracked || sample.sequence >= 0) append(slot, sample);
  }
}

void capturePlayerStance(DemoNetworkSummary& summary, std::int32_t tick,
    const std::vector<EntityHistoryEvent>& events, bool reset) {
  if (!summary.capturePlayerStance || tick < 0 || summary.playerStanceLimitTick >= 0) return;
  const auto append = [&](std::vector<PlayerStanceSample>& rows, PlayerStanceSample sample) {
    if (!rows.empty()) {
      const auto& last = rows.back();
      if (tick < last.tick) return;
      if (tick == last.tick) {
        rows.back() = sample;
        return;
      }
      if (last.lifetime == sample.lifetime && last.known == sample.known
          && last.crouched == sample.crouched && last.eyeOffsetZ == sample.eyeOffsetZ) return;
    }
    constexpr std::size_t maxRows = 131072;
    if (summary.playerStanceRows >= maxRows) {
      summary.playerStanceLimitTick = tick;
      return;
    }
    rows.push_back(sample);
    ++summary.playerStanceRows;
  };
  if (reset) {
    for (auto& entry : summary.playerStance) append(entry.second, {tick});
  }
  for (const auto& event : events) {
    if (summary.playerStanceLimitTick >= 0) return;
    const auto slot = event.entityIndex;
    if (slot >= summary.entityStates.size()) continue;
    const auto& state = summary.entityStates[slot];
    const auto classIndex = static_cast<std::size_t>(state.classId);
    const bool player = classIndex < summary.serverClassSchemas.size()
      && summary.serverClassSchemas[classIndex].name == "CTFPlayer";
    auto found = summary.playerStance.find(slot);
    if (event.removed || event.dormant || !player) {
      if (found != summary.playerStance.end()) append(found->second, {tick});
      continue;
    }
    if (!event.fullState && !reset && found != summary.playerStance.end()) {
      const auto* table = tableForClass(summary, static_cast<std::uint32_t>(state.classId));
      if (table && std::none_of(event.changes.begin(), event.changes.end(),
          [&](const EntityPropChange& change) {
            if (change.propIndex >= table->flattenedProps.size()) return true;
            const auto& name = table->flattenedProps[change.propIndex].name;
            return name == "m_fFlags" || name == "m_bDucked" || name == "m_bDucking"
                || name == "m_flDucktime" || name == "m_vecViewOffset[2]";
          })) continue;
    }
    auto& rows = summary.playerStance[slot];
    const EntityPropertyValue* eyeOffset = nullptr;
    const auto fields = EntityFieldCache::pack(state, &eyeOffset);
    const bool known = fields.hasFlags || fields.hasDucked || fields.hasDucking || fields.hasDucktime;
    const bool crouched = (fields.hasFlags && (fields.flags & 0x2) != 0)
      || (fields.hasDucked && fields.ducked) || (fields.hasDucking && fields.ducking)
      || (fields.hasDucktime && fields.ducktime > 0.0f);
    const std::int32_t lifetime = rows.empty() || rows.back().lifetime < 0
      || event.fullState || reset ? tick : rows.back().lifetime;
    float height = 0.0f;
    std::int32_t heightTick = -1;
    if (eyeOffset) {
      const float z = eyeOffset->type == SendPropType::Int
        ? static_cast<float>(eyeOffset->intValue) : eyeOffset->x;
      if (std::isfinite(z) && z > 0.0f && z <= 300.0f) {
        height = z;
        heightTick = eyeOffset->lastWriteTick;
      }
    }
    append(rows, {tick, lifetime, known, crouched, height, heightTick});
  }
}

void capturePlayerVisibility(DemoNetworkSummary& summary, std::int32_t tick,
    const std::vector<EntityHistoryEvent>& events, bool reset) {
  if (!summary.capturePlayerVisibility || tick < 0 || summary.playerVisibilityLimitTick >= 0) return;
  const auto append = [&](std::uint16_t slot, PlayerVisibility visibility, bool zoomed = false) {
    if (summary.playerVisibilityLimitTick >= 0) return;
    auto& rows = summary.playerVisibility[slot];
    if (!rows.empty()) {
      if (tick < rows.back().tick) return;
      if (visibility == rows.back().visibility && zoomed == rows.back().zoomed) return;
      if (tick == rows.back().tick) {
        rows.back() = {tick, visibility, zoomed};
        return;
      }
    }
    constexpr std::size_t maxRows = 65536;
    if (summary.playerVisibilityRows >= maxRows) {
      summary.playerVisibilityLimitTick = tick;
      return;
    }
    rows.push_back({tick, visibility, zoomed});
    ++summary.playerVisibilityRows;
  };
  if (reset) {
    for (const auto& entry : summary.playerVisibility) append(entry.first, PlayerVisibility::Hidden);
  }
  for (const auto& event : events) {
    const auto slot = event.entityIndex;
    if (event.dormant || slot >= summary.entityStates.size()) continue;
    const auto& state = summary.entityStates[slot];
    const auto classIndex = static_cast<std::size_t>(state.classId);
    if (event.removed || classIndex >= summary.serverClassSchemas.size()
        || summary.serverClassSchemas[classIndex].name != "CTFPlayer") {
      if (summary.playerVisibility.count(slot)) append(slot, PlayerVisibility::Hidden);
      continue;
    }
    if (!reset && !event.fullState && summary.playerVisibility.count(slot)) {
      const auto* table = tableForClass(summary, static_cast<std::uint32_t>(state.classId));
      if (table && std::none_of(event.changes.begin(), event.changes.end(),
          [&](const EntityPropChange& change) {
            if (change.propIndex >= table->flattenedProps.size()) return true;
            const auto& name = table->flattenedProps[change.propIndex].name;
            return name == "m_lifeState" || name == "m_iHealth" || name == "m_nPlayerCond"
                || name == "_condition_bits";
          })) continue;
    }
    const auto read = [&state](const char* name, std::int64_t& result) {
      const auto* value = findPropertyCandidate(state, name);
      if (!value || value->type != SendPropType::Int) return false;
      result = value->intValue;
      return true;
    };
    std::int64_t life = 0;
    std::int64_t health = 0;
    const bool hasLife = read("m_lifeState", life);
    const bool hasHealth = read("m_iHealth", health);
    std::int64_t conditions = 0;
    std::int64_t conditionList = 0;
    const bool hasConditions = read("m_nPlayerCond", conditions);
    const bool hasConditionList = read("_condition_bits", conditionList);
    if (hasLife || hasHealth || hasConditions || hasConditionList) {
      const bool hidden = (hasLife && life != 0) || (hasHealth && health <= 0);
      const auto visibility = hidden ? PlayerVisibility::Hidden
        : (hasLife || hasHealth ? PlayerVisibility::Alive : PlayerVisibility::Unknown);
      constexpr std::int64_t kZoomed = 1 << 1;  // TF_COND_ZOOMED
      append(slot, visibility, !hidden && ((conditions | conditionList) & kZoomed) != 0);
    }
  }
}
} // namespace

const RenderTrackSample* queryRenderTrack(const DemoNetworkSummary& summary,
    std::uint16_t slot, std::int32_t tick, std::int32_t classId) {
  if (classId < 0 || tick < 0 || !summary.renderTrackOrdered || tick > summary.renderTrackLastTick
      || (summary.renderTrackLimitTick >= 0 && tick >= summary.renderTrackLimitTick)) return nullptr;
  const auto found = summary.renderTrack.find(slot);
  if (found == summary.renderTrack.end()) return nullptr;
  const auto& rows = found->second;
  const auto after = std::upper_bound(rows.begin(), rows.end(), tick,
      [](std::int32_t target, const RenderTrackSample& row) { return target < row.tick; });
  if (after == rows.begin()) return nullptr;
  const auto& row = *std::prev(after);
  return row.classId == classId ? &row : nullptr;
}

const PlayerStanceSample* queryPlayerStance(const DemoNetworkSummary& summary,
    std::uint16_t slot, std::int32_t snapshotTick, std::int32_t sceneTick) {
  if (snapshotTick < 0 || sceneTick < snapshotTick
      || (summary.entityHistoryLastTick >= 0 && sceneTick > summary.entityHistoryLastTick)
      || (summary.playerStanceLimitTick >= 0 && sceneTick >= summary.playerStanceLimitTick)) return nullptr;
  const auto found = summary.playerStance.find(slot);
  if (found == summary.playerStance.end()) return nullptr;
  const auto& rows = found->second;
  const auto after = std::upper_bound(rows.begin(), rows.end(), sceneTick,
      [](std::int32_t tick, const PlayerStanceSample& row) { return tick < row.tick; });
  if (after == rows.begin()) return nullptr;
  const auto& row = *std::prev(after);
  return row.lifetime >= 0 && row.lifetime <= snapshotTick ? &row : nullptr;
}

bool readPacketEntities(MessageBits& bits, DemoNetworkSummary& summary, std::int32_t packetTick) {
  // N12-C: this packet carries svc_PacketEntities, so the live table may be
  // half-updated until it finishes. Recorded at entry rather than at the
  // successful return so the stamp can tell "this packet carried none at all"
  // (the live table still describes this tick) from "one that did not finish"
  // (it does not, and reading it would describe a half-applied update).
  summary.cameraCaptureSeen = true;
  std::uint32_t maxEntries = 0, isDelta = 0, deltaFrom = 0, baseline = 0, updatedEntries = 0, payloadBits = 0, updateBaseline = 0;
  if (!bits.read(11, maxEntries) || !bits.read(1, isDelta)) return false;
  if (isDelta && !bits.read(32, deltaFrom)) return false;
  if (!bits.read(1, baseline) || !bits.read(11, updatedEntries) || !bits.read(20, payloadBits) || !bits.read(1, updateBaseline)) return false;
  if (updatedEntries > maxEntries || maxEntries > 2048u) return false;
  if (summary.firstPacketEntitiesTick < 0) { summary.firstPacketEntitiesTick = packetTick; summary.firstPacketEntitiesMaxEntries = static_cast<std::int32_t>(maxEntries); summary.firstPacketEntitiesUpdatedEntries = static_cast<std::int32_t>(updatedEntries); summary.firstPacketEntitiesPayloadBits = static_cast<std::int32_t>(payloadBits); summary.firstPacketEntitiesDelta = static_cast<std::int32_t>(isDelta); }
  if (payloadBits > bits.remaining()) return false;
  const std::size_t payloadEnd = bits.remaining() - payloadBits;
  bits.setMinimumRemaining(payloadEnd);
  // D-29: the two per-entity baseline slots are indexed by entity slot, like the
  // live table and like Source's m_pEntityBaselines[2][MAX_EDICTS]
  // ([S] engine/baseclientstate.cpp:1633-1641). Allocate them on first use so a
  // fixture can call this function on a default-constructed summary.
  if (summary.entityBaselineSlots[0].size() < 2048u) {
    summary.entityBaselineSlots[0].resize(2048u);
  }
  if (summary.entityBaselineSlots[1].size() < 2048u) {
    summary.entityBaselineSlots[1].resize(2048u);
  }
  if (updateBaseline != 0) ++summary.entityBaselineUpdatePackets;
  const bool deltaBaseUnavailable = isDelta != 0 &&
      (summary.entityHistoryHasGap ||
       summary.entityHistoryPackets.empty() ||
       [&summary, deltaFrom] {
         const auto base = std::lower_bound(
             summary.entityHistoryPackets.begin(), summary.entityHistoryPackets.end(),
             static_cast<std::int32_t>(deltaFrom),
             [](const EntityHistoryPacket& packet, std::int32_t tick) {
               return packet.tick < tick;
             });
         return base == summary.entityHistoryPackets.end()
             || base->tick != static_cast<std::int32_t>(deltaFrom);
       }());
  if (isDelta) {
    ++summary.packetEntityDeltaCount;
    if (summary.firstPacketEntitiesDeltaTick < 0) {
      summary.firstPacketEntitiesDeltaTick = packetTick;
      summary.firstPacketEntitiesDeltaFrom = static_cast<std::int32_t>(deltaFrom);
    }
    if (deltaBaseUnavailable) {
      ++summary.packetEntityDeltaBaseUnavailableCount;
      if (summary.firstPacketEntitiesUnavailableTick < 0) {
        summary.firstPacketEntitiesUnavailableTick = packetTick;
        summary.firstPacketEntitiesUnavailableFrom = static_cast<std::int32_t>(deltaFrom);
      }
    }
  }
  std::int32_t lastEntity = -1;
  bool entityUpdatesComplete = true;
  std::vector<EntityHistoryEvent> historyEvents;
  // D-29: entities that took the EnterPVS path in this packet, with the state the
  // alternate baseline slot must receive. Only these are merged into that slot;
  // every other entry is the pure copy of the used slot (see the update block
  // after the decode).
  std::vector<std::pair<std::uint16_t, EntityState>> baselineEnterStates;
  const bool profEnt = g_entProf.enabled;
  const auto elapsedMs = [](const std::chrono::steady_clock::time_point& t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  };
  for (std::uint32_t i = 0; i < updatedEntries; ++i) {
    const auto updStart = profEnt ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    const std::size_t updateBitOffset = bits.offsetBits();
    std::uint32_t diff = 0, updateType = 0;
    if (!bits.readBitVar(diff) || !bits.read(2, updateType)) { ++summary.packetEntityDecodeFailures; ++summary.entityUpdateHeaderFailures; entityUpdatesComplete = false; break; }
    lastEntity += static_cast<std::int32_t>(diff) + 1;
    ++summary.packetEntityHeaderUpdates;
    if (updateType == 0) {
      if (summary.firstPacketEntitiesPreserveTick < 0) {
        summary.firstPacketEntitiesPreserveTick = packetTick;
        summary.firstPacketEntitiesFirstUpdateBit = static_cast<std::int64_t>(updateBitOffset);
        summary.firstPacketEntitiesFirstDiff = static_cast<std::int32_t>(diff);
      }
      ++summary.packetEntityPreserveCount;
      if (lastEntity < 0 || lastEntity >= 2048 || static_cast<std::size_t>(lastEntity) >= summary.entityClassByIndex.size() || summary.entityClassByIndex[static_cast<std::size_t>(lastEntity)] < 0) { ++summary.entityUnknownStateFailures; if (summary.firstEntityUnknownStateTick < 0) { summary.firstEntityUnknownStateTick = packetTick; summary.firstEntityUnknownStateEntity = lastEntity; summary.firstEntityUnknownStateUpdate = static_cast<std::int32_t>(updateType); summary.firstEntityUnknownStateMaxEntries = static_cast<std::int32_t>(maxEntries); summary.firstEntityUnknownStateUpdatedEntries = static_cast<std::int32_t>(updatedEntries); summary.firstEntityUnknownStatePayloadBits = static_cast<std::int32_t>(payloadBits); summary.firstEntityUnknownStateDiff = static_cast<std::int32_t>(diff); } entityUpdatesComplete = false; break; }
      const auto classId = static_cast<std::uint32_t>(summary.entityClassByIndex[static_cast<std::size_t>(lastEntity)]);
      const auto* table = tableForClass(summary, classId);
      // std::swap instead of copy-and-move-back. EntityState owns an
      // unordered_map with hundreds of entries, and this runs once per updated
      // entity -- 1.4M times for koth_bagel_rc13. The previous form made two
      // full copies of that map per update.
      auto& liveState = summary.entityStates[static_cast<std::size_t>(lastEntity)];
      EntityState candidate;
      std::swap(candidate, liveState);
      std::vector<EntityPropChange> changes;
      if (!readEntityPropUpdates(bits, table, candidate, &summary, packetTick, lastEntity, "preserve", &changes)) {
        std::swap(candidate, liveState);  // failure: restore the original state
        ++summary.packetEntityDecodeFailures; entityUpdatesComplete = false; break;
      }
      std::swap(candidate, liveState);
      historyEvents.push_back({packetTick, 0, static_cast<std::uint16_t>(lastEntity),
                               summary.entityClassByIndex[static_cast<std::size_t>(lastEntity)], false,
                               false, {}, std::move(changes)});
      // CA-01: dormancy bookkeeping is off unless the scan opted in (see
      // DemoNetworkSummary::entityDormantEnabled); disabled keeps 054fb628.
      if (summary.entityDormantEnabled) markEntityDormantResident(summary, lastEntity);
      markEntityTransformResident(summary, lastEntity);
      if (profEnt) g_entProf.preserveMs += elapsedMs(updStart);
    } else if (updateType == 1) {
      ++summary.packetEntityLeaveCount;
      // Leave means the entity left the PVS, not that it was destroyed. Keep
      // its class and last state so a later Preserve/Enter can resolve it.
      // Source notifies SHOULDTRANSMIT_END -> SetDormant(true)
      // (engine/cl_ents_parse.cpp:530-535, baseclientstate.cpp:243-275).
      // CA-01: the Leave record is the one place the dormancy patch adds a
      // history event. Disabled scans skip both the event and the bitmap write so
      // their history stays byte-identical to 054fb628; the leave counter above
      // is base bookkeeping and still runs.
      if (summary.entityDormantEnabled) {
        markEntityDormantDeparted(summary, lastEntity);
        if (lastEntity >= 0 && lastEntity < 2048) {
          const std::int32_t leaveClassId =
              static_cast<std::size_t>(lastEntity) < summary.entityClassByIndex.size()
                  ? summary.entityClassByIndex[static_cast<std::size_t>(lastEntity)]
                  : -1;
          historyEvents.push_back({packetTick, 0, static_cast<std::uint16_t>(lastEntity),
                                   leaveClassId, false, false, {}, {}, true});
        }
      }
      if (!summary.entityDormantEnabled && summary.captureProjectileModels
          && lastEntity >= 0 && lastEntity < 2048) {
        const auto slot = static_cast<std::uint16_t>(lastEntity);
        if (summary.projectileModels.count(slot)) {
          historyEvents.push_back({packetTick, 0, slot, -1, false, false, {}, {}, true});
        }
      }
      markEntityTransformDeparted(summary, lastEntity);
      if (summary.tickAuditCapture) summary.tickAuditCapture->resetMotionEntity(lastEntity);
      if (profEnt) g_entProf.leaveDelMs += elapsedMs(updStart);
    } else if (updateType == 3) {
      ++summary.packetEntityDeleteCount;
      if (summary.entityDormantEnabled) clearEntityDormantSlot(summary, lastEntity);
      clearEntityTransformSlot(summary, lastEntity);
      if (summary.tickAuditCapture) summary.tickAuditCapture->resetMotionEntity(lastEntity);
      if (lastEntity >= 0 && static_cast<std::size_t>(lastEntity) < summary.entityClassByIndex.size() && summary.entityClassByIndex[static_cast<std::size_t>(lastEntity)] >= 0) { summary.entityClassByIndex[static_cast<std::size_t>(lastEntity)] = -1; if (static_cast<std::size_t>(lastEntity) < summary.entityStates.size()) summary.entityStates[static_cast<std::size_t>(lastEntity)] = {}; if (summary.activeEntityCount > 0) --summary.activeEntityCount; }
      // T53: the lifetime in this slot has ended. Advancing here as well as on
      // Enter means a slot that is deleted and later re-enters is separated even
      // if the server reuses the index without a fresh Enter being observable.
      if (lastEntity >= 0 && lastEntity < 2048) {
        if (summary.projectileTrackSlotGeneration.size() < 2048u) {
          summary.projectileTrackSlotGeneration.resize(2048u, 0u);
        }
        ++summary.projectileTrackSlotGeneration[static_cast<std::size_t>(lastEntity)];
        // task-40: the counter above is the value at the END of the scan. Feeding
        // the same advance to the capture is what lets a tick inside the
        // recording be answered with the generation that was live then.
        recordWearableSlotGeneration(summary.wearableSlotCapture, packetTick,
                                     static_cast<std::uint32_t>(lastEntity),
                                     summary.projectileTrackSlotGeneration[static_cast<std::size_t>(lastEntity)]);
      }
      if (lastEntity >= 0 && lastEntity < 2048) historyEvents.push_back({packetTick, 0, static_cast<std::uint16_t>(lastEntity), -1, true, false, {}, {}});
      if (profEnt) g_entProf.leaveDelMs += elapsedMs(updStart);
    } else if (updateType == 2) {
      if (summary.firstPacketEntitiesEnterTick < 0) {
        summary.firstPacketEntitiesEnterTick = packetTick;
        summary.firstPacketEntitiesFirstUpdateBit = static_cast<std::int64_t>(updateBitOffset);
        summary.firstPacketEntitiesFirstDiff = static_cast<std::int32_t>(diff);
      }
      ++summary.packetEntityEnterCount;
      const std::uint32_t serverClassCount = effectiveServerClassCount(summary);
      std::uint32_t classBits = 1; while (classBits < 31u && (1u << classBits) <= std::max<std::uint32_t>(1u, serverClassCount)) ++classBits;
      std::uint32_t classId = 0, serial = 0;
      if (!bits.read(classBits, classId) || !bits.read(10, serial)) { ++summary.packetEntityDecodeFailures; entityUpdatesComplete = false; break; }
      if (lastEntity < 0 || lastEntity >= 2048 || classId >= summary.serverClassSchemas.size()) { ++summary.packetEntityDecodeFailures; entityUpdatesComplete = false; break; }
      if (summary.tickAuditCapture) summary.tickAuditCapture->resetMotionEntity(lastEntity);
      if (summary.entityClassByIndex.size() < 2048u) summary.entityClassByIndex.resize(2048u, -1);
      if (summary.entityStates.size() < 2048u) summary.entityStates.resize(2048u);
      EntityState candidate;
      candidate.classId = static_cast<std::int32_t>(classId);
      const auto* table = tableForClass(summary, classId);
      // D-29: the header's 1-bit baseline index names which per-entity slot this
      // packet's EnterPVS deltas are based on ([S] common/netmessages.cpp:1657
      // writes it, :1687 reads it; engine/cl_ents_parse.cpp:354,658-659).
      const std::size_t baselineSlotIndex = static_cast<std::size_t>(baseline & 1u);
      const auto& baselineSlot = summary.entityBaselineSlots[baselineSlotIndex];
      const std::size_t baselineSlotEntity = static_cast<std::size_t>(lastEntity);
      const bool baselineSlotMatch = isDelta != 0 &&
          baselineSlotEntity < baselineSlot.size() &&
          baselineSlot[baselineSlotEntity] != nullptr &&
          baselineSlot[baselineSlotEntity]->classId == static_cast<std::int32_t>(classId);
      if (isDelta != 0) {
        if (baselineSlotMatch) ++summary.entityBaselineEnterAvailable;
        else ++summary.entityBaselineEnterMisses;
      }
      // A delta Enter is encoded against the matching per-entity baseline.
      const bool seededFromBaselineSlot = baselineSlotMatch;
      if (seededFromBaselineSlot) {
        candidate = *baselineSlot[baselineSlotEntity];
      }
      if (summary.entityHistoryHasGap && isDelta != 0) {
        if (seededFromBaselineSlot) ++summary.entityBaselineEnterFallbacks;
        else ++summary.entityBaselineEnterFallbackMisses;
      }
      if (!seededFromBaselineSlot) {
        candidate.properties.reserve(128u);
        const auto baselineEntry = summary.instanceBaselines.find(static_cast<std::uint16_t>(classId));
        if (summary.firstInstanceBaselineClassId < 0) {
          summary.firstInstanceBaselineClassId = static_cast<std::int32_t>(classId);
        }
        if (summary.firstInstanceBaselineLookupClassId < 0) {
          summary.firstInstanceBaselineLookupClassId = static_cast<std::int32_t>(classId);
          summary.firstInstanceBaselineLookupHasTable = table != nullptr;
          summary.firstInstanceBaselineLookupHasEntry = baselineEntry != summary.instanceBaselines.end();
        }
        if (table && baselineEntry != summary.instanceBaselines.end()) {
          const auto& rawBytes = baselineEntry->second;
          if (summary.decodedBaselineCache.size() <= classId) {
            summary.decodedBaselineCache.resize(static_cast<std::size_t>(classId) + 1u);
          }
          auto& cached = summary.decodedBaselineCache[static_cast<std::size_t>(classId)];
          if (cached.valid && cached.generation == summary.instanceBaselineEntryCount
              && cached.table == table && cached.rawPtr == rawBytes.data()
              && cached.rawSize == rawBytes.size() && cached.ok) {
            std::string cacheKeyScratch;
            for (const auto& item : cached.changes) {
              if (item.propIndex >= table->flattenedProps.size()) continue;
              const auto& prop = table->flattenedProps[item.propIndex];
              EntityPropertyValue val = item.value;
              val.lastWriteTick = packetTick;
              const auto& key = prop.fullName.empty() ? entityPropertyKey(prop, cacheKeyScratch) : prop.fullName;
              const auto inserted = candidate.properties.insert_or_assign(key, std::move(val)).first;
              if (summary.tickAuditCapture != nullptr) {
                summary.tickAuditCapture->observeEntityProperty(summary, packetTick, lastEntity,
                    candidate.classId, prop.name.c_str(), inserted->second);
              }
            }
            ++summary.instanceBaselineAppliedCount;
            if (summary.firstInstanceBaselineLookupClassId == static_cast<std::int32_t>(classId)) {
              summary.firstInstanceBaselineLookupApplied = true;
            }
          } else {
            MessageBits baselineBits(rawBytes);
            std::vector<EntityPropChange> decodedChanges;
            decodedChanges.reserve(128u);
            const bool baselineOk = readEntityPropUpdates(
                baselineBits, table, candidate, &summary, packetTick, lastEntity, "baseline", &decodedChanges);
            cached.generation = summary.instanceBaselineEntryCount;
            cached.table = table;
            cached.rawPtr = rawBytes.data();
            cached.rawSize = rawBytes.size();
            cached.valid = true;
            cached.ok = baselineOk;
            cached.changes = baselineOk ? std::move(decodedChanges) : std::vector<EntityPropChange>{};
            if (baselineOk) {
              ++summary.instanceBaselineAppliedCount;
              if (summary.firstInstanceBaselineLookupClassId == static_cast<std::int32_t>(classId)) {
                summary.firstInstanceBaselineLookupApplied = true;
              }
            } else {
              ++summary.instanceBaselineApplyFailures;
            }
          }
        } else {
          ++summary.instanceBaselineLookupMisses;
        }
      }
      if (!readEntityPropUpdates(bits, table, candidate, &summary, packetTick, lastEntity, "enter")) {
        ++summary.packetEntityDecodeFailures;
        entityUpdatesComplete = false;
        break;
      }
      auto& classSlot = summary.entityClassByIndex[static_cast<std::size_t>(lastEntity)];
      if (classSlot < 0) ++summary.activeEntityCount;
      classSlot = static_cast<std::int32_t>(classId);
      if (summary.entityDormantEnabled) markEntityDormantResident(summary, lastEntity);
      markEntityTransformResident(summary, lastEntity);
      // T53: an Enter begins a new entity lifetime in this slot, so the slot's
      // generation advances. Without this the retention would glue every
      // projectile that ever occupied the slot into one series. See the note on
      // ProjectileTrackSample::generation.
      if (static_cast<std::size_t>(lastEntity) < 2048) {
        if (summary.projectileTrackSlotGeneration.size() < 2048u) {
          summary.projectileTrackSlotGeneration.resize(2048u, 0u);
        }
        ++summary.projectileTrackSlotGeneration[static_cast<std::size_t>(lastEntity)];
        ++summary.projectileTrackSeriesStarted;
        // task-40: same reason as the Delete hook above -- one entry per advance.
        recordWearableSlotGeneration(summary.wearableSlotCapture, packetTick,
                                     static_cast<std::uint32_t>(lastEntity),
                                     summary.projectileTrackSlotGeneration[static_cast<std::size_t>(lastEntity)]);
      }
      summary.maxActiveEntityCount = std::max(summary.maxActiveEntityCount, summary.activeEntityCount);
      summary.entityStates[static_cast<std::size_t>(lastEntity)] = std::move(candidate);
      // Store the Enter state in the alternate baseline slot.
      if (updateBaseline != 0 && lastEntity >= 0 && lastEntity < 2048) {
        baselineEnterStates.emplace_back(static_cast<std::uint16_t>(lastEntity),
          summary.entityStates[static_cast<std::size_t>(lastEntity)]);
      }
      historyEvents.push_back({packetTick, 0, static_cast<std::uint16_t>(lastEntity),
                               static_cast<std::int32_t>(classId), false, true,
                               summary.entityStates[static_cast<std::size_t>(lastEntity)], {}});
      if (profEnt) g_entProf.enterMs += elapsedMs(updStart);
    } else { ++summary.packetEntityDecodeFailures; ++summary.entityUpdateHeaderFailures; entityUpdatesComplete = false; break; }
    if (bits.remaining() <= payloadEnd) break;
  }
  if (entityUpdatesComplete && isDelta) {
    while (bits.remaining() > payloadEnd) {
      std::uint32_t hasRemoved = 0;
      if (!bits.read(1, hasRemoved)) { ++summary.packetEntityDecodeFailures; entityUpdatesComplete = false; break; }
      if (!hasRemoved) break;
      std::uint32_t removedEntity = 0;
      if (!bits.read(11, removedEntity)) { ++summary.packetEntityDecodeFailures; entityUpdatesComplete = false; break; }
      if (removedEntity < summary.entityClassByIndex.size() && summary.entityClassByIndex[removedEntity] >= 0) {
        summary.entityClassByIndex[removedEntity] = -1;
        if (removedEntity < summary.entityStates.size()) summary.entityStates[removedEntity] = {};
        clearEntityTransformSlot(summary, static_cast<std::int32_t>(removedEntity));
        if (summary.tickAuditCapture) summary.tickAuditCapture->resetMotionEntity(removedEntity);
        if (summary.entityDormantEnabled) clearEntityDormantSlot(summary, static_cast<std::int32_t>(removedEntity));
        if (summary.activeEntityCount > 0) --summary.activeEntityCount;
        if (removedEntity < 2048) historyEvents.push_back({packetTick, 0, static_cast<std::uint16_t>(removedEntity), -1, true, false, {}, {}});
      }
    }
  }
  if (bits.remaining() > payloadEnd) { ++summary.packetEntityDecodeFailures; if (!bits.skip(bits.remaining() - payloadEnd)) return false; }
  bits.setMinimumRemaining(0);
  ++summary.packetEntitiesCount;
  summary.packetEntityUpdates += updatedEntries;
  summary.packetEntityPayloadBits += payloadBits;
  if (bits.remaining() < payloadEnd) return false;
  if (bits.remaining() > payloadEnd) return false;
  if (maxEntries > 2048) return false;
  if (!entityUpdatesComplete) {
    if (summary.captureRenderTrack && summary.renderTrackLimitTick < 0) {
      summary.renderTrackLimitTick = packetTick;
    }
    captureProjectileModels(summary, packetTick, {}, true);
    captureViewModelSequenceChanges(summary, packetTick, {}, true);
    retainArchivedHistory(summary, packetTick - 1);
    summary.entityHistoryEvents.clear();
    summary.entityHistoryPackets.clear();
    summary.entityHistoryCheckpoints.clear();
    if (!summary.entityHistoryHasGap) ++summary.entityHistoryGapEvents;
    summary.entityHistoryHasGap = true;
    summary.entityHistoryGapTick = packetTick;
    if (updateBaseline != 0) ++summary.entityBaselineSkippedIncomplete;
    // Source keeps the live entity directory across packet decode failures and
    // delta gaps. Clearing it turns the next Preserve updates into a cascade
    // of false unknown-state failures; history remains unavailable until a
    // complete packet re-establishes a checkpoint.
    return true;
  }
  if (updateBaseline != 0) {
    // D-29: store this packet's full state as the alternate baseline slot.
    // [S] engine/cl_ents_parse.cpp:645 copies baseline `m_nBaseline` into
    // the other slot on the message, then :389 merges each Enter entity's
    // post-decode state into that slot. [DA] state.rs:288-317 does the same:
    // copy_from the used slot, then set() an Enter entity to its merged props.
    // Only a completely decoded packet qualifies; a half-applied packet would
    // store a state the wire never described.
    const std::size_t sourceSlot = static_cast<std::size_t>(baseline & 1u);
    const std::size_t targetSlot = sourceSlot ^ 1u;
    summary.entityBaselineSlots[targetSlot] = summary.entityBaselineSlots[sourceSlot];
    for (auto& entered : baselineEnterStates) {
      const std::size_t slot = static_cast<std::size_t>(entered.first);
      if (slot < summary.entityBaselineSlots[targetSlot].size()) {
        summary.entityBaselineSlots[targetSlot][slot] =
            std::make_shared<const EntityState>(std::move(entered.second));
      }
    }
    summary.entityBaselineSlotTick[targetSlot] = packetTick;
    ++summary.entityBaselineSlotCopies;
    summary.entityBaselineEnterWrites += baselineEnterStates.size();
  }
  const auto tPost = profEnt ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
  captureProjectileModels(summary, packetTick, historyEvents, isDelta == 0);
  capturePlayerVisibility(summary, packetTick, historyEvents, isDelta == 0);
  capturePlayerStance(summary, packetTick, historyEvents, isDelta == 0);
  captureViewModelSequenceChanges(summary, packetTick, historyEvents, isDelta == 0);
  const auto tTrans = profEnt ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
  if (profEnt) g_entProf.projVisMs += std::chrono::duration<double, std::milli>(tTrans - tPost).count();
  if (summary.entityTransformLimits.interactiveClasses) {
    appendEntityTransformSamples(summary, packetTick, isDelta ? &historyEvents : nullptr);
  }
  const auto tHist = profEnt ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
  if (profEnt) g_entProf.transformMs += std::chrono::duration<double, std::milli>(tHist - tTrans).count();
  appendEntityHistory(summary, packetTick, isDelta != 0, static_cast<std::int32_t>(deltaFrom), std::move(historyEvents));
  const auto tTail = profEnt ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
  if (profEnt) g_entProf.appendHistMs += std::chrono::duration<double, std::milli>(tTail - tHist).count();
  // T53: additive per-tick projectile retention. Placed after the existing
  // history append and after the incomplete-packet early return above, so it runs
  // on exactly the packets that decoded completely -- the same condition
  // entityHistory uses. It touches no existing field.
  appendProjectileTrackSamples(summary, packetTick);
  // N12-C: same placement, same condition -- one camera row per completely
  // decoded packet, after the incomplete-packet early return above.
  captureCameraTickSample(summary, packetTick);
  // CA-02a: retention runs after the camera sample so both see the same packet, and
  // only on packets that decoded completely (this function returns false earlier
  // otherwise).
  if (!summary.entityTransformLimits.interactiveClasses) appendEntityTransformSamples(summary, packetTick);
  // D84-3/X1: same placement, same condition -- one travelled-distance sample per
  // completely decoded packet, after the transform row so both see the same packet state.
  appendTravelledSamples(summary, packetTick);
  if (profEnt) g_entProf.tailMs += elapsedMs(tTail);
  return true;
}

namespace {

bool tickUsesLiveHistory(const DemoNetworkSummary& summary, std::int32_t tick) {
  return !summary.entityHistoryCheckpoints.empty()
      && tick >= summary.entityHistoryCheckpoints.front().tick;
}

const EntityHistoryCheckpoint* findArchiveAt(const DemoNetworkSummary& summary, std::int32_t tick) {
  const auto& checkpoints = summary.entityHistoryArchive;
  const auto it = std::upper_bound(checkpoints.begin(), checkpoints.end(), tick,
      [](std::int32_t value, const EntityHistoryCheckpoint& item) { return value < item.tick; });
  return it == checkpoints.begin() ? nullptr : &*std::prev(it);
}

const ArchivedEntityHistory* findExactArchiveAt(const DemoNetworkSummary& summary, std::int32_t tick) {
  const auto& windows = summary.archivedEntityHistory;
  const auto it = std::upper_bound(windows.begin(), windows.end(), tick,
      [](std::int32_t value, const ArchivedEntityHistory& item) { return value < item.base.tick; });
  if (it == windows.begin() || std::prev(it)->lastTick < tick) return nullptr;
  return &*std::prev(it);
}

bool applyHistoryEvent(const DemoNetworkSummary& summary, const EntityHistoryEvent& event,
    std::vector<EntityState>& states, std::vector<std::uint8_t>* dormantByIndex,
    std::string& keyScratch) {
  if (event.entityIndex >= states.size()) states.resize(2048u);
  auto& target = states[event.entityIndex];
  if (dormantByIndex && event.entityIndex < dormantByIndex->size()) {
    (*dormantByIndex)[event.entityIndex] = event.dormant && !event.removed ? 1u : 0u;
  }
  if (event.removed) {
    target = EntityState{};
  } else if (event.dormant) {
    return true;
  } else if (event.fullState) {
    target = event.state;
  } else {
    const auto* table = event.classId >= 0
        ? tableForClass(summary, static_cast<std::uint32_t>(event.classId)) : nullptr;
    for (const auto& change : event.changes) {
      if (!table || change.propIndex >= table->flattenedProps.size()) return false;
      const auto& prop = table->flattenedProps[change.propIndex];
      const auto& key = prop.fullName.empty() ? entityPropertyKey(prop, keyScratch) : prop.fullName;
      target.properties.insert_or_assign(key, change.value);
    }
  }
  return true;
}

}  // namespace

std::shared_ptr<const void> mapPlaybackCacheFile(const std::filesystem::path& path,
    std::size_t& length) {
  length = 0;
  const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return {};
  LARGE_INTEGER size{};
  const HANDLE mapping = GetFileSizeEx(file, &size) && size.QuadPart > 0
    && static_cast<std::uint64_t>(size.QuadPart) <= SIZE_MAX
    ? CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr) : nullptr;
  CloseHandle(file);
  if (!mapping) return {};
  const void* view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
  CloseHandle(mapping);
  if (!view) return {};
  length = static_cast<std::size_t>(size.QuadPart);
  return std::shared_ptr<const void>(view, unmapArchive);
}

std::shared_ptr<const void> mapEntityArchiveBytes(const ArchivedEntityStates& archive,
    std::uint32_t& length) {
  length = archive.size;
  return mapArchive(archive);
}

std::shared_ptr<const ArchivedEntityStates> restoreEntityArchive(
    std::shared_ptr<const void> bytes, std::uint32_t length) {
  if (!bytes || length == 0 || length > kMaxArchivedEntityBytes) return {};
  auto archive = std::make_shared<ArchivedEntityStates>();
  archive->cachedBytes = std::move(bytes);
  archive->size = length;
  return archive;
}

void initializeRestoredEntityArchives(DemoNetworkSummary& summary) {
  summary.archivedEntityStateCache = std::make_shared<ArchivedEntityStateCache>();
}

std::size_t spillLiveEntityCheckpoints(DemoNetworkSummary& summary) {
  if (!summary.entityHistoryLimits.archiveOnDisk || summary.entityHistoryCheckpoints.empty()) return 0;
  if (!summary.archivedEntityStateCache) {
    summary.archivedEntityStateCache = std::make_shared<ArchivedEntityStateCache>();
  }
  std::size_t spilled = 0;
  for (auto& checkpoint : summary.entityHistoryCheckpoints) {
    if (checkpoint.diskStates || (checkpoint.states.empty() && checkpoint.sharedStates.empty())) continue;
    checkpoint.diskStates = writeArchivedStates(checkpoint);
    if (checkpoint.diskStates) {
      releaseCheckpointStates(checkpoint);
      ++spilled;
    }
  }
  return spilled;
}

bool EntitySnapshotReplay::prefetchNextArchive(const DemoNetworkSummary& summary, std::int32_t tick) {
  constexpr std::int32_t leadTicks = 32;
  const auto* current = findExactArchiveAt(summary, tick);
  if (!current || current->lastTick - tick > leadTicks) return false;
  const auto* next = current + 1;
  if (next == summary.archivedEntityHistory.data() + summary.archivedEntityHistory.size()
      || !next->base.diskStates || !next->deltas || next->base.tick - tick > leadTicks + 1
      || prefetchedArchive_.lock() == next->base.diskStates) return false;
  if (prefetchedStates_.valid()) {
    if (prefetchedStates_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    prefetchedStates_ = {};
  }
  const auto archive = next->base.diskStates;
  try {
    prefetchedStates_ = std::async(std::launch::async, [archive, deltas = next->deltas] {
      PrefetchedWindow window;
      window.deltas = mapArchive(*deltas);
      if (window.deltas && readArchivedStates(*archive, window.states)) {
        window.fields.build(window.states);
        // Bound the extra decoded storage to one ordinary-size window.
        constexpr std::size_t kMaxPrefetchBytes = 1024u * 1024u;
        if (deltas->size <= kMaxPrefetchBytes) {
          ArchiveReader reader{static_cast<const std::uint8_t*>(window.deltas.get()), deltas->size};
          while (window.events.size() < 8192u) {
            EntityHistoryEvent event;
            if (!reader.read(&event.tick, sizeof(event.tick))) break;
            if (event.tick == -1 && reader.remaining == 0) return window;
            if (event.tick < 0 || !readArchivedDelta(reader, event)) break;
            window.events.push_back(std::move(event));
          }
          window.events.clear();
        }
      }
      return window;
    });
  } catch (const std::system_error&) {
    return false;
  }
  prefetchedArchive_ = archive;
  return true;
}

EntitySnapshotQueryStatus EntitySnapshotReplay::read(
    const DemoNetworkSummary& summary, std::int32_t tick,
    std::int32_t* resolvedTick, std::vector<std::uint8_t>* dormantByIndex,
    EntityReplayChanges* changes) {
  usedPrefetchedArchive_ = false;
  if (changes) changes->incremental = false;
  if (prefetchedArchive_.expired() && prefetchedStates_.valid()
      && prefetchedStates_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
    prefetchedStates_ = {};
  }
  const auto restorePose = [&] {
    for (auto it = poseEdits_.rbegin(); it != poseEdits_.rend(); ++it) {
      it->slot->intValue = it->intValue;
      it->slot->x = it->x;
      it->slot->y = it->y;
      it->slot->z = it->z;
    }
    poseEdits_.clear();
  };
  if (const auto* retained = findExactArchiveAt(summary, tick)) {
    const bool sameWindow = deltaMapping_ && deltaArchive_.lock() == retained->deltas;
    const bool reuseWindow = sameWindow && tick >= deltaTick_;
    if (!reuseWindow) {
      poseEdits_.clear();
      deltaOffset_ = 0;
      decodedEventIndex_ = 0;
      if (!sameWindow) decodedEvents_.clear();
      dormant_ = retained->base.dormantByIndex;
      dormant_.resize(2048u, 0u);
      if (prefetchedArchive_.lock() == retained->base.diskStates && prefetchedStates_.valid()
          && prefetchedStates_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
          auto decoded = prefetchedStates_.get();
          if (decoded.deltas && !decoded.states.empty()) {
            states_.swap(decoded.states);
            deltaMapping_ = std::move(decoded.deltas);
            decodedEvents_ = std::move(decoded.events);
            usedPrefetchedArchive_ = true;
            if (changes && changes->prefetchedFields) {
              *changes->prefetchedFields = std::move(decoded.fields);
            }
          }
        } catch (const std::exception&) {
          // The synchronous read below is still authoritative after a failed prefetch.
        }
      }
      if (!sameWindow && !usedPrefetchedArchive_) deltaMapping_ = mapArchive(*retained->deltas);
      if (!deltaMapping_ || (!usedPrefetchedArchive_ && !readArchivedStates(*retained->base.diskStates, states_))) {
        clear();
        if (dormantByIndex) dormantByIndex->clear();
        return EntitySnapshotQueryStatus::Gap;
      }
      archive_ = retained->base.diskStates;
      deltaArchive_ = retained->deltas;
    } else {
      restorePose();
    }
    const bool trackChanges = changes
      && (reuseWindow || (usedPrefetchedArchive_ && changes->prefetchedFields));
    if (trackChanges) changes->slots.fill(0);
    std::string keyScratch;
    const auto apply = [&](const EntityHistoryEvent& event) {
      if (!applyHistoryEvent(summary, event, states_, &dormant_, keyScratch)) return false;
      if (trackChanges) changes->slots[event.entityIndex] = 1;
      return true;
    };
    const auto fail = [&] {
      clear();
      if (dormantByIndex) dormantByIndex->clear();
      return EntitySnapshotQueryStatus::Gap;
    };
    while (decodedEventIndex_ < decodedEvents_.size()
           && decodedEvents_[decodedEventIndex_].tick <= tick) {
      if (!apply(decodedEvents_[decodedEventIndex_++])) return fail();
    }
    if (decodedEvents_.empty()) {
      ArchiveReader reader{static_cast<const std::uint8_t*>(deltaMapping_.get()) + deltaOffset_,
      retained->deltas->size - deltaOffset_};
      for (;;) {
        EntityHistoryEvent event;
        if (!reader.read(&event.tick, sizeof(event.tick))
            || (event.tick == -1 && reader.remaining != 0)) return fail();
        if (event.tick == -1 || event.tick > tick) break;
        if (!readArchivedDelta(reader, event) || !apply(event)) return fail();
        deltaOffset_ = retained->deltas->size - reader.remaining;
      }
    }
    deltaTick_ = tick;
    if (changes) changes->incremental = trackChanges;
    if (resolvedTick) *resolvedTick = tick;
    if (dormantByIndex) *dormantByIndex = dormant_;
    return EntitySnapshotQueryStatus::Available;
  }
  if (deltaMapping_) {
    archive_.reset();
    deltaArchive_.reset();
    deltaMapping_.reset();
    decodedEvents_.clear();
    poseEdits_.clear();
  }
  const auto* checkpoint = !summary.entityHistoryHasGap && !tickUsesLiveHistory(summary, tick)
    ? findArchiveAt(summary, tick) : nullptr;
  if (!checkpoint || !checkpoint->diskStates) {
    archive_.reset();
    poseEdits_.clear();
    return queryEntitySnapshotAtOrBeforeTick(summary, tick, states_, resolvedTick, dormantByIndex);
  }

  if (archive_.lock() == checkpoint->diskStates) {
    restorePose();
  } else {
    poseEdits_.clear();
    states_.clear();
    archive_.reset();
    bool reused = false;
    if (summary.archivedEntityStateCache) {
      auto& cache = *summary.archivedEntityStateCache;
      const std::lock_guard<std::mutex> lock(cache.mutex);
      if (cache.file.lock() == checkpoint->diskStates) {
        states_.swap(cache.states);
        reused = true;
      }
      // The playback snapshot now owns its decode. Release any copy left
      // behind by a stateless lookup during import.
      std::vector<EntityState>{}.swap(cache.states);
      cache.file.reset();
    }
    if (!reused && !readArchivedStates(*checkpoint->diskStates, states_)) {
      if (dormantByIndex) dormantByIndex->clear();
      return EntitySnapshotQueryStatus::Gap;
    }
    archive_ = checkpoint->diskStates;
  }
  poseEdits_.clear();
  if (resolvedTick) *resolvedTick = checkpoint->tick;
  if (dormantByIndex) *dormantByIndex = checkpoint->dormantByIndex;
  return EntitySnapshotQueryStatus::Checkpoint;
}

void EntitySnapshotReplay::clear() {
  prefetchedArchive_.reset();
  if (prefetchedStates_.valid()
      && prefetchedStates_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
    prefetchedStates_ = {};
  }
  usedPrefetchedArchive_ = false;
  poseEdits_.clear();
  archive_.reset();
  deltaArchive_.reset();
  deltaMapping_.reset();
  dormant_.clear();
  decodedEvents_.clear();
  decodedEventIndex_ = 0;
  deltaOffset_ = 0;
  deltaTick_ = -1;
  states_.clear();
}

void EntitySnapshotReplay::applyPose(std::size_t slot, const float origin[3], bool hasOrigin,
    const float angles[3], bool hasAngles) {
  applyInterpolatedPose(states_[slot], origin, hasOrigin, angles, hasAngles,
      archive_.expired() ? nullptr : &poseEdits_);
}

EntitySnapshotQueryStatus queryEntitySnapshotAtOrBeforeTick(
    const DemoNetworkSummary& summary, std::int32_t tick, std::vector<EntityState>& states,
    std::int32_t* resolvedTick, std::vector<std::uint8_t>* dormantByIndex) {
  return queryEntitySnapshotAtOrBeforeTick(
      summary, tick, states, resolvedTick, dormantByIndex, -1, nullptr);
}

EntitySnapshotQueryStatus queryEntitySnapshotAtOrBeforeTick(
    const DemoNetworkSummary& summary, std::int32_t tick, std::vector<EntityState>& states,
    std::int32_t* resolvedTick, std::vector<std::uint8_t>* dormantByIndex,
    std::int32_t previousCheckpointTick, const std::vector<std::size_t>* editedSlots) {
  if (dormantByIndex) dormantByIndex->clear();
  if (findExactArchiveAt(summary, tick)) {
    EntitySnapshotReplay replay;
    const auto status = replay.read(summary, tick, resolvedTick, dormantByIndex);
    states = replay.states();
    return status;
  }
  if (summary.entityHistoryHasGap) {
    // D-29 fallback, in place of the unconditional Gap this used to return.
    // The history-based reference is unusable, so answer from the protocol's
    // per-entity dual-slot baseline instead: the newest slot written at or
    // before the requested tick. This is the same state Source's client keeps
    // as its delta reference across a flush ([S] engine/cl_ents_parse.cpp:354,
    // engine/baseclientstate.cpp:1633-1697; [DA] demo/parser/state.rs:44,
    // :174-198 get_baseline, :288-317 update).
    // The answer is a Checkpoint by construction: the slot carries the state at
    // the tick it was written, which is why `resolvedTick` reports that tick and
    // not the requested one. It is baseline memory, not a live directory --
    // Source only rewrites a slot entry on a later Enter or copy, so an entity
    // deleted after the slot was written can still be present here.
    std::int32_t slot = -1;
    for (std::int32_t candidate = 0; candidate < 2; ++candidate) {
      const std::int32_t slotTick = summary.entityBaselineSlotTick[candidate];
      if (slotTick < 0 || slotTick > tick) continue;
      if (slot < 0 || slotTick > summary.entityBaselineSlotTick[slot]) slot = candidate;
    }
    if (slot >= 0) {
      const auto& slotStates = summary.entityBaselineSlots[slot];
      states.assign(std::max<std::size_t>(2048u, slotStates.size()), EntityState{});
      for (std::size_t entityIndex = 0; entityIndex < slotStates.size(); ++entityIndex) {
        if (slotStates[entityIndex]) states[entityIndex] = *slotStates[entityIndex];
      }
      if (resolvedTick) *resolvedTick = summary.entityBaselineSlotTick[slot];
      // The slots do not carry PVS residency, so an all-resident bitmap is the
      // honest reading here: "this snapshot does not know about dormancy".
      if (dormantByIndex) dormantByIndex->assign(states.size(), 0u);
      return EntitySnapshotQueryStatus::Checkpoint;
    }
    return EntitySnapshotQueryStatus::Gap;
  }
  if (!tickUsesLiveHistory(summary, tick)) {
    if (summary.entityHistoryArchive.empty() && summary.entityHistoryCheckpoints.empty()) {
      return EntitySnapshotQueryStatus::NoHistory;
    }
    if (const auto* archived = findArchiveAt(summary, tick)) {
      const auto& fallback = *archived;
      // A Checkpoint answer is stale by construction: it is the newest archived
      // snapshot at or before the query tick, not the query tick itself. The
      // caller gets the tick it actually came from so the staleness is a reading
      // rather than an inference from the archive's tick list.
      if (fallback.diskStates) {
        auto& cache = *summary.archivedEntityStateCache;
        const std::lock_guard<std::mutex> lock(cache.mutex);
        if (!loadCachedStates(cache, fallback.diskStates)) {
          states.clear();
          return EntitySnapshotQueryStatus::Gap;
        }
        if (editedSlots && previousCheckpointTick == fallback.tick && states.size() == cache.states.size()
            && std::all_of(editedSlots->begin(), editedSlots->end(),
                [&](std::size_t slot) { return slot < states.size(); })) {
          for (const std::size_t slot : *editedSlots) states[slot] = cache.states[slot];
        } else {
          states = cache.states;
        }
      } else {
        copyCheckpointStates(fallback, states);
      }
      if (resolvedTick) *resolvedTick = fallback.tick;
      if (dormantByIndex) *dormantByIndex = fallback.dormantByIndex;
      return EntitySnapshotQueryStatus::Checkpoint;
    }
    return summary.entityHistoryGapEvents > 0
        ? EntitySnapshotQueryStatus::Gap
        : EntitySnapshotQueryStatus::TickBeforeHistory;
  }
  const auto checkpoint = std::upper_bound(
      summary.entityHistoryCheckpoints.begin(), summary.entityHistoryCheckpoints.end(), tick,
      [](std::int32_t value, const EntityHistoryCheckpoint& item) { return value < item.tick; });
  if (checkpoint == summary.entityHistoryCheckpoints.begin()) return EntitySnapshotQueryStatus::TickBeforeHistory;
  const auto& base = *std::prev(checkpoint);
  if (base.diskStates) {
    auto& cache = *summary.archivedEntityStateCache;
    const std::lock_guard<std::mutex> lock(cache.mutex);
    if (!loadCachedStates(cache, base.diskStates)) {
      states.clear();
      return EntitySnapshotQueryStatus::Gap;
    }
    states = cache.states;
  } else {
    copyCheckpointStates(base, states);
  }
  // Replayed through `tick` exactly -- unless `tick` is past the last packet the
  // demo records. There is no packet left to apply, so the newest state available
  // IS the stream's high-water mark and that is what the answer must name.
  const bool pastLastRecordedTick =
      summary.entityHistoryLastTick >= 0 && tick > summary.entityHistoryLastTick;
  if (resolvedTick) *resolvedTick = pastLastRecordedTick ? summary.entityHistoryLastTick : tick;
  if (dormantByIndex) {
    *dormantByIndex = base.dormantByIndex;
    if (dormantByIndex->size() < 2048u) dormantByIndex->resize(2048u, 0u);
  }
  std::string keyScratch;
  for (const auto& packet : summary.entityHistoryPackets) {
    if (packet.packetOrdinal <= base.packetOrdinal || packet.tick > tick) continue;
    // History events contain the complete post-update state for every changed
    // entity. The live decoder applies deltas in stream order, so replaying a
    // retained window does not require retaining the packet named by
    // deltaFrom (that reference may intentionally point outside the bounded
    // history window).
    const std::size_t end = packet.firstEvent + packet.eventCount;
    if (end > summary.entityHistoryEvents.size()) {
      if (dormantByIndex) dormantByIndex->clear();
      return EntitySnapshotQueryStatus::Gap;
    }
    for (std::size_t i = packet.firstEvent; i < end; ++i) {
      const auto& event = summary.entityHistoryEvents[i];
      if (!applyHistoryEvent(summary, event, states, dormantByIndex, keyScratch)) {
        if (dormantByIndex) dormantByIndex->clear();
        return EntitySnapshotQueryStatus::Gap;
      }
    }
  }
  // T-28: "nothing left to apply" is not "exact at the requested tick". Returning
  // Available here was the past-the-end lie: the state above is the state at
  // entityHistoryLastTick, yet the caller was told resolved == requested, so a
  // snapshot 15-42 s stale reported offsetAge 0 and every freshness check passed.
  // Checkpoint carries the tick the state really came from, which turns staleness
  // into a reading instead of an assumption.
  return pastLastRecordedTick ? EntitySnapshotQueryStatus::Checkpoint
                              : EntitySnapshotQueryStatus::Available;
}

bool findEntitySnapshotAtOrBeforeTick(const DemoNetworkSummary& summary, std::int32_t tick,
                                      std::vector<EntityState>& states) {
  const auto status = queryEntitySnapshotAtOrBeforeTick(summary, tick, states);
  return status == EntitySnapshotQueryStatus::Available || status == EntitySnapshotQueryStatus::Checkpoint;
}

void appendEntityHistoryPacket(DemoNetworkSummary& summary, std::int32_t tick, bool isDelta,
                               std::int32_t deltaFrom, std::vector<EntityHistoryEvent> events) {
  appendEntityHistory(summary, tick, isDelta, deltaFrom, std::move(events));
}

} // namespace tf2::native
