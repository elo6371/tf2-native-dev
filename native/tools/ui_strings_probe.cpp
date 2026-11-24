// ui_strings_probe -- the UI-10 string table, asserted without a window.
//
// WHY A PROBE AND NOT ONLY THE TABLE
//   "Every enum entry is non-empty" is not enough to trust a string table. The
//   failures that would reach a user are a row that was never written, two rows
//   that share a key, an English column that quietly became Chinese, a UTF-8
//   conversion that drops a byte, and a language switch that changes nothing.
//   Each of those has a deterministic answer, so this probe asserts it directly
//   against the shipped table: it reads kUiTextIdCount entries, decodes every
//   UTF-8 string back to UTF-16 and compares the result with the wide column.
//
// WHAT IT REFUSES TO BE
//   It never reports a count without a control: the "every id has a row" check
//   is paired with a spot check of exact bytes for MenuFile and TextTickFormat,
//   so a table that returns "" for every id cannot pass by producing zeros.
//
// LINT MODE
//   --lint FILE... fails on any non-ASCII byte in the named files. The rule it
//   enforces is the design doc's: interface copy lives in ui_strings.cpp, every
//   other UI source file is ASCII and calls uiText()/uiTextWide(). The probe
//   deliberately does not decide WHICH files to scan -- a shell gate passes the
//   file list, so this stays a tool, not a policy that guesses.
//
// USAGE
//   ui_strings_probe [--dump]
//   ui_strings_probe --lint FILE [FILE...]
//   --dump also prints one line per row (key, both languages) as evidence.
//   Prints key=value lines; exit 0 only when every self-assertion held.

#include "ui_strings.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool condition, const char* label, const std::string& detail = {}) {
  if (condition) {
    std::printf("ok %s%s%s\n", label, detail.empty() ? "" : " ", detail.c_str());
    return;
  }
  ++g_failures;
  std::printf("FAIL %s%s%s\n", label, detail.empty() ? "" : " ", detail.c_str());
}

bool asciiText(const char* text) {
  if (!text) return false;
  for (const char* at = text; *at != 0; ++at) {
    if (static_cast<unsigned char>(*at) >= 0x80u) return false;
  }
  return true;
}

bool asciiWide(const wchar_t* text) {
  if (!text) return false;
  for (const wchar_t* at = text; *at != 0; ++at) {
    if (static_cast<std::uint32_t>(*at) >= 0x80u) return false;
  }
  return true;
}

bool hasCjk(const wchar_t* text) {
  if (!text) return false;
  for (const wchar_t* at = text; *at != 0; ++at) {
    const std::uint32_t code = static_cast<std::uint32_t>(*at);
    if ((code >= 0x3400u && code <= 0x4DBFu) || (code >= 0x4E00u && code <= 0x9FFFu)
      || (code >= 0xF900u && code <= 0xFAFFu)) {
      return true;
    }
  }
  return false;
}

// A key is the trace-visible ASCII identity of an entry, so it may not contain
// whitespace or a separator the trace grammar already uses.
bool validKey(const char* key) {
  if (!key || *key == 0) return false;
  for (const char* at = key; *at != 0; ++at) {
    const char c = *at;
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
      || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
    if (!ok) return false;
  }
  return true;
}

// Strict UTF-8 decode: rejects overlong forms, truncated sequences, surrogate
// code points and anything above U+10FFFF. The probe compares the result with
// the wide column, so a byte lost by the encoder cannot hide.
bool decodeUtf8(const std::string& bytes, std::wstring& out) {
  out.clear();
  std::size_t at = 0;
  while (at < bytes.size()) {
    const unsigned char lead = static_cast<unsigned char>(bytes[at]);
    std::uint32_t code = 0;
    std::size_t extra = 0;
    if (lead < 0x80u) {
      code = lead;
    } else if ((lead & 0xE0u) == 0xC0u) {
      code = lead & 0x1Fu;
      extra = 1;
    } else if ((lead & 0xF0u) == 0xE0u) {
      code = lead & 0x0Fu;
      extra = 2;
    } else if ((lead & 0xF8u) == 0xF0u) {
      code = lead & 0x07u;
      extra = 3;
    } else {
      return false;
    }
    if (extra > bytes.size() - at - 1) return false;
    for (std::size_t step = 1; step <= extra; ++step) {
      const unsigned char next = static_cast<unsigned char>(bytes[at + step]);
      if ((next & 0xC0u) != 0x80u) return false;
      code = (code << 6) | (next & 0x3Fu);
    }
    if (extra == 1 && code < 0x80u) return false;
    if (extra == 2 && code < 0x800u) return false;
    if (extra == 3 && code < 0x10000u) return false;
    if (code > 0x10FFFFu) return false;
    if (code >= 0xD800u && code <= 0xDFFFu) return false;
    if (code >= 0x10000u) {
      const std::uint32_t rest = code - 0x10000u;
      out.push_back(static_cast<wchar_t>(0xD800u + (rest >> 10)));
      out.push_back(static_cast<wchar_t>(0xDC00u + (rest & 0x3FFu)));
    } else {
      out.push_back(static_cast<wchar_t>(code));
    }
    at += extra + 1;
  }
  return true;
}

std::wstring wideOf(const wchar_t* text) { return text ? std::wstring(text) : std::wstring(); }

void lintFile(const std::string& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    check(false, "lint-read", "file=" + path);
    return;
  }
  const std::string bytes((std::istreambuf_iterator<char>(input)),
    std::istreambuf_iterator<char>());
  std::size_t line = 1;
  std::size_t hits = 0;
  for (const char raw : bytes) {
    if (raw == '\n') {
      ++line;
      continue;
    }
    if (static_cast<unsigned char>(raw) >= 0x80u) {
      ++hits;
      if (hits <= 20) {
        std::printf("lint-hit file=%s line=%zu byte=0x%02X\n", path.c_str(), line,
          static_cast<unsigned>(static_cast<unsigned char>(raw)));
      }
    }
  }
  check(hits == 0, "lint-ascii",
    "file=" + path + " hits=" + std::to_string(hits) + " bytes=" + std::to_string(bytes.size()));
}

void dumpTable() {
  for (std::size_t slot = 0; slot < tf2::native::kUiTextIdCount; ++slot) {
    const auto id = static_cast<tf2::native::UiTextId>(slot);
    std::printf("text key=%s zh=%s en=%s\n", tf2::native::uiTextKey(id),
      tf2::native::uiTextFor(id, tf2::native::UiLanguage::Zh),
      tf2::native::uiTextFor(id, tf2::native::UiLanguage::En));
  }
}

void selfTest(bool dump) {
  using namespace tf2::native;
  const std::size_t count = kUiTextIdCount;
  check(count > 0, "table-non-empty", "ids=" + std::to_string(count));

  std::size_t badKey = 0;
  std::size_t emptyZh = 0;
  std::size_t emptyEn = 0;
  std::size_t enNotAscii = 0;
  std::size_t badUtf8 = 0;
  std::size_t wideMismatch = 0;
  std::size_t cjkZh = 0;
  std::size_t defaultMismatch = 0;
  std::set<std::string> keys;

  for (std::size_t slot = 0; slot < count; ++slot) {
    const auto id = static_cast<UiTextId>(slot);
    const char* key = uiTextKey(id);
    const wchar_t* zh = uiTextWideFor(id, UiLanguage::Zh);
    const wchar_t* en = uiTextWideFor(id, UiLanguage::En);
    if (!validKey(key)) {
      ++badKey;
      if (badKey <= 10) std::printf("FAIL text-key id=%zu key=%s\n", slot, key ? key : "(null)");
    } else {
      keys.insert(key);
    }
    if (wideOf(zh).empty()) {
      ++emptyZh;
      if (emptyZh <= 10) std::printf("FAIL text-zh-empty id=%zu key=%s\n", slot, key);
    }
    if (wideOf(en).empty()) {
      ++emptyEn;
      if (emptyEn <= 10) std::printf("FAIL text-en-empty id=%zu key=%s\n", slot, key);
    }
    if (!asciiWide(en)) {
      ++enNotAscii;
      if (enNotAscii <= 10) std::printf("FAIL text-en-nonascii id=%zu key=%s\n", slot, key);
    }
    if (hasCjk(zh)) ++cjkZh;

    for (const UiLanguage language : {UiLanguage::Zh, UiLanguage::En}) {
      const std::wstring expected = wideOf(uiTextWideFor(id, language));
      std::wstring decoded;
      if (!decodeUtf8(uiTextFor(id, language), decoded)) {
        ++badUtf8;
        if (badUtf8 <= 10) std::printf("FAIL text-utf8 id=%zu key=%s lang=%s\n", slot, key,
          uiLanguageName(language));
      } else if (decoded != expected) {
        ++wideMismatch;
        if (wideMismatch <= 10) std::printf("FAIL text-roundtrip id=%zu key=%s lang=%s\n", slot,
          key, uiLanguageName(language));
      }
    }

    if (uiTextWide(id) != zh || std::strcmp(uiText(id), uiTextFor(id, UiLanguage::Zh)) != 0) {
      ++defaultMismatch;
      if (defaultMismatch <= 10) std::printf("FAIL text-default id=%zu key=%s\n", slot, key);
    }
  }

  check(badKey == 0, "keys-valid", "bad=" + std::to_string(badKey));
  check(keys.size() == count, "keys-unique",
    "unique=" + std::to_string(keys.size()) + " ids=" + std::to_string(count));
  check(emptyZh == 0, "zh-non-empty", "empty=" + std::to_string(emptyZh));
  check(emptyEn == 0, "en-non-empty", "empty=" + std::to_string(emptyEn));
  check(enNotAscii == 0, "en-ascii", "nonascii=" + std::to_string(enNotAscii));
  check(badUtf8 == 0, "utf8-valid", "invalid=" + std::to_string(badUtf8));
  check(wideMismatch == 0, "utf8-matches-wide", "mismatch=" + std::to_string(wideMismatch));
  check(defaultMismatch == 0, "default-is-zh", "mismatch=" + std::to_string(defaultMismatch));
  // A table that is accidentally English would still be "non-empty"; the
  // shipped default is Chinese, so the Chinese column must actually be Chinese.
  check(cjkZh * 10 >= count * 9, "zh-mostly-cjk",
    "cjk=" + std::to_string(cjkZh) + " ids=" + std::to_string(count));

  // Spot checks with exact bytes: the counts above say "all", these say "what".
  check(std::strcmp(uiTextKey(UiTextId::MenuFile), "menu.file") == 0, "key-menu-file");
  check(std::strcmp(uiText(UiTextId::MenuFile), "\xE6\x96\x87\xE4\xBB\xB6") == 0,
    "utf8-menu-file");
  check(wideOf(uiTextWide(UiTextId::MenuFile)) == std::wstring(L"\u6587\u4EF6"),
    "wide-menu-file");
  check(std::strcmp(uiText(UiTextId::TextTickFormat), "tick %d/%d") == 0, "utf8-tick-format",
    std::string("value=") + uiText(UiTextId::TextTickFormat));
  check(std::strcmp(uiTextFor(UiTextId::MenuFile, UiLanguage::En), "File") == 0, "utf8-english");

  // Stable pointers: uiText() derives its bytes once, so a caller may keep the
  // pointer across frames.
  check(uiText(UiTextId::MenuFile) == uiText(UiTextId::MenuFile), "utf8-pointer-stable");
  check(uiTextWide(UiTextId::MenuFile) == uiTextWide(UiTextId::MenuFile), "wide-pointer-stable");

  // Out-of-range ids are answered, not undefined.
  const auto outside = static_cast<UiTextId>(0xFFFFu);
  check(std::strcmp(uiText(outside), "") == 0, "out-of-range-utf8-empty");
  check(wideOf(uiTextWide(outside)).empty(), "out-of-range-wide-empty");
  check(std::strcmp(uiTextKey(outside), "") == 0, "out-of-range-key-empty");
  check(std::strcmp(uiText(static_cast<UiTextId>(count)), "") == 0, "count-id-empty");

  // Language selection: Chinese is the shipped default, English is reachable
  // and switches both accessors, and the name parser refuses anything else.
  check(uiLanguage() == UiLanguage::Zh, "default-language-zh");
  setUiLanguage(UiLanguage::En);
  check(uiLanguage() == UiLanguage::En, "language-switch-en");
  check(std::strcmp(uiText(UiTextId::MenuFile), "File") == 0, "switch-utf8");
  check(wideOf(uiTextWide(UiTextId::MenuFile)) == std::wstring(L"File"), "switch-wide");
  setUiLanguage(UiLanguage::Zh);
  check(std::strcmp(uiText(UiTextId::MenuFile), "\xE6\x96\x87\xE4\xBB\xB6") == 0,
    "language-restored");

  check(std::strcmp(uiLanguageName(UiLanguage::Zh), "zh") == 0, "language-name-zh");
  check(std::strcmp(uiLanguageName(UiLanguage::En), "en") == 0, "language-name-en");
  UiLanguage parsed = UiLanguage::Zh;
  check(uiLanguageFromName("EN", parsed) && parsed == UiLanguage::En, "language-parse-en");
  check(uiLanguageFromName("Zh", parsed) && parsed == UiLanguage::Zh, "language-parse-zh");
  parsed = UiLanguage::Zh;
  check(!uiLanguageFromName("fr", parsed) && parsed == UiLanguage::Zh, "language-parse-refused");
  check(!uiLanguageFromName("", parsed), "language-parse-empty-refused");
  check(!uiLanguageFromName("zh-CN", parsed), "language-parse-variant-refused");

  if (dump) dumpTable();
}

}  // namespace

int main(int argc, char** argv) {
  bool dump = false;
  std::vector<std::string> files;
  for (int at = 1; at < argc; ++at) {
    const std::string arg = argv[at];
    if (arg == "--dump") {
      dump = true;
    } else if (arg == "--lint") {
      for (++at; at < argc; ++at) files.push_back(argv[at]);
    } else if (arg == "--help" || arg == "-h") {
      std::printf("usage: ui_strings_probe [--dump] | --lint FILE [FILE...]\n");
      return 0;
    } else {
      std::printf("unknown argument: %s\n", arg.c_str());
      return 2;
    }
  }

  if (!files.empty()) {
    for (const std::string& file : files) lintFile(file);
    std::printf("ui-strings-lint: files=%zu failures=%d\n", files.size(), g_failures);
    return g_failures == 0 ? 0 : 1;
  }

  selfTest(dump);
  std::printf("ui-strings: ids=%zu failures=%d ok=%d\n", tf2::native::kUiTextIdCount,
    g_failures, g_failures == 0 ? 1 : 0);
  return g_failures == 0 ? 0 : 1;
}
