#include "item_schema.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string_view>
#include <unordered_set>

namespace tf2::native {
namespace {

bool parseIndex(std::string_view text, int& result) {
  const auto* begin = text.data();
  const auto* end = begin + text.size();
  auto parsed = std::from_chars(begin, end, result);
  return parsed.ec == std::errc{} && parsed.ptr == end;
}

constexpr std::array<std::string_view, 3> kBodygroupVisualSections{"visuals", "visuals_red", "visuals_blu"};

std::size_t bodygroupTeamSection(int team) {
  if (team == 2) return 1;
  if (team == 3) return 2;
  return 0;
}

std::string bodygroupKey(std::string name) {
  for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return name;
}

struct BodygroupSection {
  bool present = false;
  std::string base;
  std::map<std::string, int> rules;
};

struct BodygroupDeclarations {
  std::array<BodygroupSection, kBodygroupVisualSections.size()> sections;
  std::vector<std::pair<std::string, std::vector<std::string>>> styles;

  bool empty() const {
    if (!styles.empty()) return false;
    for (const auto& s : sections) {
      if (s.present) return false;
    }
    return true;
  }
};

void mergeBodygroupDeclarations(const BodygroupDeclarations& src, BodygroupDeclarations& dst) {
  for (std::size_t i = 0; i < src.sections.size(); ++i) {
    const auto& inSec = src.sections[i];
    if (!inSec.present) continue;
    auto& outSec = dst.sections[i];
    outSec.present = true;
    if (!inSec.base.empty()) outSec.base = inSec.base;
    for (const auto& [name, state] : inSec.rules) outSec.rules[name] = state;
  }
  for (const auto& [styleKey, hides] : src.styles) {
    auto found = std::find_if(dst.styles.begin(), dst.styles.end(),
      [&](const auto& prev) { return prev.first == styleKey; });
    if (found == dst.styles.end()) {
      dst.styles.emplace_back(styleKey, hides);
    } else {
      found->second.insert(found->second.end(), hides.begin(), hides.end());
    }
  }
}

struct PrefabBodygroupInfo {
  std::string prefab;
  BodygroupDeclarations decl;
};

void collectPrefabBodygroups(const std::string& prefabField,
    const std::unordered_map<std::string, PrefabBodygroupInfo>& prefabs,
    std::unordered_set<std::string>& chain, BodygroupDeclarations& output) {
  if (prefabField.empty()) return;
  std::vector<std::string> names;
  std::size_t start = 0;
  while (start < prefabField.size()) {
    while (start < prefabField.size() && std::isspace(static_cast<unsigned char>(prefabField[start]))) ++start;
    if (start >= prefabField.size()) break;
    const auto end = prefabField.find_first_of(" \t\r\n", start);
    names.push_back(prefabField.substr(start, end == std::string::npos ? end : end - start));
    if (end == std::string::npos) break;
    start = end;
  }
  // Source layers complete prefab trees right to left, then the item itself.
  for (auto it = names.rbegin(); it != names.rend(); ++it) {
    if (!chain.insert(*it).second) continue;
    const auto found = prefabs.find(*it);
    if (found != prefabs.end()) {
      collectPrefabBodygroups(found->second.prefab, prefabs, chain, output);
      mergeBodygroupDeclarations(found->second.decl, output);
    }
    chain.erase(*it);
  }
}

// Zero-DOM streaming KeyValues parser: reads only prefabs/paint_kits/items directly
// from the raw file buffer and skips all other blocks with zero heap allocations.
class StreamingKvParser {
public:
  explicit StreamingKvParser(std::string_view text) : text_(text) {}

  bool skipSpaceAndComments() {
    const std::size_t n = text_.size();
    for (;;) {
      while (pos_ < n && (text_[pos_] == ' ' || text_[pos_] == '\t'
             || text_[pos_] == '\r' || text_[pos_] == '\n')) ++pos_;
      if (pos_ + 1 < n && text_[pos_] == '/' && text_[pos_ + 1] == '/') {
        pos_ += 2;
        while (pos_ < n && text_[pos_] != '\n') ++pos_;
        continue;
      }
      return pos_ < n;
    }
  }

  bool peekChar(char ch) {
    skipSpaceAndComments();
    return pos_ < text_.size() && text_[pos_] == ch;
  }

  bool consumeOpenBrace() {
    skipSpaceAndComments();
    if (pos_ < text_.size() && text_[pos_] == '{') {
      ++pos_;
      return true;
    }
    return false;
  }

  bool consumeCloseBrace() {
    skipSpaceAndComments();
    if (pos_ < text_.size() && text_[pos_] == '}') {
      ++pos_;
      return true;
    }
    return false;
  }

  bool atEnd() {
    return !skipSpaceAndComments();
  }

  bool readToken(std::string& out, std::string& error) {
    skipSpaceAndComments();
    const std::size_t n = text_.size();
    if (pos_ >= n) { error = "unexpected end of KeyValues"; return false; }
    if (text_[pos_] == '"') {
      ++pos_;
      const std::size_t start = pos_;
      bool hasEscape = false;
      while (pos_ < n) {
        const char c = text_[pos_];
        if (c == '"') {
          if (!hasEscape) {
            out.assign(text_.data() + start, pos_ - start);
          }
          ++pos_;
          return true;
        }
        if (c == '\\') {
          if (!hasEscape) {
            hasEscape = true;
            out.assign(text_.data() + start, pos_ - start);
          }
          ++pos_;
          if (pos_ < n) {
            const char escaped = text_[pos_++];
            out.push_back(escaped == 'n' ? '\n' : escaped);
          }
          continue;
        }
        if (hasEscape) out.push_back(c);
        ++pos_;
      }
      error = "unterminated quoted token";
      return false;
    }
    const std::size_t begin = pos_;
    while (pos_ < n && text_[pos_] != '{' && text_[pos_] != '}'
           && text_[pos_] != ' ' && text_[pos_] != '\t' && text_[pos_] != '\r'
           && text_[pos_] != '\n') ++pos_;
    if (begin == pos_) { error = "empty KeyValues token"; return false; }
    out.assign(text_.data() + begin, pos_ - begin);
    return true;
  }

  bool skipToken(std::string& error) {
    skipSpaceAndComments();
    const std::size_t n = text_.size();
    if (pos_ >= n) { error = "unexpected end of KeyValues"; return false; }
    if (text_[pos_] == '"') {
      ++pos_;
      while (pos_ < n) {
        const char c = text_[pos_++];
        if (c == '"') return true;
        if (c == '\\' && pos_ < n) ++pos_;
      }
      error = "unterminated quoted token";
      return false;
    }
    const std::size_t begin = pos_;
    while (pos_ < n && text_[pos_] != '{' && text_[pos_] != '}'
           && text_[pos_] != ' ' && text_[pos_] != '\t' && text_[pos_] != '\r'
           && text_[pos_] != '\n') ++pos_;
    if (begin == pos_) { error = "empty KeyValues token"; return false; }
    return true;
  }

  // Assumes opening '{' has already been consumed.
  bool skipBlock(std::string& error) {
    std::size_t depth = 1;
    while (depth > 0) {
      skipSpaceAndComments();
      if (pos_ >= text_.size()) { error = "unterminated KeyValues block"; return false; }
      if (text_[pos_] == '}') {
        ++pos_;
        --depth;
        continue;
      }
      if (!skipToken(error)) return false;
      skipSpaceAndComments();
      if (pos_ < text_.size() && text_[pos_] == '{') {
        ++pos_;
        ++depth;
      } else {
        if (!skipToken(error)) return false;
      }
    }
    return true;
  }

  bool skipValueOrBlock(std::string& error) {
    if (consumeOpenBrace()) return skipBlock(error);
    return skipToken(error);
  }

  bool parseFlatMap(std::unordered_map<std::string, std::string>& output, std::string& error) {
    std::string k, v;
    for (;;) {
      if (consumeCloseBrace()) return true;
      if (atEnd()) { error = "unterminated KeyValues block"; return false; }
      if (!readToken(k, error)) return false;
      if (consumeOpenBrace()) {
        if (!skipBlock(error)) return false;
      } else {
        if (!readToken(v, error)) return false;
        output[std::move(k)] = std::move(v);
      }
    }
  }

  static void setFlatKv(std::vector<std::pair<std::string, std::string>>& out,
      std::string key, std::string val) {
    for (auto& kv : out) {
      if (kv.first == key) { kv.second = std::move(val); return; }
    }
    out.emplace_back(std::move(key), std::move(val));
  }

  bool parseLeavesRecursive(const std::string& prefix,
      std::vector<std::pair<std::string, std::string>>& output, std::string& error) {
    std::string k, v;
    for (;;) {
      if (consumeCloseBrace()) return true;
      if (atEnd()) { error = "unterminated KeyValues block"; return false; }
      if (!readToken(k, error)) return false;
      const std::string fullKey = prefix.empty() ? k : (prefix + "." + k);
      if (consumeOpenBrace()) {
        if (!parseLeavesRecursive(fullKey, output, error)) return false;
      } else {
        if (!readToken(v, error)) return false;
        setFlatKv(output, fullKey, std::move(v));
      }
    }
  }

  bool parseVisualsBlock(std::size_t sectionIndex,
      std::vector<std::pair<std::string, std::string>>* visualsLeaves,
      int* outSkin, BodygroupDeclarations& decl, std::string& error) {
    auto& section = decl.sections[sectionIndex];
    section.present = true;
    bool seenBase = false;
    bool seenSkin = false;
    bool seenPlayerBodygroups = false;
    bool seenStyles = false;
    std::string k, v;
    for (;;) {
      if (consumeCloseBrace()) return true;
      if (atEnd()) { error = "unterminated KeyValues block"; return false; }
      if (!readToken(k, error)) return false;
      if (consumeOpenBrace()) {
        if (k == "player_bodygroups" && !seenPlayerBodygroups) {
          seenPlayerBodygroups = true;
          std::string gk, gv;
          for (;;) {
            if (consumeCloseBrace()) break;
            if (atEnd()) { error = "unterminated KeyValues block"; return false; }
            if (!readToken(gk, error)) return false;
            if (consumeOpenBrace()) {
              if (visualsLeaves) {
                if (!parseLeavesRecursive("player_bodygroups." + gk, *visualsLeaves, error)) return false;
              } else {
                if (!skipBlock(error)) return false;
              }
            } else {
              if (!readToken(gv, error)) return false;
              if (visualsLeaves) setFlatKv(*visualsLeaves, "player_bodygroups." + gk, gv);
              int state = 0;
              if (parseIndex(gv, state)) {
                section.rules[bodygroupKey(gk)] = state;
              }
            }
          }
        } else if (sectionIndex == 0 && k == "styles" && !seenStyles) {
          seenStyles = true;
          std::string sk, fk, fv;
          for (;;) {
            if (consumeCloseBrace()) break;
            if (atEnd()) { error = "unterminated KeyValues block"; return false; }
            if (!readToken(sk, error)) return false;
            auto foundStyle = std::find_if(decl.styles.begin(), decl.styles.end(),
              [&](const auto& previous) { return previous.first == sk; });
            if (foundStyle == decl.styles.end()) {
              decl.styles.emplace_back(sk, std::vector<std::string>{});
              foundStyle = std::prev(decl.styles.end());
            }
            if (consumeOpenBrace()) {
              const std::string stylePrefix = visualsLeaves ? ("styles." + sk) : std::string{};
              bool seenAdditional = false;
              for (;;) {
                if (consumeCloseBrace()) break;
                if (atEnd()) { error = "unterminated KeyValues block"; return false; }
                if (!readToken(fk, error)) return false;
                if (consumeOpenBrace()) {
                  if (fk == "additional_hidden_bodygroups" && !seenAdditional) {
                    seenAdditional = true;
                    std::string bk, bv;
                    for (;;) {
                      if (consumeCloseBrace()) break;
                      if (atEnd()) { error = "unterminated KeyValues block"; return false; }
                      if (!readToken(bk, error)) return false;
                      foundStyle->second.push_back(bodygroupKey(bk));
                      if (consumeOpenBrace()) {
                        if (visualsLeaves) {
                          if (!parseLeavesRecursive(stylePrefix + ".additional_hidden_bodygroups." + bk, *visualsLeaves, error)) return false;
                        } else {
                          if (!skipBlock(error)) return false;
                        }
                      } else {
                        if (!readToken(bv, error)) return false;
                        if (visualsLeaves) setFlatKv(*visualsLeaves, stylePrefix + ".additional_hidden_bodygroups." + bk, std::move(bv));
                      }
                    }
                  } else if (visualsLeaves) {
                    if (!parseLeavesRecursive(stylePrefix + "." + fk, *visualsLeaves, error)) return false;
                  } else {
                    if (!skipBlock(error)) return false;
                  }
                } else {
                  if (!readToken(fv, error)) return false;
                  if (visualsLeaves) setFlatKv(*visualsLeaves, stylePrefix + "." + fk, std::move(fv));
                }
              }
            } else {
              if (!readToken(fv, error)) return false;
              if (visualsLeaves) setFlatKv(*visualsLeaves, "styles." + sk, std::move(fv));
            }
          }
        } else if (visualsLeaves) {
          if (!parseLeavesRecursive(k, *visualsLeaves, error)) return false;
        } else {
          if (!skipBlock(error)) return false;
        }
      } else {
        if (!readToken(v, error)) return false;
        if (!seenBase && k == "use_visualsblock_as_base") {
          seenBase = true;
          section.base = v;
        }
        if (outSkin && !seenSkin && k == "skin") {
          seenSkin = true;
          int parsedSkin = -1;
          if (parseIndex(v, parsedSkin)) *outSkin = parsedSkin;
        }
        if (visualsLeaves) setFlatKv(*visualsLeaves, std::move(k), std::move(v));
      }
    }
  }

  bool parsePaintKitBlock(int id, PaintKitEntry& out, std::string& error) {
    out = {};
    out.id = id;
    bool seenName = false;
    bool seenDesc = false;
    std::string k, v;
    for (;;) {
      if (consumeCloseBrace()) return true;
      if (atEnd()) { error = "unterminated KeyValues block"; return false; }
      if (!readToken(k, error)) return false;
      if (consumeOpenBrace()) {
        if (!skipBlock(error)) return false;
      } else {
        if (!readToken(v, error)) return false;
        if (!seenName && k == "name") { seenName = true; out.name = v; }
        if (!seenDesc && k == "description_string") { seenDesc = true; out.description = v; }
        setFlatKv(out.fields, std::move(k), std::move(v));
      }
    }
  }

  bool parseEntryBlock(ItemSchemaEntry& entry, BodygroupDeclarations& decl, bool isItem, std::string& error) {
    int baseSkin = -1;
    int bluSkin = -1;
    int blueSkin = -1;
    BodygroupDeclarations blueFallbackDecl;
    bool seenVisuals = false;
    bool seenVisualsRed = false;
    bool seenVisualsBlu = false;
    bool seenVisualsBlue = false;
    bool seenPerClass = false;
    bool seenStaticAttrs = false;
    std::string k, v;
    for (;;) {
      if (consumeCloseBrace()) break;
      if (atEnd()) { error = "unterminated KeyValues block"; return false; }
      if (!readToken(k, error)) return false;
      if (consumeOpenBrace()) {
        if (k == "model_player_per_class" && !seenPerClass) {
          seenPerClass = true;
          if (!parseFlatMap(entry.modelPlayerPerClass, error)) return false;
        } else if (k == "visuals" && !seenVisuals) {
          seenVisuals = true;
          if (!parseVisualsBlock(0, &entry.visuals, isItem ? &baseSkin : nullptr, decl, error)) return false;
        } else if (k == "visuals_red" && !seenVisualsRed) {
          seenVisualsRed = true;
          if (!parseVisualsBlock(1, nullptr, isItem ? &entry.skinRed : nullptr, decl, error)) return false;
        } else if (k == "visuals_blu" && !seenVisualsBlu) {
          seenVisualsBlu = true;
          if (!parseVisualsBlock(2, nullptr, isItem ? &bluSkin : nullptr, decl, error)) return false;
        } else if (k == "visuals_blue" && !seenVisualsBlue) {
          seenVisualsBlue = true;
          if (!parseVisualsBlock(2, nullptr, isItem ? &blueSkin : nullptr, blueFallbackDecl, error)) return false;
        } else if (isItem && k == "static_attrs" && !seenStaticAttrs) {
          seenStaticAttrs = true;
          bool seenAus = false;
          std::string ak, av;
          for (;;) {
            if (consumeCloseBrace()) break;
            if (atEnd()) { error = "unterminated KeyValues block"; return false; }
            if (!readToken(ak, error)) return false;
            if (consumeOpenBrace()) {
              if (!skipBlock(error)) return false;
            } else {
              if (!readToken(av, error)) return false;
              if (!seenAus && ak == "is australium item") {
                seenAus = true;
                int flag = 0;
                if (parseIndex(av, flag) && flag != 0) entry.isAustralium = true;
              }
            }
          }
        } else {
          if (!skipBlock(error)) return false;
        }
      } else {
        if (!readToken(v, error)) return false;
        if (isItem && k == "item_name") { if (entry.itemName.empty()) entry.itemName = std::move(v); }
        else if (k == "item_class") { if (entry.itemClass.empty()) entry.itemClass = std::move(v); }
        else if (k == "anim_slot") { if (entry.animationSlot.empty()) entry.animationSlot = std::move(v); }
        else if (k == "item_slot") { if (entry.itemSlot.empty()) entry.itemSlot = std::move(v); }
        else if (k == "model_player") { if (entry.modelPlayer.empty()) entry.modelPlayer = std::move(v); }
        else if (k == "model_world") { if (entry.modelWorld.empty()) entry.modelWorld = std::move(v); }
        else if (k == "extra_wearable") { if (entry.extraWearable.empty()) entry.extraWearable = std::move(v); }
        else if (k == "extra_wearable_vm") { if (entry.extraWearableVm.empty()) entry.extraWearableVm = std::move(v); }
        else if (k == "prefab") { if (entry.prefab.empty()) entry.prefab = std::move(v); }
        else if (k == "holiday_restriction") { if (entry.holidayRestriction.empty()) entry.holidayRestriction = std::move(v); }
      }
    }
    if (!seenVisualsBlu && seenVisualsBlue) {
      decl.sections[2] = std::move(blueFallbackDecl.sections[2]);
    }
    if (isItem) {
      entry.skinBlu = bluSkin >= 0 ? bluSkin : blueSkin;
      if (entry.skinRed < 0) entry.skinRed = baseSkin;
      if (entry.skinBlu < 0) entry.skinBlu = baseSkin;
      entry.hasExplicitModel = !entry.modelPlayer.empty() || !entry.modelWorld.empty()
        || !entry.modelPlayerPerClass.empty();
    }
    return true;
  }

private:
  std::string_view text_;
  std::size_t pos_ = 0;
};

} // namespace

std::unique_ptr<ItemSchema> ItemSchema::load(const std::filesystem::path& path,
                                             std::string& error) {
  std::ifstream input(path, std::ios::binary | std::ios::ate);
  if (!input) { error = "cannot open items_game.txt: " + path.string(); return nullptr; }
  const auto fileSize = input.tellg();
  if (fileSize < 0) { error = "cannot read items_game.txt size: " + path.string(); return nullptr; }
  std::string rawText(static_cast<std::size_t>(fileSize), '\0');
  input.seekg(0, std::ios::beg);
  if (fileSize > 0 && !input.read(rawText.data(), fileSize)) {
    error = "cannot read items_game.txt: " + path.string();
    return nullptr;
  }
  input.close();

  auto schema = std::unique_ptr<ItemSchema>(new ItemSchema());
  schema->sourcePath_ = path;
  schema->prefabs_.reserve(1024u);
  schema->paintKits_.reserve(512u);
  schema->entries_.reserve(8192u);

  std::unordered_map<std::string, PrefabBodygroupInfo> prefabBodygroups;
  prefabBodygroups.reserve(512u);
  struct PendingItemBodygroup {
    int id = -1;
    std::string prefab;
    BodygroupDeclarations ownDecl;
  };
  std::vector<PendingItemBodygroup> pendingBodygroups;
  pendingBodygroups.reserve(2048u);

  bool foundItemsGame = false;
  bool foundItemsBlock = false;
  {
    StreamingKvParser parser(rawText);
    std::string topKey;
    while (!parser.atEnd()) {
      if (!parser.readToken(topKey, error)) return nullptr;
      if (topKey == "items_game" && !foundItemsGame && parser.consumeOpenBrace()) {
        foundItemsGame = true;
        bool seenPrefabs = false;
        bool seenPaintKits = false;
        bool seenItems = false;
        std::string secKey;
        for (;;) {
          if (parser.consumeCloseBrace()) break;
          if (parser.atEnd()) { error = "unterminated KeyValues block"; return nullptr; }
          if (!parser.readToken(secKey, error)) return nullptr;
          if (secKey == "prefabs" && !seenPrefabs && parser.consumeOpenBrace()) {
            seenPrefabs = true;
            std::string pk;
            for (;;) {
              if (parser.consumeCloseBrace()) break;
              if (parser.atEnd()) { error = "unterminated KeyValues block"; return nullptr; }
              if (!parser.readToken(pk, error)) return nullptr;
              if (parser.consumeOpenBrace()) {
                ItemSchemaEntry entry;
                entry.key = pk;
                BodygroupDeclarations pDecl;
                if (!parser.parseEntryBlock(entry, pDecl, false, error)) return nullptr;
                if (!pDecl.empty() || !entry.prefab.empty()) {
                  prefabBodygroups[pk] = PrefabBodygroupInfo{entry.prefab, std::move(pDecl)};
                }
                schema->prefabs_[std::move(pk)] = std::move(entry);
              } else {
                if (!parser.skipToken(error)) return nullptr;
              }
            }
          } else if (secKey == "paint_kits" && !seenPaintKits && parser.consumeOpenBrace()) {
            seenPaintKits = true;
            std::string pk;
            for (;;) {
              if (parser.consumeCloseBrace()) break;
              if (parser.atEnd()) { error = "unterminated KeyValues block"; return nullptr; }
              if (!parser.readToken(pk, error)) return nullptr;
              int id = -1;
              if (parser.consumeOpenBrace()) {
                if (parseIndex(pk, id)) {
                  PaintKitEntry kit;
                  if (!parser.parsePaintKitBlock(id, kit, error)) return nullptr;
                  schema->paintKits_[id] = std::move(kit);
                } else {
                  if (!parser.skipBlock(error)) return nullptr;
                }
              } else {
                if (!parser.skipToken(error)) return nullptr;
              }
            }
          } else if (secKey == "items" && !seenItems && parser.consumeOpenBrace()) {
            seenItems = true;
            foundItemsBlock = true;
            std::string ik;
            for (;;) {
              if (parser.consumeCloseBrace()) break;
              if (parser.atEnd()) { error = "unterminated KeyValues block"; return nullptr; }
              if (!parser.readToken(ik, error)) return nullptr;
              int id = -1;
              if (parser.consumeOpenBrace()) {
                if (parseIndex(ik, id)) {
                  ItemSchemaEntry entry;
                  entry.itemDefinitionIndex = id;
                  entry.key = std::move(ik);
                  BodygroupDeclarations ownDecl;
                  if (!parser.parseEntryBlock(entry, ownDecl, true, error)) return nullptr;
                  if (!ownDecl.empty() || !entry.prefab.empty()) {
                    pendingBodygroups.push_back({id, entry.prefab, std::move(ownDecl)});
                  }
                  schema->entries_[id] = std::move(entry);
                } else {
                  if (!parser.skipBlock(error)) return nullptr;
                }
              } else {
                if (!parser.skipToken(error)) return nullptr;
              }
            }
          } else {
            if (!parser.skipValueOrBlock(error)) return nullptr;
          }
        }
      } else {
        if (!parser.skipValueOrBlock(error)) return nullptr;
      }
    }
  }
  // Release the 8 MB raw file text before building final bodygroup tables.
  std::string{}.swap(rawText);
  if (!foundItemsGame || !foundItemsBlock) {
    error = "items_game.txt has no top-level items block";
    return nullptr;
  }
  for (auto& pending : pendingBodygroups) {
    BodygroupDeclarations declarations;
    std::unordered_set<std::string> chain;
    collectPrefabBodygroups(pending.prefab, prefabBodygroups, chain, declarations);
    mergeBodygroupDeclarations(pending.ownDecl, declarations);
    ItemBodygroups bodygroups;
    for (std::size_t i = 0; i < declarations.sections.size(); ++i) {
      auto& section = declarations.sections[i];
      const auto base = std::find(kBodygroupVisualSections.begin(),
        kBodygroupVisualSections.begin() + i, section.base);
      // Inherit generic visuals player_bodygroups into team blocks unless explicitly overridden.
      if (!section.present && i != 0) {
        section.rules = declarations.sections[0].rules;
      } else if (base != kBodygroupVisualSections.begin() + i) {
        const auto& inherited = declarations.sections[base - kBodygroupVisualSections.begin()].rules;
        section.rules.insert(inherited.begin(), inherited.end());
      } else if (i != 0 && !declarations.sections[0].rules.empty()) {
        section.rules.insert(declarations.sections[0].rules.begin(), declarations.sections[0].rules.end());
      }
      for (const auto& [name, state] : section.rules) bodygroups.teams[i].push_back({name, state});
    }
    bool hasStyleHides = false;
    for (auto& style : declarations.styles) {
      hasStyleHides |= !style.second.empty();
      bodygroups.styleHides.push_back(std::move(style.second));
    }
    if (hasStyleHides || std::any_of(bodygroups.teams.begin(), bodygroups.teams.end(),
        [](const auto& rules) { return !rules.empty(); })) {
      schema->playerBodygroups_[pending.id] = std::move(bodygroups);
    }
  }
  if (schema->entries_.empty()) { error = "items block contains no numeric item definitions"; return nullptr; }
  return schema;
}

const ItemSchemaEntry* ItemSchema::find(int itemDefinitionIndex) const {
  const auto it = entries_.find(itemDefinitionIndex);
  return it == entries_.end() ? nullptr : &it->second;
}

ItemSchemaModelCandidates ItemSchema::modelCandidates(int itemDefinitionIndex) const {
  ItemSchemaModelCandidates result;
  result.itemDefinitionIndex = itemDefinitionIndex;
  const auto found = entries_.find(itemDefinitionIndex);
  if (found == entries_.end()) return result;
  ItemSchemaEntry merged = found->second;
  std::vector<std::string> queue;
  const auto append = [&](const std::string& value) {
    std::size_t start = 0;
    while (start < value.size()) {
      while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
      const auto end = value.find_first_of(" \t\r\n", start);
      if (start < value.size()) queue.push_back(value.substr(start, end == std::string::npos ? end : end - start));
      if (end == std::string::npos) break;
      start = end;
    }
  };
  append(merged.prefab);
  for (std::size_t i = 0; i < queue.size() && i < 32; ++i) {
    const auto prefab = prefabs_.find(queue[i]);
    if (prefab == prefabs_.end()) continue;
    const auto& source = prefab->second;
    if (merged.itemClass.empty()) merged.itemClass = source.itemClass;
    if (merged.animationSlot.empty()) merged.animationSlot = source.animationSlot;
    if (merged.itemSlot.empty()) merged.itemSlot = source.itemSlot;
    if (merged.modelPlayer.empty()) merged.modelPlayer = source.modelPlayer;
    if (merged.modelWorld.empty()) merged.modelWorld = source.modelWorld;
    for (const auto& model : source.modelPlayerPerClass) merged.modelPlayerPerClass.emplace(model);
    append(source.prefab);
  }
  result.itemClass = std::move(merged.itemClass);
  result.animationSlot = merged.animationSlot.empty() || merged.animationSlot == "FORCE_NOT_USED"
    ? std::move(merged.itemSlot) : std::move(merged.animationSlot);
  result.modelPlayer = std::move(merged.modelPlayer);
  result.modelWorld = std::move(merged.modelWorld);
  result.modelPlayerPerClass = std::move(merged.modelPlayerPerClass);
  return result;
}

std::string ItemSchema::holidayRestriction(int itemDefinitionIndex) const {
  const auto found = entries_.find(itemDefinitionIndex);
  if (found == entries_.end()) return {};
  if (!found->second.holidayRestriction.empty()) return found->second.holidayRestriction;
  std::vector<std::string> queue;
  const auto append = [&](const std::string& val) {
    std::size_t start = 0;
    while (start < val.size()) {
      while (start < val.size() && std::isspace(static_cast<unsigned char>(val[start]))) ++start;
      const auto end = val.find_first_of(" \t\r\n", start);
      if (start < val.size()) queue.push_back(val.substr(start, end == std::string::npos ? end : end - start));
      if (end == std::string::npos) break;
      start = end;
    }
  };
  append(found->second.prefab);
  for (std::size_t i = 0; i < queue.size() && i < 32; ++i) {
    const auto prefab = prefabs_.find(queue[i]);
    if (prefab == prefabs_.end()) continue;
    if (!prefab->second.holidayRestriction.empty()) return prefab->second.holidayRestriction;
    append(prefab->second.prefab);
  }
  return {};
}

bool ItemSchema::isHalloweenRestricted(int itemDefinitionIndex) const {
  std::string h = holidayRestriction(itemDefinitionIndex);
  for (char& ch : h) {
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  }
  return h.find("halloween") != std::string::npos || h.find("fullmoon") != std::string::npos;
}

std::vector<PlayerBodygroupRule> ItemSchema::playerBodygroups(int itemDefinitionIndex, int team, int style) const {
  const auto item = playerBodygroups_.find(itemDefinitionIndex);
  if (item == playerBodygroups_.end()) return {};
  auto rules = item->second.teams[bodygroupTeamSection(team)];
  if (style < 0 || static_cast<std::size_t>(style) >= item->second.styleHides.size()) return rules;
  for (const auto& name : item->second.styleHides[static_cast<std::size_t>(style)]) {
    const auto found = std::lower_bound(rules.begin(), rules.end(), name,
      [](const PlayerBodygroupRule& rule, const std::string& key) { return rule.name < key; });
    if (found == rules.end() || found->name != name) rules.insert(found, {name, 1});
    else found->value = 1;
  }
  return rules;
}

const PaintKitEntry* ItemSchema::findPaintKit(int paintKitId) const {
  const auto found = paintKits_.find(paintKitId);
  return found == paintKits_.end() ? nullptr : &found->second;
}

WeaponVisualExtras ItemSchema::weaponExtras(int itemDefinitionIndex, int team,
    bool festivized, bool australium) const {
  WeaponVisualExtras out;
  const auto found = entries_.find(itemDefinitionIndex);
  if (found == entries_.end()) {
    if (australium) {
      out.isAustralium = true;
      out.weaponSkinOverride = 8;
    }
    return out;
  }
  const auto& entry = found->second;
  out.isAustralium = australium || entry.isAustralium || itemDefinitionIndex == 1071;
  if (out.isAustralium) {
    out.weaponSkinOverride = itemDefinitionIndex == 1071 ? 1 : 8;
  }
  const int teamSkin = (team == 3) ? entry.skinBlu : entry.skinRed;
  std::string extraW = entry.extraWearable;
  std::string extraWVm = entry.extraWearableVm;
  std::string attached;
  std::string attachedFestive;
  auto extractFromVisuals = [&](const std::vector<std::pair<std::string, std::string>>& vis) {
    for (const auto& kv : vis) {
      if (attached.empty() && kv.first == "attached_models.0.model") attached = kv.second;
      else if (attachedFestive.empty() && kv.first == "attached_models_festive.0.model") attachedFestive = kv.second;
    }
  };
  extractFromVisuals(entry.visuals);
  std::vector<std::string> queue;
  const auto appendPrefabs = [&](const std::string& p) {
    std::size_t start = 0;
    while (start < p.size()) {
      while (start < p.size() && std::isspace(static_cast<unsigned char>(p[start]))) ++start;
      const auto end = p.find_first_of(" \t\r\n", start);
      if (start < p.size()) queue.push_back(p.substr(start, end == std::string::npos ? end : end - start));
      if (end == std::string::npos) break;
      start = end;
    }
  };
  appendPrefabs(entry.prefab);
  for (std::size_t i = 0; i < queue.size() && i < 32; ++i) {
    const auto pit = prefabs_.find(queue[i]);
    if (pit == prefabs_.end()) continue;
    if (extraW.empty()) extraW = pit->second.extraWearable;
    if (extraWVm.empty()) extraWVm = pit->second.extraWearableVm;
    extractFromVisuals(pit->second.visuals);
    appendPrefabs(pit->second.prefab);
  }
  if (!extraW.empty() || !extraWVm.empty()) {
    out.isBotkiller = extraW.find("mvm_loot") != std::string::npos
      || extraWVm.find("mvm_loot") != std::string::npos
      || extraW.find("fob_") != std::string::npos;
    out.attachedModel = !extraW.empty() ? extraW : extraWVm;
    out.attachedModelVm = !extraWVm.empty() ? extraWVm : extraW;
    if (teamSkin >= 0) out.attachedSkinOverride = teamSkin;
  } else if (!attached.empty()) {
    out.isFestive = true;
    out.attachedModel = attached;
    out.attachedModelVm = attached;
    if (teamSkin >= 0) out.attachedSkinOverride = teamSkin;
  } else if (festivized && !attachedFestive.empty()) {
    out.isFestive = true;
    out.attachedModel = attachedFestive;
    out.attachedModelVm = attachedFestive;
  }
  if (out.weaponSkinOverride < 0 && teamSkin >= 0 && !out.isBotkiller && out.attachedModel.empty()) {
    out.weaponSkinOverride = teamSkin;
  }
  return out;
}

AppearanceResolution ItemSchema::resolveAppearance(int itemDefinitionIndex, int paintKitId, int skin) const {
  AppearanceResolution result;
  result.itemDefinitionIndex = itemDefinitionIndex;
  result.paintKitId = paintKitId;
  result.skin = skin;
  if (itemDefinitionIndex >= 0) {
    const auto item = entries_.find(itemDefinitionIndex);
    result.itemStatus = item == entries_.end() ? AppearanceDataStatus::Missing : AppearanceDataStatus::Declared;
    if (item != entries_.end()) {
      result.visuals.reserve(item->second.visuals.size());
      for (const auto& visual : item->second.visuals)
        result.visuals.push_back({visual.first, visual.second, AppearanceDataStatus::Unknown});
    }
  }
  if (paintKitId >= 0) {
    result.paintKitStatus = paintKits_.find(paintKitId) == paintKits_.end()
      ? AppearanceDataStatus::Missing : AppearanceDataStatus::Declared;
  }
  return result;
}

} // namespace tf2::native
