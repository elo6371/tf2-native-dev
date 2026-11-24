#include "ui_theme.h"

#include "asset_root.h"
#include "vpk_archive.h"

#include <Windows.h>
#include <dwrite_3.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

namespace tf2::native::ui {
namespace {

using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;

constexpr std::size_t kRoleCount = 2;

struct RoleSpec {
  const wchar_t* expectedFamily;  // what the file is supposed to contain
  const wchar_t* looseName;       // <tf>/resource/<looseName>
  const char* vpkEntry;           // entry key inside *_dir.vpk
};

// The game's own faces. tf2build.ttf is the display face (condensed, uppercase
// model-style lettering used for scores and team names); tf2secondary.ttf is the
// body face used for smaller HUD and menu text.
constexpr RoleSpec kRoles[kRoleCount] = {
  {L"TF2 Build", L"tf2build.ttf", "resource/tf2build.ttf"},
  {L"TF2 Secondary", L"tf2secondary.ttf", "resource/tf2secondary.ttf"},
};

// Windows faces to reach for when the install has no usable TF2 file: a display
// face has to look condensed and mechanical, the body face only has to be
// legible at small sizes and cover Latin plus CJK.
const wchar_t* const kDisplayFallback[] = {
  L"Bahnschrift SemiCondensed",
  L"Bahnschrift",
  L"Microsoft YaHei UI",
  L"Microsoft YaHei",
  L"Segoe UI",
};
const wchar_t* const kBodyFallback[] = {
  L"Bahnschrift",
  L"Segoe UI",
  L"Microsoft YaHei UI",
  L"Microsoft YaHei",
  L"Arial",
};
constexpr std::size_t kDisplayFallbackCount = sizeof(kDisplayFallback) / sizeof(kDisplayFallback[0]);
constexpr std::size_t kBodyFallbackCount = sizeof(kBodyFallback) / sizeof(kBodyFallback[0]);

constexpr std::uint32_t kAsciiProbe = 'A';
constexpr std::uint32_t kCjkProbe = 0x6D4Bu;  // U+6D4B: in the CJK fallbacks, absent from TF2's Latin faces

std::size_t roleIndex(UiFontRole role) {
  return role == UiFontRole::Display ? 0 : 1;
}

const wchar_t* const* fallbackFamilies(std::size_t index) {
  return index == 0 ? kDisplayFallback : kBodyFallback;
}

std::size_t fallbackFamilyCount(std::size_t index) {
  return index == 0 ? kDisplayFallbackCount : kBodyFallbackCount;
}

std::string narrow(const std::wstring& text) {
  if (text.empty()) return {};
  const int size = ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr,
                                        nullptr);
  if (size <= 0) return {};
  std::string out(static_cast<std::size_t>(size), '\0');
  ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
  return out;
}

std::string narrow(const fs::path& path) {
  return narrow(path.wstring());
}

std::string quote(const std::string& text) {
  return "\"" + text + "\"";
}

std::string quote(const std::wstring& text) {
  return "\"" + narrow(text) + "\"";
}

std::string hresultText(HRESULT hr) {
  char buffer[32] = {};
  std::snprintf(buffer, sizeof(buffer), "0x%08lx", static_cast<unsigned long>(hr));
  return buffer;
}

std::string number(float value) {
  char buffer[48] = {};
  std::snprintf(buffer, sizeof(buffer), "%.4f", static_cast<double>(value));
  return buffer;
}

const char* yesNo(bool value) {
  return value ? "1" : "0";
}

void applyMetrics(UiFontFace& face, const DWRITE_FONT_METRICS& metrics) {
  const float em = static_cast<float>(metrics.designUnitsPerEm);
  if (em <= 0.0f) {
    face.ascent = 0.0f;
    face.descent = 0.0f;
    face.lineGap = 0.0f;
    return;
  }
  face.ascent = static_cast<float>(metrics.ascent) / em;
  face.descent = static_cast<float>(metrics.descent) / em;
  face.lineGap = static_cast<float>(metrics.lineGap) / em;
}

std::wstring firstFamilyName(IDWriteFontFace* face, DWRITE_INFORMATIONAL_STRING_ID what) {
  if (face == nullptr) return {};
  // Informational strings are on IDWriteFontFace3 (Windows 10), not on the Windows 7
  // IDWriteFontFace interface: a face that cannot answer is simply anonymous, and the
  // caller falls back to the name the collection reports.
  ComPtr<IDWriteFontFace3> modern;
  if (FAILED(face->QueryInterface(IID_PPV_ARGS(modern.GetAddressOf()))) || modern == nullptr) return {};
  ComPtr<IDWriteLocalizedStrings> names;
  BOOL exists = FALSE;
  if (FAILED(modern->GetInformationalStrings(what, names.GetAddressOf(), &exists)) || !exists || names == nullptr) {
    return {};
  }
  UINT32 index = 0;
  BOOL found = FALSE;
  if (FAILED(names->FindLocaleName(L"en-us", &index, &found)) || !found) {
    found = FALSE;
    if (FAILED(names->FindLocaleName(L"en", &index, &found)) || !found) index = 0;
  }
  UINT32 length = 0;
  if (FAILED(names->GetStringLength(index, &length)) || length == 0) return {};
  std::wstring value(static_cast<std::size_t>(length) + 1, L'\0');
  if (FAILED(names->GetString(index, value.data(), length + 1))) return {};
  value.resize(static_cast<std::size_t>(length));
  return value;
}

// The name a text format has to ask for. A file's own family name is the truth
// here: the file that ships in an install and the name it advertises are allowed
// to differ, and asking for the advertised name is what makes a draw land on the
// face instead of silently on Segoe UI.
std::wstring familyNameOfFace(IDWriteFontFace* face) {
  std::wstring name = firstFamilyName(face, DWRITE_INFORMATIONAL_STRING_TYPOGRAPHIC_FAMILY_NAMES);
  if (name.empty()) name = firstFamilyName(face, DWRITE_INFORMATIONAL_STRING_WIN32_FAMILY_NAMES);
  return name;
}

struct Engine {
  std::mutex mutex;
  bool directWriteReady = false;
  std::string directWriteNote;
  ComPtr<IDWriteFactory> factory;
  ComPtr<IDWriteFontCollection> system;
  ComPtr<IDWriteFontCollection> fileCollection;

  // Everything DirectWrite handed out for a role, kept alive for the lifetime of
  // the load so UiFontFace's borrowed pointers stay valid.
  ComPtr<IDWriteFontFile> fontFiles[kRoleCount];
  ComPtr<IDWriteFontFace> faceRefs[kRoleCount];
  ComPtr<IDWriteFont> lookupFonts[kRoleCount];  // the HasCharacter authority

  UiFontSet set;
  fs::path loadedRoot;
  bool loaded = false;
};

Engine& engine() {
  static Engine instance;
  return instance;
}

bool ensureDirectWrite(Engine& e) {
  if (e.factory == nullptr) {
    // One shared factory for the process: the shell, the probes and any later
    // HUD text path then share the same font cache.
    const HRESULT hr = ::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                             reinterpret_cast<IUnknown**>(e.factory.GetAddressOf()));
    if (FAILED(hr)) {
      e.directWriteNote = "DWriteCreateFactory failed (" + hresultText(hr) + ")";
      e.directWriteReady = false;
      return false;
    }
  }
  if (e.system == nullptr) {
    const HRESULT hr = e.factory->GetSystemFontCollection(e.system.GetAddressOf(), FALSE);
    if (FAILED(hr)) {
      e.directWriteNote = "GetSystemFontCollection failed (" + hresultText(hr) + ")";
      e.directWriteReady = false;
      return false;
    }
  }
  e.directWriteNote = "shared factory and system collection ready";
  e.directWriteReady = true;
  return true;
}

void resetFaces(Engine& e) {
  for (std::size_t i = 0; i < kRoleCount; ++i) {
    e.fontFiles[i].Reset();
    e.faceRefs[i].Reset();
    e.lookupFonts[i].Reset();
  }
  e.fileCollection.Reset();
  e.set = UiFontSet{};
  e.loaded = false;
}

fs::path cacheDirectory() {
  wchar_t* buffer = nullptr;
  std::size_t length = 0;
  std::wstring base;
  if (::_wdupenv_s(&buffer, &length, L"LOCALAPPDATA") == 0 && buffer != nullptr) base.assign(buffer);
  if (buffer != nullptr) std::free(buffer);
  if (base.empty()) base = L".";
  // A cache, not a resource: the file holds the exact bytes the install shipped,
  // named by their hash, so a patched install cannot leave a stale face behind --
  // different bytes are a different name.
  return fs::path(base) / L"tf2native" / L"fontcache";
}

std::uint64_t fnv1a(const std::vector<std::uint8_t>& bytes) {
  std::uint64_t hash = 1469598103934665603ull;
  for (const std::uint8_t byte : bytes) {
    hash ^= byte;
    hash *= 1099511628211ull;
  }
  return hash;
}

std::string hex64(std::uint64_t value) {
  char buffer[24] = {};
  std::snprintf(buffer, sizeof(buffer), "%016llx", static_cast<unsigned long long>(value));
  return buffer;
}

bool writeCachedFont(const fs::path& file, const std::vector<std::uint8_t>& bytes, std::string& failure) {
  std::error_code error;
  fs::create_directories(file.parent_path(), error);
  if (error) {
    failure = "create_directories(" + narrow(file.parent_path()) + ") failed: " + error.message();
    return false;
  }
  FILE* handle = nullptr;
  if (::_wfopen_s(&handle, file.c_str(), L"wb") != 0 || handle == nullptr) {
    failure = "cannot open " + narrow(file) + " for writing";
    return false;
  }
  const std::size_t written = bytes.empty() ? 0 : std::fwrite(bytes.data(), 1, bytes.size(), handle);
  std::fclose(handle);
  if (written != bytes.size()) {
    failure = "short write to " + narrow(file);
    return false;
  }
  return true;
}

// DirectWrite only accepts a file path, so a face that lives inside a VPK is
// extracted once into the cache and loaded from there.
bool extractFontFromArchives(const AssetRoot& root, std::size_t index, fs::path& outFile, std::string& how,
                             std::string& failure) {
  if (!root.valid()) {
    failure = "TF2 root is not a usable tf directory: " + narrow(root.tfDirectory);
    return false;
  }
  const std::string entry = kRoles[index].vpkEntry;
  const VpkArchiveSet* archiveSet = nullptr;
  std::vector<fs::path> archivePaths;
  try {
    archiveSet = &root.archives();
    archiveSet->collectContaining(entry, archivePaths);
  } catch (const std::exception& error) {
    failure = std::string("archive scan failed: ") + error.what();
    return false;
  }
  if (archiveSet == nullptr || archivePaths.empty()) {
    failure = "no VPK under the install contains " + entry;
    return false;
  }
  for (const fs::path& archivePath : archivePaths) {
    const VpkArchive* archive = archiveSet->find(archivePath);
    if (archive == nullptr) continue;
    const VpkArchive::ReadResult result = archive->readEntry(entry);
    if (!result.ok() || !result.found || result.bytes.empty()) {
      if (!result.error.empty()) {
        failure = "read " + entry + " from " + narrow(archivePath.filename()) + ": " + result.error;
      }
      continue;
    }
    const fs::path cached = cacheDirectory() / (hex64(fnv1a(result.bytes)) + ".ttf");
    std::error_code error;
    const std::size_t expected = result.bytes.size();
    const bool alreadyCached = fs::is_regular_file(cached, error) && !error &&
                               static_cast<std::size_t>(fs::file_size(cached, error)) == expected;
    if (!alreadyCached && !writeCachedFont(cached, result.bytes, failure)) return false;
    outFile = cached;
    how = "extracted " + entry + " from " + narrow(archivePath.filename()) + " (" + std::to_string(expected) +
          " bytes, " + (alreadyCached ? "already cached)" : "written to cache)");
    return true;
  }
  if (failure.empty()) failure = "every VPK candidate failed to yield " + entry;
  return false;
}

bool loadFaceFromFile(Engine& e, std::size_t index, const fs::path& file, UiFontSource source, const std::string& how,
                      std::string& failure) {
  ComPtr<IDWriteFontFile> fontFile;
  HRESULT hr = e.factory->CreateFontFileReference(file.c_str(), nullptr, fontFile.GetAddressOf());
  if (FAILED(hr)) {
    failure = "CreateFontFileReference(" + narrow(file) + ") failed (" + hresultText(hr) + ")";
    return false;
  }
  BOOL supported = FALSE;
  DWRITE_FONT_FILE_TYPE fileType = DWRITE_FONT_FILE_TYPE_UNKNOWN;
  DWRITE_FONT_FACE_TYPE faceType = DWRITE_FONT_FACE_TYPE_UNKNOWN;
  UINT32 faceCount = 0;
  hr = fontFile->Analyze(&supported, &fileType, &faceType, &faceCount);
  if (FAILED(hr) || !supported || faceCount == 0) {
    failure = "DirectWrite rejected " + narrow(file) + " (hr=" + hresultText(hr) + ")";
    return false;
  }
  IDWriteFontFile* files[1] = {fontFile.Get()};
  ComPtr<IDWriteFontFace> fontFace;
  hr = e.factory->CreateFontFace(faceType, 1, files, 0, DWRITE_FONT_SIMULATIONS_NONE, fontFace.GetAddressOf());
  if (FAILED(hr)) {
    failure = "CreateFontFace(" + narrow(file) + ") failed (" + hresultText(hr) + ")";
    return false;
  }

  UiFontFace& face = e.set.faces[index];
  face = UiFontFace{};
  face.source = source;
  face.expectedFamily = kRoles[index].expectedFamily;
  face.family = familyNameOfFace(fontFace.Get());
  if (face.family.empty()) face.family = face.expectedFamily;
  face.file = file;
  std::error_code error;
  const std::uintmax_t size = fs::file_size(file, error);
  face.bytes = error ? 0 : static_cast<std::uint64_t>(size);
  face.trueType = faceType == DWRITE_FONT_FACE_TYPE_TRUETYPE;
  face.glyphCount = static_cast<std::uint16_t>(std::min<UINT32>(fontFace->GetGlyphCount(), 0xFFFFu));
  DWRITE_FONT_METRICS metrics{};
  fontFace->GetMetrics(&metrics);
  applyMetrics(face, metrics);
  face.fontFace = fontFace.Get();
  face.note = how;

  e.fontFiles[index] = fontFile;
  e.faceRefs[index] = fontFace;
  return true;
}

// The Windows fallback: take the first installed family from the role's list and
// load its first matching font, so the metrics and glyph coverage reported are
// measured facts rather than a name we hope will resolve at draw time.
void resolveSystemFamily(Engine& e, std::size_t index, const std::string& why) {
  UiFontFace& face = e.set.faces[index];
  face = UiFontFace{};
  face.source = UiFontSource::SystemFamily;
  face.expectedFamily = kRoles[index].expectedFamily;

  const wchar_t* const* candidates = fallbackFamilies(index);
  const std::size_t count = fallbackFamilyCount(index);
  const DWRITE_FONT_WEIGHT weight = index == 0 ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
  for (std::size_t i = 0; i < count; ++i) {
    UINT32 familyIndex = 0;
    BOOL exists = FALSE;
    if (FAILED(e.system->FindFamilyName(candidates[i], &familyIndex, &exists)) || !exists) continue;
    ComPtr<IDWriteFontFamily> family;
    if (FAILED(e.system->GetFontFamily(familyIndex, family.GetAddressOf()))) continue;
    ComPtr<IDWriteFont> font;
    if (FAILED(family->GetFirstMatchingFont(weight, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                            font.GetAddressOf()))) {
      continue;
    }
    ComPtr<IDWriteFontFace> fontFace;
    if (FAILED(font->CreateFontFace(fontFace.GetAddressOf()))) continue;

    face.family = candidates[i];
    face.systemFamilyPresent = true;
    face.familyRegistered = true;
    face.collection = e.system.Get();
    face.trueType = fontFace->GetType() == DWRITE_FONT_FACE_TYPE_TRUETYPE;
    face.glyphCount = static_cast<std::uint16_t>(std::min<UINT32>(fontFace->GetGlyphCount(), 0xFFFFu));
    DWRITE_FONT_METRICS metrics{};
    fontFace->GetMetrics(&metrics);
    applyMetrics(face, metrics);
    face.fontFace = fontFace.Get();
    face.note = why + "; Windows family " + narrow(std::wstring(candidates[i])) + " answered";

    e.faceRefs[index] = fontFace;
    e.lookupFonts[index] = font;
    return;
  }

  // Nothing installed under any candidate name: still hand out the last choice so
  // a caller has something to ask for, but do not pretend it will appear.
  face.family = candidates[count - 1];
  face.familyRegistered = false;
  face.note = why + "; none of the Windows fallbacks are installed";
}

// Adds the extracted files to a private collection so a text format can be
// created for "TF2 Build" / "TF2 Secondary" by name. Without this the bytes load
// but are not addressable, and every draw would quietly use a Windows face.
void buildFileCollection(Engine& e) {
  ComPtr<IDWriteFactory5> factory5;
  if (FAILED(e.factory.As(&factory5))) {
    e.set.note = "IDWriteFactory5 unavailable; file faces are not addressable by name";
    return;
  }
  ComPtr<IDWriteFontSetBuilder1> builder;
  if (FAILED(factory5->CreateFontSetBuilder(builder.GetAddressOf()))) {
    e.set.note = "CreateFontSetBuilder failed; file faces are not addressable by name";
    return;
  }
  std::size_t added = 0;
  for (std::size_t i = 0; i < kRoleCount; ++i) {
    if (e.fontFiles[i] == nullptr) continue;
    if (SUCCEEDED(builder->AddFontFile(e.fontFiles[i].Get()))) ++added;
  }
  if (added == 0) return;
  ComPtr<IDWriteFontSet> fontSet;
  if (FAILED(builder->CreateFontSet(fontSet.GetAddressOf()))) {
    e.set.note = "CreateFontSet failed; file faces are not addressable by name";
    return;
  }
  ComPtr<IDWriteFontCollection1> collection;
  if (FAILED(factory5->CreateFontCollectionFromFontSet(fontSet.Get(), collection.GetAddressOf()))) {
    e.set.note = "CreateFontCollectionFromFontSet failed; file faces are not addressable by name";
    return;
  }
  e.fileCollection = collection;
  e.set.note = "private collection holds " + std::to_string(added) + " of 2 file face(s)";
}

void registerFileFaces(Engine& e) {
  for (std::size_t i = 0; i < kRoleCount; ++i) {
    UiFontFace& face = e.set.faces[i];
    if (!face.fromFile() || face.family.empty()) continue;
    if (e.fileCollection == nullptr) continue;
    face.collection = e.fileCollection.Get();
    UINT32 familyIndex = 0;
    BOOL exists = FALSE;
    if (FAILED(e.fileCollection->FindFamilyName(face.family.c_str(), &familyIndex, &exists)) || !exists) {
      face.familyRegistered = false;
      face.note += "; family name not present in the private collection";
      continue;
    }
    face.familyRegistered = true;
    ComPtr<IDWriteFontFamily> family;
    if (FAILED(e.fileCollection->GetFontFamily(familyIndex, family.GetAddressOf()))) continue;
    ComPtr<IDWriteFont> font;
    if (FAILED(family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                            DWRITE_FONT_STYLE_NORMAL, font.GetAddressOf()))) {
      continue;
    }
    e.lookupFonts[i] = font;
  }
}

bool hasGlyphLocked(Engine& e, std::size_t index, std::uint32_t codepoint) {
  if (e.lookupFonts[index] != nullptr) {
    BOOL exists = FALSE;
    if (SUCCEEDED(e.lookupFonts[index]->HasCharacter(codepoint, &exists))) return exists != FALSE;
  }
  const UiFontFace& face = e.set.faces[index];
  if (face.fontFace == nullptr) return false;
  UINT16 glyph = 0xFFFFu;
  if (FAILED(face.fontFace->GetGlyphIndices(&codepoint, 1, &glyph))) return false;
  return glyph != 0xFFFFu;
}

bool loadLocked(Engine& e, const AssetRoot& root) {
  resetFaces(e);
  e.loadedRoot = root.tfDirectory;
  e.set.tfRoot = root.tfDirectory.wstring();
  e.set.directWrite = ensureDirectWrite(e);
  if (!e.set.directWrite) e.set.note = e.directWriteNote;

  for (std::size_t i = 0; i < kRoleCount; ++i) {
    std::string why;
    std::string failure;

    // 1. A loose resource file wins: it is exactly what the game loads and it
    //    needs no extraction.
    const fs::path loose = root.tfDirectory / L"resource" / kRoles[i].looseName;
    std::error_code error;
    const bool present = fs::is_regular_file(loose, error) && !error;
    if (present) {
      if (loadFaceFromFile(e, i, loose, UiFontSource::InstalledFile, "loose file " + narrow(loose), failure)) {
        continue;
      }
      why = "loose file unusable (" + failure + ")";
    } else {
      why = "no loose file " + narrow(loose);
    }

    // 2. Otherwise take the copy out of the install's archive.
    if (e.set.directWrite) {
      fs::path cached;
      std::string extractHow;
      std::string extractFailure;
      if (extractFontFromArchives(root, i, cached, extractHow, extractFailure)) {
        if (loadFaceFromFile(e, i, cached, UiFontSource::VpkCache, extractHow, failure)) continue;
        why += "; " + extractHow + " unusable (" + failure + ")";
      } else {
        why += "; " + extractFailure;
      }
    }

    // 3. And when the install cannot answer, the Windows fallbacks do.
    if (!e.set.directWrite) {
      UiFontFace& face = e.set.faces[i];
      face = UiFontFace{};
      face.expectedFamily = kRoles[i].expectedFamily;
      face.source = UiFontSource::SystemFamily;
      face.note = why + "; DirectWrite unavailable, nothing to load (" + e.directWriteNote + ")";
      continue;
    }
    resolveSystemFamily(e, i, why);
  }

  if (e.set.directWrite && (e.fontFiles[0] != nullptr || e.fontFiles[1] != nullptr)) {
    buildFileCollection(e);
    registerFileFaces(e);
  }

  e.set.resolved = !e.set.faces[0].family.empty() && !e.set.faces[1].family.empty();
  e.loaded = true;
  return e.set.resolved;
}

}  // namespace

const char* uiFontRoleName(UiFontRole role) noexcept {
  return role == UiFontRole::Display ? "display" : "body";
}

const char* uiFontSourceName(UiFontSource source) noexcept {
  switch (source) {
    case UiFontSource::InstalledFile:
      return "installed-file";
    case UiFontSource::VpkCache:
      return "vpk-cache";
    case UiFontSource::SystemFamily:
      return "system-family";
  }
  return "unknown";
}

bool uiThemeLoadFonts(const std::filesystem::path& tfRoot) {
  return uiThemeLoadFonts(AssetRoot::fromPath(tfRoot));
}

bool uiThemeLoadFonts(const AssetRoot& root) {
  Engine& e = engine();
  const std::unique_lock<std::mutex> lock(e.mutex);
  if (e.loaded && e.loadedRoot == root.tfDirectory) return e.set.resolved;
  return loadLocked(e, root);
}

void uiThemeUnloadFonts() {
  Engine& e = engine();
  const std::unique_lock<std::mutex> lock(e.mutex);
  resetFaces(e);
  e.loadedRoot.clear();
}

const UiFontSet& uiThemeFonts() {
  return engine().set;
}

const UiFontFace& uiFontFaceFor(UiFontRole role) {
  return engine().set.faces[roleIndex(role)];
}

std::vector<std::string> uiFontTraceLines() {
  Engine& e = engine();
  const std::unique_lock<std::mutex> lock(e.mutex);
  std::vector<std::string> lines;
  if (!e.loaded) {
    lines.push_back("font state=not-loaded");
    return lines;
  }
  lines.push_back("font state=loaded root=" + quote(e.set.tfRoot) + " resolved=" + yesNo(e.set.resolved) +
                  " directwrite=" + yesNo(e.set.directWrite) + " note=" + quote(e.set.note));
  for (std::size_t i = 0; i < kRoleCount; ++i) {
    const UiFontFace& face = e.set.faces[i];
    lines.push_back(
        "font role=" + std::string(uiFontRoleName(i == 0 ? UiFontRole::Display : UiFontRole::Body)) +
        " expected=" + quote(face.expectedFamily) + " source=" + uiFontSourceName(face.source) +
        " family=" + quote(face.family) + " file=" + quote(face.file.wstring()) +
        " bytes=" + std::to_string(face.bytes) + " truetype=" + yesNo(face.trueType) +
        " glyphs=" + std::to_string(face.glyphCount) + " ascent=" + number(face.ascent) +
        " descent=" + number(face.descent) + " linegap=" + number(face.lineGap) +
        " registered=" + yesNo(face.familyRegistered) +
        " has-ascii=" + yesNo(hasGlyphLocked(e, i, kAsciiProbe)) +
        " has-cjk=" + yesNo(hasGlyphLocked(e, i, kCjkProbe)) + " note=" + quote(face.note));
  }
  return lines;
}

bool uiFontHasGlyph(UiFontRole role, std::uint32_t codepoint) {
  Engine& e = engine();
  const std::unique_lock<std::mutex> lock(e.mutex);
  if (!e.loaded) return false;
  return hasGlyphLocked(e, roleIndex(role), codepoint);
}

const wchar_t* const* uiFontFallbackFamilies(UiFontRole role, std::size_t* count) noexcept {
  const std::size_t index = roleIndex(role);
  if (count != nullptr) *count = fallbackFamilyCount(index);
  return fallbackFamilies(index);
}

}  // namespace tf2::native::ui
