#include "settings_store.h"

#include "ini_section.h"
#include "viewmodel.h"
// CA-04 (task-25): kViewModelSourceHorizontalFovInt, the 54 the switch's own
// default starts at. Kept next to the conversion it belongs to rather than
// duplicated here.
#include "viewmodel_projection.h"

#include <Windows.h>
#include <shlobj.h>
#include <cstdlib>
#include <iterator>

namespace tf2::native {

namespace {
constexpr wchar_t kSection[] = L"renderer";
// Empty means "resolve automatically". Set by setSettingsFileOverride.
std::filesystem::path g_settingsFileOverride;

int readInt(const std::filesystem::path& file, const wchar_t* key, int fallback) {
  return GetPrivateProfileIntW(kSection, key, fallback, file.c_str());
}

bool readBool(const std::filesystem::path& file, const wchar_t* key, bool fallback) {
  return readInt(file, key, fallback ? 1 : 0) != 0;
}

// Presence, not value: the writer below must tell "the file asked for this key"
// from "the reader supplied its fallback". GetPrivateProfileStringW returns the
// default it was handed when the key is missing, so a sentinel that cannot be a
// stored value is what separates the two.
bool hasKey(const std::filesystem::path& file, const wchar_t* key) {
  wchar_t buffer[4]{};
  const DWORD copied = GetPrivateProfileStringW(kSection, key, L"\x01", buffer, 4, file.c_str());
  return copied > 0 && buffer[0] != L'\x01';
}

bool writeInt(const std::filesystem::path& file, const wchar_t* key, int value) {
  wchar_t buffer[32]{};
  _snwprintf_s(buffer, _TRUNCATE, L"%d", value);
  return WritePrivateProfileStringW(kSection, key, buffer, file.c_str()) != FALSE;
}

bool writeBool(const std::filesystem::path& file, const wchar_t* key, bool value) {
  return writeInt(file, key, value ? 1 : 0);
}

std::filesystem::path localAppDataDirectory() {
  PWSTR appData = nullptr;
  std::filesystem::path base;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &appData))) {
    base = appData;
    CoTaskMemFree(appData);
  } else {
    wchar_t* fallback = nullptr;
    size_t length = 0;
    if (_wdupenv_s(&fallback, &length, L"LOCALAPPDATA") == 0 && fallback) {
      base = fallback;
      free(fallback);
    }
  }
  return base;
}

// Whether a settings file can be created in this directory. A permissions test
// is not enough (an ACL can deny a directory that the read-only attribute does
// not mention), so the answer is the operation itself: create a uniquely named
// probe with DELETE_ON_CLOSE and close it. Failure is the only durable reading
// needed, and no file is left behind on the success path.
bool directoryWritable(const std::filesystem::path& directory) {
  if (directory.empty()) return false;
  wchar_t name[64]{};
  _snwprintf_s(name, _TRUNCATE, L".tf2-settings-probe-%lu-%llu.tmp",
    GetCurrentProcessId(), static_cast<unsigned long long>(GetTickCount64()));
  const std::filesystem::path probe = directory / name;
  HANDLE handle = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
    FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return false;
  CloseHandle(handle);
  return true;
}
}

std::filesystem::path executableDirectory() {
  // GetModuleFileNameW can truncate, so grow the buffer until the returned
  // length fits. An empty path means the API failed and the caller must not
  // silently fall back to a bare name.
  std::wstring buffer(MAX_PATH, L'\0');
  for (;;) {
    const DWORD length = GetModuleFileNameW(
      nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0) return {};
    if (length < buffer.size()) {
      buffer.resize(length);
      return std::filesystem::path(buffer).parent_path();
    }
    buffer.resize(buffer.size() * 2);
  }
}

SettingsPathDecision settingsPathDecision() {
  const auto executable = executableDirectory();
  // The executable cannot move within one process, so the directory probe runs
  // once even though settingsPath() is called on load and on every save.
  static const bool portableWritable = directoryWritable(executable);
  return resolveSettingsPath(g_settingsFileOverride, executable,
    localAppDataDirectory(), portableWritable);
}

SettingsStorage settingsStorage() {
  return settingsPathDecision().storage;
}

std::filesystem::path settingsPath() {
  return settingsPathDecision().path;
}

PersistentSettings loadSettings() {
  PersistentSettings result{};
  // W-1 (2026-11-17): the compiled default when there is no settings file at all
  // -- the sky is on. This is the same value the `skybox` key falls back to
  // below; it is set before the early return so "no file" and "file without the
  // key" cannot disagree.
  result.render.skybox = true;
  const auto file = settingsPath();
  if (file.empty()) return result;
  switch (readInt(file, L"preset", 0)) {
    case 1: result.render.preset = QualityPreset::Standard; break;
    case 2: result.render = RenderSettings::fromPreset(QualityPreset::LowMemory); break;
    default: break;
  }
  // T17: `preset` is a label the rest of the program reads -- the env pass asks
  // `preset == Standard` before it samples a cube -- so a settings file that
  // says standard while every flag holds Performance's value is a contradiction
  // the frame inherits. The trace printed both halves at once: `cubemap ...
  // preset=standard` next to `sky-upload state=unavailable reason=skybox draw
  // disabled by the caller`, and 20.2% of the reference frame was clear colour
  // because the sky pass never ran.
  //
  // The other Standard flags (dynamic lighting, specular, bump, shadows, water
  // reflection, mip bias, anisotropy, model lod) stay exactly where this reader
  // left them: each of those changes the SHADING, and a shading change has to be
  // measured before it is claimed. Enabling them here would have moved every
  // region pin in this task's own evidence for a reason the task did not
  // measure. That half of the contradiction is written down in
  // T17-WORLD-VISUAL-2026-10-19.md §6 and belongs to the render-regression
  // round.
  //
  // W-1 (2026-11-17): THE SKY IS NOT ONE OF THEM, and deriving it from the
  // preset was wrong. `result.render.skybox = standardQuality` made the COMPILED
  // default -- `preset` absent reads as 0, which is Performance -- a frame with
  // no sky at all: every pixel the world pass leaves empty stayed clear colour
  // RGB(14,18,22). Measured at pl_upward tick 1800 with the pass forced on, all
  // 2,072 enclosed clear pixels became sky; at cp_process tick 600 the frame
  // carried 19.74% clear colour that is sky in the map. The cost account is what
  // decides it: the pass is 12 triangles, 6 faces, 1 draw, so its absence is not
  // "a lower preset", it is a frame whose empty pixels show the clear colour --
  // and a fresh install (no settings file, so preset 0) inherited exactly that.
  //
  // Precedence for the sky, highest first: --world-sky / --no-world-sky
  // (main.cpp:8641) > an explicit `skybox=` key in this file > the compiled
  // default, true. The preset no longer touches it. Nothing writes the key yet,
  // so the old frame stays reachable by hand; a UI toggle would write it the
  // same way.
  result.render.skybox = readBool(file, L"skybox", true);
  const auto defaultScalePercent = static_cast<int>(result.render.renderScale * 100.0f + 0.5f);
  result.render.renderScale =
      static_cast<float>(readInt(file, L"renderScalePercent", defaultScalePercent)) / 100.0f;
  // CA-04/N18 (task-25): the two switches. Both default to false, so a file that
  // has never carried them draws the frame the pinned captures came from -- the
  // vertical 90 and the two separate near/far solvers.
  result.render.viewModelSourceFov = readBool(file, L"viewModelSourceFov", false);
  result.render.viewModelUnifiedProjection = readBool(file, L"viewModelUnifiedProjection", false);
  result.render.viewModelFov = static_cast<float>(
    migrateLegacyViewModelFov(readInt(file, L"viewModelFov", kDefaultViewModelFovInt)));
  // CA-04 (task-25): a second key rather than a second meaning for viewModelFov.
  // `viewModelFov` is always vertical and keeps its own history (80 -> 90
  // migration, the 40..120 clamp); the horizontal angle this switch measures from
  // gets its own key, so turning the switch off cannot reinterpret a number the
  // file already carried. 54 is [S] clientmode_tf.cpp:622's own default.
  result.render.viewModelSourceFovDegrees = static_cast<float>(
    clampViewModelFov(static_cast<float>(readInt(file, L"viewModelSourceFovDegrees",
      kViewModelSourceHorizontalFovInt))));
  // World camera FOV uses Source's horizontal-at-4:3 convention. Never inherit
  // viewModelFov here: that legacy coupling made a weapon setting move the map.
  result.render.worldFov = static_cast<float>(readInt(file, L"worldFov", 90));
  result.render.vsync = readBool(file, L"vsync", false);
  // Owner 2026-11-26 19:45: the two texture knobs. Their fallbacks are the
  // compiled defaults (2 and 512), so a file written before these keys existed --
  // or no file at all -- still reads the values every pinned capture was made
  // with. Nothing writes these keys yet except saveSettings below, which is the
  // one ini writer; that is deliberate, the defaults do not move here.
  result.render.textureMipBias = readInt(file, L"textureMipBias", 2);
  result.render.textureAtlasMax = readInt(file, L"textureAtlasMax", 512);
  // A key already in the file is a request the last run made, and this run inherits
  // it; a missing key stays missing, so the writer never invents one from a preset.
  result.textureMipBiasGiven = hasKey(file, L"textureMipBias");
  result.textureAtlasMaxGiven = hasKey(file, L"textureAtlasMax");
  // A16 (2026-12-02): player cosmetics. TRUE fallback: the owner asked for a
  // toggle, and the compiled default must draw them. `cosmeticsGiven` is
  // presence in the file, so a file that never carried the key is not rewritten
  // by the save path below (the same "asked" rule as the two knobs above).
  result.render.cosmetics = readBool(file, L"cosmetics", true);
  result.cosmeticsGiven = hasKey(file, L"cosmetics");
  // T52: the overlay's two keys. They are read here, with everything else, so a
  // gate that pins its own settings file makes the COMPILED default the input --
  // "no stored value" is then reachable from a gate instead of being whatever
  // this machine happens to have saved.
  result.render.outlineEnabled = readBool(file, L"outline", false);

  result.render.outlineDepthTested = readInt(file, L"outline_depth", 0) == 1;

  // T53: the trajectory overlay. The defaults here are the compiled defaults and
  // they MATTER: projectileTrajectory defaults to false, so a settings file
  // written before this feature existed, or none at all, leaves every existing
  // capture's pixels exactly where they were. That is the whole reason the field
  // is read with a false fallback rather than being enabled anywhere.
  result.render.projectileTrajectory = readBool(file, L"projectileTrajectory", false);
  result.render.workspaceFollowOnlyKills = readBool(file, L"workspaceFollowOnlyKills", true);
  result.render.showDamageNumbers = readBool(file, L"showDamageNumbers", true);
  // -1 is "all players" and it is the fallback, so an unset key means "all", not
  // "entity 0" -- 0 is the world entity and is a real index.
  result.render.selectedPlayerEntity = static_cast<std::int32_t>(
    readInt(file, L"selectedPlayerEntity", -1));
  result.render.trajectoryLingerMs = readInt(file, L"trajectoryLingerMs", 500);
  result.render.trajectoryQuality = readInt(file, L"trajectoryQuality", 1) == 0
    ? RenderSettings::TrajectoryQuality::Low : RenderSettings::TrajectoryQuality::High;
  // SET-1: feature toggles in [renderer], tracked with hasKey() so an untouched
  // settings.ini keeps its exact bytes on save.
  result.features.firstPersonBundle =
    readBool(file, L"firstPersonBundle", result.features.firstPersonBundle);
  result.features.switchAnimation =
    readBool(file, L"switchAnimation", result.features.switchAnimation);
  result.features.bulletTracer =
    readBool(file, L"bulletTracer", result.features.bulletTracer);
  result.features.cosmetics =
    readBool(file, L"cosmetics", result.features.cosmetics);
  result.firstPersonBundleGiven = hasKey(file, L"firstPersonBundle");
  result.switchAnimationGiven = hasKey(file, L"switchAnimation");
  result.bulletTracerGiven = hasKey(file, L"bulletTracer");
  result.cosmeticsGiven = hasKey(file, L"cosmetics");
  result.render.normalize();
  std::wstring root(32768, L'\0');
  GetPrivateProfileStringW(kSection, L"tfRoot", L"", root.data(),
    static_cast<DWORD>(root.size()), file.c_str());
  if (root[0] != L'\0') {
    std::error_code error;
    const auto canonical = std::filesystem::weakly_canonical(std::filesystem::path(root.c_str()), error);
    if (!error && !canonical.empty()) result.tfRoot = canonical;
  }
  return result;
}

bool saveSettings(const PersistentSettings& settings) {
  const auto file = settingsPath();
  if (file.empty()) return false;
  const auto temporary = file.wstring() + L".tmp";
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  if (error) return false;
  RenderSettings render = settings.render;
  render.normalize();
  DeleteFileW(temporary.c_str());
  const int presetValue = render.preset == QualityPreset::LowMemory ? 2
    : (render.preset == QualityPreset::Standard ? 1 : 0);
  if (!writeInt(temporary, L"preset", presetValue)
      || !writeInt(temporary, L"renderScalePercent", static_cast<int>(render.renderScale * 100.0f + 0.5f))
      || !writeInt(temporary, L"viewModelFov", static_cast<int>(render.viewModelFov + 0.5f))
      || !writeInt(temporary, L"worldFov", static_cast<int>(render.worldFov + 0.5f))
      || !writeBool(temporary, L"vsync", render.vsync)
      // Owner 2026-11-26 20:15 (lead): the two texture knobs are a deliberate
      // exception to T53 below, and they are written only when this run ASKED for
      // them (PersistentSettings' two `*Given` flags: the switch was passed, or the
      // file being loaded already carried the key). The gate records the settings
      // file's sha (D-37), so a run that passed neither switch must leave the file
      // byte for byte as it found it. Value-based tests cannot deliver that: the
      // Standard preset rewrites the mip bias to 0 and the exit path saves the
      // renderer's copy, so `--quality standard` would write a key by itself; and a
      // test against the preset's default would still write one for a legacy file
      // whose `preset=1` has no mip key. "Asked" is the only predicate that leaves an
      // unasked file alone, and it keeps a key the user did ask for even when the
      // value happens to equal a default.
      || (settings.textureMipBiasGiven
          && !writeInt(temporary, L"textureMipBias", render.textureMipBias))
      || (settings.textureAtlasMaxGiven
          && !writeInt(temporary, L"textureAtlasMax", render.textureAtlasMax))
      // A16 (2026-12-02): written only when this run asked for it, for the same
      // reason as the two knobs above and one more: the field defaults to TRUE,
      // so "write when it differs from the default" would add `cosmetics=1` to
      // every old ini the first time it was loaded. `cosmeticsGiven` is the
      // predicate that still persists an explicit --cosmetics off.
      || (settings.cosmeticsGiven
          && !writeBool(temporary, L"cosmetics", render.cosmetics))
      // CA-04/N18 (task-25): the same "asked" rule as the two knobs above, with
      // "asked" = the switch is on OR the file already carries the key. A run that
      // never touched these switches, on a file that never carried the keys, leaves
      // the file byte for byte as it found it; a file that already carries one gets
      // it rewritten, so turning a switch off is a decision the next run can read
      // instead of a key that stays stuck at 1.
      || ((render.viewModelSourceFov || hasKey(file, L"viewModelSourceFov"))
          && !writeBool(temporary, L"viewModelSourceFov", render.viewModelSourceFov))
      || ((render.viewModelSourceFov || hasKey(file, L"viewModelSourceFovDegrees"))
          && !writeInt(temporary, L"viewModelSourceFovDegrees",
                       static_cast<int>(render.viewModelSourceFovDegrees + 0.5f)))
      || ((render.viewModelUnifiedProjection || hasKey(file, L"viewModelUnifiedProjection"))
          && !writeBool(temporary, L"viewModelUnifiedProjection", render.viewModelUnifiedProjection))
      // SET-1: write feature toggles only when asked (*Given) or already present
      // in settings.ini, so existing tests/pins stay byte-for-byte identical.
      || ((settings.firstPersonBundleGiven || hasKey(file, L"firstPersonBundle"))
          && !writeBool(temporary, L"firstPersonBundle", settings.features.firstPersonBundle))
      || ((settings.switchAnimationGiven || hasKey(file, L"switchAnimation"))
          && !writeBool(temporary, L"switchAnimation", settings.features.switchAnimation))
      || ((settings.bulletTracerGiven || hasKey(file, L"bulletTracer"))
          && !writeBool(temporary, L"bulletTracer", settings.features.bulletTracer))
      || ((settings.cosmeticsGiven || hasKey(file, L"cosmetics"))
          && !writeBool(temporary, L"cosmetics", settings.features.cosmetics))
      // T52: the overlay's two keys, written here so there is ONE ini writer. A
      // second writer racing this one is how a settings file ends up with half of
      // one round's keys.
      || !writeBool(temporary, L"outline", render.outlineEnabled)
      || !writeInt(temporary, L"outline_depth", render.outlineDepthTested ? 1 : 0)
      // T53: the trajectory overlay's four controls. Written on every save so the
      // file always states what the frame was drawn with -- a setting that only
      // appeared when non-default would leave the reader unable to tell "off" from
      // "never written".
      || !writeBool(temporary, L"projectileTrajectory", render.projectileTrajectory)
      || !writeBool(temporary, L"workspaceFollowOnlyKills", render.workspaceFollowOnlyKills)
      || !writeBool(temporary, L"showDamageNumbers", render.showDamageNumbers)
      || !writeInt(temporary, L"selectedPlayerEntity", static_cast<int>(render.selectedPlayerEntity))
      || !writeInt(temporary, L"trajectoryLingerMs", render.trajectoryLingerMs)
      || !writeInt(temporary, L"trajectoryQuality",
                   render.trajectoryQuality == RenderSettings::TrajectoryQuality::Low ? 0 : 1)) {
    DeleteFileW(temporary.c_str());
    return false;
  }
  const auto root = settings.tfRoot.lexically_normal();
  if (!WritePrivateProfileStringW(kSection, L"tfRoot", root.c_str(), temporary.c_str())) {
    DeleteFileW(temporary.c_str());
    return false;
  }
  // T50: carry every other section across. The bookmarks ([camera]) and the key
  // table ([keys]) share this file, and this writer rebuilds it from empty, so
  // without this an exit would delete both -- a data loss that reads as "the
  // settings were reset" and that no gate would have caught, because every
  // existing gate reads [renderer] only. The copy runs before the temp file is
  // moved into place, so a failure leaves the old file untouched.
  if (!copyIniSectionsExcept(file, temporary, kSection)) {
    DeleteFileW(temporary.c_str());
    return false;
  }
  WritePrivateProfileStringW(nullptr, nullptr, nullptr, temporary.c_str());
  if (!MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    DeleteFileW(temporary.c_str());
    return false;
  }
  return true;
}

void setSettingsFileOverride(const std::filesystem::path& file) {
  g_settingsFileOverride = file;
}

} // namespace tf2::native
