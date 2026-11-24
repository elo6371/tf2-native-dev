#include "ui_theme.h"

#include "asset_root.h"
#include "vpk_archive.h"

#include <Windows.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

// ui_theme_probe -- checks the UI-11 font and colour token module.
//
// The colour table is the only place an RGBA value is written down, and the
// existing frame gates compare pictures byte for byte with --ui-shell off, so a
// token that quietly moved is a gate failure somewhere else. This probe pins the
// table against an independent copy of the pre-refactor literals: the copy below
// is the regression test, so an edit to ui_theme.h has to edit the probe too,
// on purpose.
//
// The font side is exercised on both paths: a stand-in "install" built out of
// Windows font files proves the loose-file and private-collection route, a
// corrupt install proves the fallback route, and -- when a real Team Fortress 2
// installation is present -- the archive route is checked against it.
//
// USAGE
//   ui_theme_probe [--self-test] [--colours] [--fonts --tf-root DIR]
//
// Prints "ok <assertion>" / "FAIL <assertion> (<detail>)" lines and key=value
// evidence; exit 0 only when every self-assertion held.

namespace {

namespace fs = std::filesystem;
using tf2::native::ui::UiColourId;
using tf2::native::ui::UiFontFace;
using tf2::native::ui::UiFontRole;
using tf2::native::ui::UiFontSource;
namespace ui = tf2::native::ui;

int g_failures = 0;

void check(bool condition, const std::string& label, const std::string& detail = {}) {
  if (condition) {
    std::printf("ok %s\n", label.c_str());
    return;
  }
  ++g_failures;
  if (detail.empty()) {
    std::printf("FAIL %s\n", label.c_str());
  } else {
    std::printf("FAIL %s (%s)\n", label.c_str(), detail.c_str());
  }
}

void evidence(const std::string& line) {
  std::printf("probe %s\n", line.c_str());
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

std::string bytesOf(float value) {
  char buffer[48] = {};
  std::snprintf(buffer, sizeof(buffer), "%.6f", static_cast<double>(value));
  return buffer;
}

// The pre-refactor literals, transcribed from broadcast_hud.cpp, timeline_hud.h,
// timeline_hud.cpp and main_hud.cpp at e507000b. Order pins the enum order too.
struct FrozenColour {
  const char* name;
  float rgba[4];
};

constexpr std::size_t kFrozenCount = 42;
constexpr FrozenColour kFrozen[kFrozenCount] = {
  {"hud.panel", {0.055f, 0.065f, 0.085f, 0.78f}},
  {"hud.panel-dead", {0.045f, 0.048f, 0.058f, 0.62f}},
  {"hud.edge", {0.38f, 0.42f, 0.50f, 0.85f}},
  {"hud.text", {0.94f, 0.95f, 0.97f, 1.0f}},
  {"hud.muted", {0.62f, 0.66f, 0.72f, 0.95f}},
  {"hud.dead", {0.50f, 0.52f, 0.56f, 0.85f}},
  {"hud.health-good", {0.34f, 0.78f, 0.42f, 1.0f}},
  {"hud.health-low", {0.95f, 0.62f, 0.20f, 1.0f}},
  {"hud.health-over", {0.45f, 0.88f, 0.72f, 1.0f}},
  {"hud.charge", {0.95f, 0.78f, 0.26f, 1.0f}},
  {"hud.charge-ready", {1.0f, 0.42f, 0.38f, 1.0f}},
  {"hud.charge-active", {1.0f, 1.0f, 1.0f, 1.0f}},
  {"hud.bar-track", {0.10f, 0.11f, 0.14f, 0.90f}},
  {"team.red", {0.90f, 0.20f, 0.18f, 1.0f}},
  {"team.blu", {0.20f, 0.42f, 0.95f, 1.0f}},
  {"team.neutral", {0.92f, 0.90f, 0.85f, 1.0f}},
  {"minimap.background", {0.05f, 0.06f, 0.08f, 1.0f}},
  {"minimap.border", {0.62f, 0.64f, 0.66f, 1.0f}},
  {"minimap.viewer", {0.10f, 1.00f, 0.30f, 1.0f}},
  {"minimap.floor", {0.30f, 0.34f, 0.38f, 1.0f}},
  {"timeline.band", {0.09f, 0.10f, 0.13f, 0.76f}},
  {"timeline.band-alt", {0.14f, 0.15f, 0.19f, 0.76f}},
  {"timeline.track-base", {0.05f, 0.06f, 0.08f, 0.82f}},
  {"timeline.win-grey", {0.55f, 0.56f, 0.58f, 1.0f}},
  {"timeline.unknown-team-tick", {0.72f, 0.72f, 0.70f, 0.85f}},
  {"timeline.playhead", {0.98f, 0.98f, 0.96f, 1.0f}},
  {"timeline.label", {0.86f, 0.86f, 0.84f, 0.95f}},
  {"timeline.anomaly-lane", {0.05f, 0.06f, 0.08f, 0.55f}},
  {"timeline.anomaly-block", {0.94f, 0.26f, 0.22f, 1.0f}},
  {"timeline.anomaly-hint", {0.72f, 0.58f, 0.34f, 0.90f}},
  {"timeline.cell", {0.16f, 0.17f, 0.21f, 0.92f}},
  {"timeline.presence-alive", {0.30f, 0.72f, 0.40f, 0.95f}},
  {"timeline.presence-dead", {0.44f, 0.45f, 0.49f, 0.95f}},
  {"timeline.curve", {0.42f, 0.52f, 0.68f, 1.0f}},
  {"timeline.curve-threshold", {0.60f, 0.58f, 0.52f, 1.0f}},
  {"review.bar", {0.06f, 0.07f, 0.10f, 0.94f}},
  {"review.bar-edge", {0.28f, 0.30f, 0.36f, 0.96f}},
  {"review.text", {0.91f, 0.92f, 0.95f, 1.0f}},
  {"review.button", {0.16f, 0.18f, 0.23f, 0.96f}},
  {"review.button-auto", {0.22f, 0.46f, 0.30f, 0.96f}},
  {"review.button-exit", {0.36f, 0.17f, 0.18f, 0.96f}},
  {"review.button-hold", {0.55f, 0.72f, 0.92f, 0.96f}},
};

// The new shell row, written down as 8-bit hex the design document quotes, so an
// edit that drifts the palette by a rounding step is visible.
struct ShellHex {
  const char* name;
  unsigned char r;
  unsigned char g;
  unsigned char b;
};

constexpr std::size_t kShellCount = 9;
constexpr ShellHex kShellHex[kShellCount] = {
  {"shell.background", 0x1E, 0x18, 0x14},
  {"shell.surface", 0x28, 0x20, 0x19},
  {"shell.surface-raised", 0x33, 0x29, 0x1F},
  {"shell.edge", 0x4A, 0x3A, 0x2C},
  {"shell.text", 0xE8, 0xDC, 0xC7},
  {"shell.text-muted", 0xA8, 0x98, 0x80},
  {"shell.accent-red", 0xB8, 0x38, 0x3B},
  {"shell.accent-blue", 0x58, 0x85, 0xA2},
  {"shell.focus", 0xE2, 0xB3, 0x54},
};

bool nearlyOneByte(float value, unsigned char expected) {
  const float scaled = value * 255.0f;
  const int rounded = static_cast<int>(scaled + 0.5f);
  return rounded >= static_cast<int>(expected) - 1 && rounded <= static_cast<int>(expected) + 1;
}

void runColourSelfTest() {
  check(ui::kUiColourCount == 51, "colour token count is 51", std::to_string(ui::kUiColourCount));
  check(ui::kColourTable.size() == ui::kUiColourCount, "table size matches the token count");

  for (std::size_t i = 0; i < kFrozenCount; ++i) {
    const auto id = static_cast<UiColourId>(i);
    const std::string name = ui::colourName(id);
    check(name == kFrozen[i].name, "colour name[" + std::to_string(i) + "] is " + kFrozen[i].name, name);
    const std::array<float, 4>& value = ui::colour(id);
    bool same = true;
    std::string detail;
    for (std::size_t c = 0; c < 4; ++c) {
      if (value[c] != kFrozen[i].rgba[c]) {
        same = false;
        detail += " channel " + std::to_string(c) + " frozen=" + bytesOf(kFrozen[i].rgba[c]) + " token=" + bytesOf(value[c]);
      }
    }
    check(same, "colour " + name + " still equals the pre-refactor literal", detail);
  }

  for (std::size_t i = 0; i < ui::kUiColourCount; ++i) {
    const auto id = static_cast<UiColourId>(i);
    const std::array<float, 4>& value = ui::colour(id);
    const float* data = ui::colourData(id);
    check(data == &ui::kColourTable[i][0], "colourData points into the table row " + std::to_string(i));
    check(data[0] == value[0] && data[3] == value[3], "colourData agrees with colour at " + std::to_string(i));
    bool inGamut = true;
    for (std::size_t c = 0; c < 4; ++c) inGamut = inGamut && value[c] >= 0.0f && value[c] <= 1.0f;
    check(inGamut, "colour " + std::string(ui::colourName(id)) + " is in gamut");
    check(std::strlen(ui::colourName(id)) > 0, "colour name " + std::to_string(i) + " is not empty");
  }

  bool namesUnique = true;
  for (std::size_t a = 0; a < ui::kUiColourCount; ++a) {
    for (std::size_t b = a + 1; b < ui::kUiColourCount; ++b) {
      if (std::strcmp(ui::colourName(static_cast<UiColourId>(a)), ui::colourName(static_cast<UiColourId>(b))) == 0) {
        namesUnique = false;
        check(false, "colour names are unique", std::string(ui::colourName(static_cast<UiColourId>(a))));
      }
    }
  }
  check(namesUnique, "colour names are unique");

  const std::size_t shellBase = ui::kUiColourCount - kShellCount;
  for (std::size_t i = 0; i < kShellCount; ++i) {
    const std::array<float, 4>& value = ui::kColourTable[shellBase + i];
    const std::string name = ui::colourName(static_cast<UiColourId>(shellBase + i));
    check(name == kShellHex[i].name, "shell token name " + std::string(kShellHex[i].name), name);
    const bool hex = nearlyOneByte(value[0], kShellHex[i].r) && nearlyOneByte(value[1], kShellHex[i].g) &&
                     nearlyOneByte(value[2], kShellHex[i].b);
    char expected[32] = {};
    std::snprintf(expected, sizeof(expected), "#%02X%02X%02X", kShellHex[i].r, kShellHex[i].g, kShellHex[i].b);
    check(hex, "shell token " + name + " is " + expected,
          bytesOf(value[0]) + "," + bytesOf(value[1]) + "," + bytesOf(value[2]));
    check(value[3] == 1.0f, "shell token " + name + " is opaque");
  }
}

void runColourDump() {
  for (std::size_t i = 0; i < ui::kUiColourCount; ++i) {
    const std::array<float, 4>& value = ui::kColourTable[i];
    std::printf("colour index=%zu name=%s r=%s g=%s b=%s a=%s\n", i, ui::kColourNames[i], bytesOf(value[0]).c_str(),
                bytesOf(value[1]).c_str(), bytesOf(value[2]).c_str(), bytesOf(value[3]).c_str());
  }
}

fs::path tempRoot(const char* leaf) {
  std::error_code error;
  fs::path base = fs::temp_directory_path(error);
  if (error) base = fs::current_path(error);
  const fs::path root = base / ("ui_theme_probe_" + std::to_string(static_cast<unsigned long>(::GetCurrentProcessId()))) / leaf;
  fs::remove_all(root, error);
  return root;
}

fs::path windowsFontsDirectory() {
  wchar_t directory[MAX_PATH] = {};
  const UINT length = ::GetWindowsDirectoryW(directory, MAX_PATH);
  if (length == 0 || length >= MAX_PATH) return {};
  return fs::path(directory) / L"Fonts";
}

bool firstExistingFont(const std::vector<const wchar_t*>& names, fs::path& out) {
  const fs::path directory = windowsFontsDirectory();
  for (const wchar_t* name : names) {
    std::error_code error;
    const fs::path candidate = directory / name;
    if (fs::is_regular_file(candidate, error) && !error) {
      out = candidate;
      return true;
    }
  }
  return false;
}

// Builds a stand-in installation: the loose resource files exist, so the loader
// must take the file route and end up with a face a text format can address.
bool makeStandInInstallation(const fs::path& root, std::string& failure) {
  std::error_code error;
  fs::create_directories(root / L"resource", error);
  if (error) {
    failure = "create_directories failed: " + error.message();
    return false;
  }
  fs::path display;
  fs::path body;
  if (!firstExistingFont({L"segoeui.ttf", L"arial.ttf", L"tahoma.ttf", L"calibri.ttf"}, display)) {
    failure = "no Windows font file available to stand in for the display face";
    return false;
  }
  if (!firstExistingFont({L"segoeuib.ttf", L"arialbd.ttf", L"tahomabd.ttf", L"calibrib.ttf"}, body)) {
    body = display;
  }
  fs::copy_file(display, root / L"resource" / L"tf2build.ttf", fs::copy_options::overwrite_existing, error);
  if (error) {
    failure = "copy display stand-in failed: " + error.message();
    return false;
  }
  fs::copy_file(body, root / L"resource" / L"tf2secondary.ttf", fs::copy_options::overwrite_existing, error);
  if (error) {
    failure = "copy body stand-in failed: " + error.message();
    return false;
  }
  return true;
}

bool corruptInstallation(const fs::path& root, std::string& failure) {
  std::error_code error;
  fs::create_directories(root / L"resource", error);
  if (error) {
    failure = "create_directories failed: " + error.message();
    return false;
  }
  const char junk[] = "not a font file, just bytes";
  for (const wchar_t* name : {L"tf2build.ttf", L"tf2secondary.ttf"}) {
    FILE* handle = nullptr;
    if (::_wfopen_s(&handle, (root / L"resource" / name).c_str(), L"wb") != 0 || handle == nullptr) {
      failure = "cannot write corrupt stand-in";
      return false;
    }
    std::fwrite(junk, 1, sizeof(junk) - 1, handle);
    std::fclose(handle);
  }
  return true;
}

bool isCandidateFamily(const std::wstring& family, UiFontRole role) {
  std::size_t count = 0;
  const wchar_t* const* names = ui::uiFontFallbackFamilies(role, &count);
  for (std::size_t i = 0; i < count; ++i) {
    if (family == names[i]) return true;
  }
  return false;
}

// A face is only useful if a DirectWrite text format can be created for the pair
// (family, collection) the loader handed out. This is the end-to-end assertion:
// the bytes loading is easy, the name resolving at draw time is the part that
// fails silently.
bool textFormatResolves(const UiFontFace& face, std::string& why) {
  if (face.collection == nullptr) {
    why = "no collection";
    return false;
  }
  if (face.family.empty()) {
    why = "no family name";
    return false;
  }
  Microsoft::WRL::ComPtr<IDWriteFactory> factory;
  const HRESULT hr = ::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                           reinterpret_cast<IUnknown**>(factory.GetAddressOf()));
  if (FAILED(hr)) {
    why = "no DirectWrite factory";
    return false;
  }
  Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
  const HRESULT created = factory->CreateTextFormat(face.family.c_str(), face.collection, DWRITE_FONT_WEIGHT_NORMAL,
                                                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 16.0f,
                                                    L"en-us", format.GetAddressOf());
  if (FAILED(created) || format == nullptr) {
    why = "CreateTextFormat failed for " + narrow(face.family);
    return false;
  }
  return true;
}

void dumpTrace(const char* prefix) {
  for (const std::string& line : ui::uiFontTraceLines()) {
    std::printf("%s%s\n", prefix, line.c_str());
  }
}

// A real installation is the only place the loose-file route meets real bytes, so
// this runs whenever one is found. This installation keeps both faces loose under
// tf/resource, which is what a retail install does; the archive route gets its own
// built fixture below rather than depending on what this machine happens to hold.
void runRealInstallTest(const fs::path& tfRoot) {
  evidence("real-install root=\"" + narrow(tfRoot) + "\"");
  ui::uiThemeUnloadFonts();
  const bool loaded = ui::uiThemeLoadFonts(tfRoot);
  dumpTrace("real ");
  check(loaded, "real install: fonts resolved", narrow(tfRoot));
  if (!loaded) return;
  const UiFontFace& display = ui::uiFontFaceFor(UiFontRole::Display);
  const UiFontFace& body = ui::uiFontFaceFor(UiFontRole::Body);
  check(display.source != UiFontSource::SystemFamily,
        "real install: the display face did not silently fall back to a Windows family", display.note);
  check(body.source != UiFontSource::SystemFamily,
        "real install: the body face did not silently fall back to a Windows family", body.note);
  check(display.familyRegistered, "real install: display family is addressable", display.note);
  check(body.familyRegistered, "real install: body family is addressable", body.note);
  check(ui::uiFontHasGlyph(UiFontRole::Display, 'A'), "real install: display face covers ASCII");
  std::string why;
  check(textFormatResolves(display, why), "real install: a text format resolves for the display face", why);
  check(textFormatResolves(body, why), "real install: a text format resolves for the body face", why);
  if (display.source == UiFontSource::VpkCache) {
    std::error_code error;
    check(fs::is_regular_file(display.file, error) && !error,
          "real install: the extracted display face is on disk", narrow(display.file));
  }
}

// A retail install keeps both faces loose under tf/resource, so an install whose
// faces exist only inside an archive is a fixture this probe has to build. The
// reader's v1 layout is written by hand -- header, directory tree, then the bytes
// each entry names -- and read back through VpkArchive before the loader is asked
// to use it, so a fixture bug can never be mistaken for a loader failure.
bool readFileBytes(const fs::path& path, std::vector<std::uint8_t>& out) {
  std::error_code error;
  const auto size = fs::file_size(path, error);
  if (error) return false;
  out.resize(static_cast<std::size_t>(size));
  std::ifstream file(path, std::ios::binary);
  if (!file) return false;
  return out.empty()
      || static_cast<bool>(file.read(reinterpret_cast<char*>(out.data()),
                                     static_cast<std::streamsize>(out.size())));
}

bool writeVpkArchive(const fs::path& path,
                     const std::vector<std::pair<std::string, std::vector<std::uint8_t>>>& files,
                     std::string& failure) {
  const auto putValue = [](std::vector<std::uint8_t>& out, std::uint32_t value, int width) {
    for (int i = 0; i < width; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xff));
  };
  std::vector<std::uint8_t> tree;
  const auto putName = [&tree](const std::string& name) {
    tree.insert(tree.end(), name.begin(), name.end());
    tree.push_back(0);
  };
  putName("ttf");
  putName("resource");
  std::vector<std::uint8_t> data;
  for (const auto& file : files) {
    putName(file.first);
    putValue(tree, 0, 4);       // crc: the reader does not verify it
    putValue(tree, 0, 2);       // preload bytes: every byte lives in the data section
    putValue(tree, 0x7fff, 2);  // the directory file itself holds the data
    putValue(tree, static_cast<std::uint32_t>(data.size()), 4);
    putValue(tree, static_cast<std::uint32_t>(file.second.size()), 4);
    putValue(tree, 0xffff, 2);
    data.insert(data.end(), file.second.begin(), file.second.end());
  }
  putName("");  // no more file names
  putName("");  // no more paths
  putName("");  // no more extensions
  std::vector<std::uint8_t> bytes;
  putValue(bytes, 0x55aa1234u, 4);
  putValue(bytes, 1u, 4);
  putValue(bytes, static_cast<std::uint32_t>(tree.size()), 4);
  bytes.insert(bytes.end(), tree.begin(), tree.end());
  bytes.insert(bytes.end(), data.begin(), data.end());
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  if (!file) {
    failure = "cannot open " + narrow(path);
    return false;
  }
  file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!file) {
    failure = "cannot write " + narrow(path);
    return false;
  }
  return true;
}

// The scratch root has no resource directory and every store AssetRoot::valid()
// asks for, so the loader can only answer VpkCache here.
void runArchiveExtractionTest(const fs::path& tfRoot) {
  evidence("font-archive: root whose faces exist only inside a VPK");
  const fs::path root = tempRoot("vpk-only-install");
  std::error_code error;
  fs::create_directories(root / L"maps", error);
  if (error) {
    std::printf("skip font-archive cannot create the scratch root: %s\n", error.message().c_str());
    return;
  }
  {
    // hasLooseAsset accepts a store that holds one file, and maps is the store a
    // retail install keeps loose; this file is what makes the root a tf directory.
    std::ofstream placeholder(root / L"maps" / L"placeholder.txt", std::ios::binary | std::ios::trunc);
    placeholder << "ui-theme-probe";
  }
  const std::pair<std::string, const wchar_t*> kFaces[] = {{"tf2build", L"tf2build.ttf"},
                                                           {"tf2secondary", L"tf2secondary.ttf"}};
  std::vector<std::pair<std::string, std::vector<std::uint8_t>>> faces;
  for (const auto& face : kFaces) {
    std::vector<std::uint8_t> bytes;
    if (!readFileBytes(tfRoot / L"resource" / face.second, bytes) || bytes.empty()) {
      std::printf("skip font-archive the installation has no loose resource file to build the fixture from\n");
      return;
    }
    faces.emplace_back(face.first, std::move(bytes));
  }
  std::string failure;
  const fs::path archivePath = root / L"tf2_misc_dir.vpk";
  if (!writeVpkArchive(archivePath, faces, failure)) {
    std::printf("skip font-archive %s\n", failure.c_str());
    return;
  }
  tf2::native::VpkArchive fixture;
  if (!fixture.open(archivePath)) {
    std::printf("skip font-archive the fixture archive does not open\n");
    return;
  }
  evidence("font-archive: wrote " + narrow(archivePath) + " with " + std::to_string(fixture.entryCount())
           + " entries from the installation's loose faces");
  check(fixture.contains("resource/tf2build.ttf") && fixture.contains("resource/tf2secondary.ttf"),
        "archive fixture: both face entries are addressable in the written tree");
  check(fixture.read("resource/tf2build.ttf") == faces[0].second,
        "archive fixture: the display face reads back byte for byte");
  ui::uiThemeUnloadFonts();
  const bool loaded = ui::uiThemeLoadFonts(root);
  dumpTrace("archive ");
  check(loaded, "archive: fonts resolved from the archives");
  for (const UiFontRole role : {UiFontRole::Display, UiFontRole::Body}) {
    const UiFontFace& face = ui::uiFontFaceFor(role);
    const std::string label = std::string(ui::uiFontRoleName(role));
    check(face.source == UiFontSource::VpkCache, label + ": the face was extracted from a VPK", face.note);
    std::error_code fileError;
    check(fs::is_regular_file(face.file, fileError) && !fileError, label + ": the extracted face is on disk",
          narrow(face.file));
    check(face.bytes > 0, label + ": the extracted face is not empty", std::to_string(face.bytes));
    check(face.trueType, label + ": the extracted face is TrueType");
    check(face.glyphCount > 100, label + ": the extracted face has glyphs", std::to_string(face.glyphCount));
    check(face.familyRegistered, label + ": the extracted family is addressable", face.note);
    check(ui::uiFontHasGlyph(role, 'A'), label + ": the extracted face covers ASCII");
    std::string why;
    check(textFormatResolves(face, why), label + ": a text format resolves for the extracted face", why);
  }
}

void collectInstallCandidates(std::vector<fs::path>& out) {
  if (const char* env = std::getenv("TF2_NATIVE_TF_ROOT")) {
    if (env[0] != '\0') out.emplace_back(fs::path(env));
  }
  const fs::path libraries[] = {
      fs::path(L"D:/SteamLibrary"), fs::path(L"C:/Program Files (x86)/Steam"), fs::path(L"C:/Program Files/Steam"),
      fs::path(L"D:/Steam"), fs::path(L"E:/SteamLibrary"),
  };
  for (const fs::path& library : libraries) {
    out.push_back(library / L"steamapps" / L"common" / L"Team Fortress 2" / L"tf");
  }
}

void runFontSelfTest() {
  evidence("font-fallback: install that does not exist");
  const fs::path missing = tempRoot("absent-install");
  ui::uiThemeUnloadFonts();
  const bool fellBack = ui::uiThemeLoadFonts(missing);
  dumpTrace("fallback ");
  check(fellBack, "fallback: fonts resolved without an installation");
  check(ui::uiThemeFonts().directWrite, "fallback: DirectWrite answered");
  for (const UiFontRole role : {UiFontRole::Display, UiFontRole::Body}) {
    const UiFontFace& face = ui::uiFontFaceFor(role);
    const std::string label = std::string(ui::uiFontRoleName(role));
    check(face.source == UiFontSource::SystemFamily, label + ": source is system-family");
    check(face.familyRegistered, label + ": Windows family is addressable", face.note);
    check(isCandidateFamily(face.family, role), label + ": family is one of the documented fallbacks", narrow(face.family));
    check(face.glyphCount > 0, label + ": fallback face reports glyphs");
    check(face.ascent > 0.0f && face.ascent < 1.5f, label + ": fallback ascent is a sane fraction of the em",
          bytesOf(face.ascent));
    check(ui::uiFontHasGlyph(role, 'A'), label + ": fallback covers ASCII");
    std::string why;
    check(textFormatResolves(face, why), label + ": a text format resolves for the fallback face", why);
  }
  const std::vector<std::string> trace = ui::uiFontTraceLines();
  check(trace.size() == 3, "fallback: trace has a summary and two face lines", std::to_string(trace.size()));
  check(!trace.empty() && trace[0].find("state=loaded") != std::string::npos, "fallback: trace reports loaded");

  evidence("font-found: stand-in installation with loose resource files");
  const fs::path standIn = tempRoot("stand-in-install");
  std::string failure;
  const bool prepared = makeStandInInstallation(standIn, failure);
  check(prepared, "found: stand-in installation could be built", failure);
  if (prepared) {
    ui::uiThemeUnloadFonts();
    const bool loaded = ui::uiThemeLoadFonts(standIn);
    dumpTrace("found ");
    check(loaded, "found: fonts resolved from the installation");
    for (const UiFontRole role : {UiFontRole::Display, UiFontRole::Body}) {
      const UiFontFace& face = ui::uiFontFaceFor(role);
      const std::string label = std::string(ui::uiFontRoleName(role));
      check(face.source == UiFontSource::InstalledFile, label + ": source is installed-file");
      const wchar_t* expected = role == UiFontRole::Display ? L"tf2build.ttf" : L"tf2secondary.ttf";
      check(face.file.filename() == expected, label + ": loaded the resource file from the install", narrow(face.file));
      std::error_code error;
      check(face.bytes == fs::file_size(face.file, error) && !error, label + ": byte count matches the file on disk",
            std::to_string(face.bytes));
      check(face.trueType, label + ": file is TrueType");
      check(face.glyphCount > 100, label + ": file has a real glyph count", std::to_string(face.glyphCount));
      check(face.familyRegistered, label + ": file family is addressable in its private collection", face.note);
      check(face.collection != nullptr, label + ": a DirectWrite collection was handed out");
      check(ui::uiFontHasGlyph(role, 'A'), label + ": file face covers ASCII");
      std::string why;
      check(textFormatResolves(face, why), label + ": a text format resolves for the file face", why);
    }
    evidence("found display-family=\"" + narrow(ui::uiFontFaceFor(UiFontRole::Display).family) +
             "\" (the file's own name, not the name the file is supposed to have)");

    // The install is the authority even when a previous load used another root.
    const fs::path emptyInstall = tempRoot("empty-install");
    std::error_code error;
    fs::create_directories(emptyInstall, error);
    ui::uiThemeUnloadFonts();
    const bool emptyLoaded = ui::uiThemeLoadFonts(emptyInstall);
    const bool emptyFellBack = ui::uiFontFaceFor(UiFontRole::Display).source == UiFontSource::SystemFamily;
    check(emptyLoaded && emptyFellBack, "fallback: an installation without font files falls back");
    const bool reloaded = ui::uiThemeLoadFonts(standIn);
    check(reloaded && ui::uiFontFaceFor(UiFontRole::Display).source == UiFontSource::InstalledFile,
          "found: loading the stand-in installation again takes the file route");
    const std::string second = ui::uiFontFaceFor(UiFontRole::Display).note;
    const bool idempotent = ui::uiThemeLoadFonts(standIn) && ui::uiFontFaceFor(UiFontRole::Display).note == second;
    check(idempotent, "found: a repeated load with the same root does not reload");
  }

  evidence("font-corrupt: installation whose font files are garbage");
  const fs::path corruptRoot = tempRoot("corrupt-install");
  std::string corruptFailure;
  const bool corrupted = corruptInstallation(corruptRoot, corruptFailure);
  check(corrupted, "corrupt: corrupt stand-in installation could be built", corruptFailure);
  if (corrupted) {
    ui::uiThemeUnloadFonts();
    const bool loaded = ui::uiThemeLoadFonts(corruptRoot);
    dumpTrace("corrupt ");
    check(loaded, "corrupt: fonts still resolved");
    for (const UiFontRole role : {UiFontRole::Display, UiFontRole::Body}) {
      const UiFontFace& face = ui::uiFontFaceFor(role);
      const std::string label = std::string(ui::uiFontRoleName(role));
      check(face.source == UiFontSource::SystemFamily, label + ": corrupt file falls back to a Windows family");
      check(face.note.find("unusable") != std::string::npos,
            label + ": the trace says why the file was rejected", face.note);
    }
  }

  evidence("font-unload: unloading forgets the faces");
  ui::uiThemeUnloadFonts();
  const std::vector<std::string> unloadedTrace = ui::uiFontTraceLines();
  check(unloadedTrace.size() == 1 && unloadedTrace[0].find("state=not-loaded") != std::string::npos,
        "unload: trace reports not-loaded");
  check(!ui::uiFontHasGlyph(UiFontRole::Display, 'A'), "unload: no glyph answers after unloading");
  check(!ui::uiThemeFonts().resolved, "unload: the set no longer claims to be resolved");
}

}  // namespace

int main(int argc, char** argv) {
  std::printf("ui_theme_probe -- UI-11 colour tokens and TF2 font detection\n");
  fs::path tfRoot;
  bool explicitRoot = false;
  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    if (argument == "--tf-root" && i + 1 < argc) {
      tfRoot = fs::path(argv[++i]);
      explicitRoot = true;
      continue;
    }
    std::printf("ui_theme_probe: unknown argument %s\n", argument.c_str());
    return 2;
  }

  runColourSelfTest();

  if (explicitRoot) {
    std::printf("colours: dump\n");
    runColourDump();
    runRealInstallTest(tfRoot);
    runArchiveExtractionTest(tfRoot);
  } else {
    runFontSelfTest();
    std::vector<fs::path> candidates;
    collectInstallCandidates(candidates);
    const tf2::native::AssetRoot installed = tf2::native::AssetRoot::findInstalled(candidates);
    if (installed.valid()) {
      runRealInstallTest(installed.tfDirectory);
      runArchiveExtractionTest(installed.tfDirectory);
    } else {
      std::printf("skip real-install no Team Fortress 2 installation found under %zu candidate roots\n",
                  candidates.size());
    }
  }

  std::printf("probe failures=%d\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
