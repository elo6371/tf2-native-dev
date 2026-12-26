#include "ui_theme.h"
#include "ui_tokens.h"
#include "ui_d2d.h"

#include <atomic>
#include <cwchar>

namespace tf2::native {
namespace {

std::atomic<int> g_uiTheme{static_cast<int>(UiTheme::Original)};

using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);

#ifndef LOAD_LIBRARY_SEARCH_SYSTEM32
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800
#endif

DwmSetWindowAttributeFn resolveDwmSetWindowAttribute() {
  static DwmSetWindowAttributeFn fn = []() -> DwmSetWindowAttributeFn {
    HMODULE mod = GetModuleHandleW(L"dwmapi.dll");
    if (!mod) mod = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!mod) return nullptr;
    return reinterpret_cast<DwmSetWindowAttributeFn>(
        GetProcAddress(mod, "DwmSetWindowAttribute"));
  }();
  return fn;
}

}  // namespace

UiTheme uiTheme() {
  const int v = g_uiTheme.load(std::memory_order_relaxed);
  if (v < 0 || v >= static_cast<int>(UiTheme::Count)) return UiTheme::Original;
  return static_cast<UiTheme>(v);
}

void setUiTheme(UiTheme theme) {
  const int v = static_cast<int>(theme);
  const int clamped = (v >= 0 && v < static_cast<int>(UiTheme::Count)) ? v : 0;
  g_uiTheme.store(clamped, std::memory_order_relaxed);
}

UiTheme nextUiTheme(UiTheme theme) {
  const int next = (static_cast<int>(theme) + 1) % static_cast<int>(UiTheme::Count);
  return static_cast<UiTheme>(next);
}

const char* uiThemeKey(UiTheme theme) {
  switch (theme) {
    case UiTheme::Morning: return "morning";
    case UiTheme::Night: return "night";
    case UiTheme::Christmas: return "christmas";
    case UiTheme::Original:
    default: return "original";
  }
}

const wchar_t* uiThemeKeyW(UiTheme theme) {
  switch (theme) {
    case UiTheme::Morning: return L"morning";
    case UiTheme::Night: return L"night";
    case UiTheme::Christmas: return L"christmas";
    case UiTheme::Original:
    default: return L"original";
  }
}

UiTheme parseUiTheme(const wchar_t* name) {
  if (!name || !name[0]) return UiTheme::Original;
  if (_wcsicmp(name, L"morning") == 0 || _wcsicmp(name, L"day") == 0) return UiTheme::Morning;
  if (_wcsicmp(name, L"night") == 0 || _wcsicmp(name, L"midnight") == 0) return UiTheme::Night;
  if (_wcsicmp(name, L"christmas") == 0 || _wcsicmp(name, L"xmas") == 0) return UiTheme::Christmas;
  return UiTheme::Original;
}

const wchar_t* uiThemeName(UiTheme theme, UiLanguage language) {
  if (language == UiLanguage::Korean) {
    switch (theme) {
      case UiTheme::Morning: return L"모닝";
      case UiTheme::Night: return L"나이트";
      case UiTheme::Christmas: return L"크리스마스";
      case UiTheme::Original:
      default: return L"원본";
    }
  }
  const bool english = (language == UiLanguage::English);
  switch (theme) {
    case UiTheme::Morning:
      return english ? L"Morning" : L"早上";
    case UiTheme::Night:
      return english ? L"Night" : L"晚上";
    case UiTheme::Christmas:
      return english ? L"Xmas" : L"圣诞节";
    case UiTheme::Original:
    default:
      return english ? L"Original" : L"原版";
  }
}

const wchar_t* uiThemeName(UiTheme theme, bool english) {
  return uiThemeName(theme, english ? UiLanguage::English : UiLanguage::Chinese);
}

bool uiThemeIsDark(UiTheme theme) {
  return theme != UiTheme::Morning;
}

std::uint32_t uiThemePaletteRgb(UiTheme theme, UiPalette token) {
  switch (theme) {
    case UiTheme::Morning:
      switch (token) {
        case UiPalette::Background: return 0xF4F1EAu;
        case UiPalette::Panel: return 0xFFFFFFu;
        case UiPalette::Highlight: return 0xE6EEF4u;
        case UiPalette::Text: return 0x1E252Bu;
        case UiPalette::Red: return 0xC63B3Bu;
        case UiPalette::Blu: return 0x2E6D99u;
        case UiPalette::Accent: return 0xD96B27u;
        case UiPalette::Bad: return 0xD93025u;
        case UiPalette::Muted: return 0x5B6770u;
        case UiPalette::Line: return 0xCFD6DCu;
        case UiPalette::StatsPaper: return 0xFFFFFFu;
        case UiPalette::StatsStripe: return 0xF2F5F8u;
        case UiPalette::StatsInk: return 0x1E252Bu;
        case UiPalette::StatsRule: return 0xD5DCE2u;
        case UiPalette::StatsBlu: return 0x2E6D99u;
        case UiPalette::StatsRed: return 0xB84239u;
        case UiPalette::StatsWhite: return 0xFFFFFFu;
        default: return 0x000000u;
      }
    case UiTheme::Night:
      switch (token) {
        case UiPalette::Background: return 0x0F131Cu;
        case UiPalette::Panel: return 0x171D2Bu;
        case UiPalette::Highlight: return 0x232D42u;
        case UiPalette::Text: return 0xE3EAF6u;
        case UiPalette::Red: return 0xD44C54u;
        case UiPalette::Blu: return 0x4C8AC4u;
        case UiPalette::Accent: return 0x5B9BFFu;
        case UiPalette::Bad: return 0xFF5C6Cu;
        case UiPalette::Muted: return 0x8A99B5u;
        case UiPalette::Line: return 0x2C3852u;
        case UiPalette::StatsPaper: return 0x141A26u;
        case UiPalette::StatsStripe: return 0x1C2436u;
        case UiPalette::StatsInk: return 0xE3EAF6u;
        case UiPalette::StatsRule: return 0x2C3852u;
        case UiPalette::StatsBlu: return 0x4C8AC4u;
        case UiPalette::StatsRed: return 0xC44C56u;
        case UiPalette::StatsWhite: return 0xFFFFFFu;
        default: return 0x000000u;
      }
    case UiTheme::Christmas:
      switch (token) {
        case UiPalette::Background: return 0x12221Au;
        case UiPalette::Panel: return 0x193025u;
        case UiPalette::Highlight: return 0x264838u;
        case UiPalette::Text: return 0xF7F1E1u;
        case UiPalette::Red: return 0xD63638u;
        case UiPalette::Blu: return 0x4C88A8u;
        case UiPalette::Accent: return 0xD9383Au;
        case UiPalette::Bad: return 0xFF5A4Eu;
        case UiPalette::Muted: return 0xA3BFA8u;
        case UiPalette::Line: return 0xC9A24Du;
        case UiPalette::StatsPaper: return 0x162A20u;
        case UiPalette::StatsStripe: return 0x1F3A2Cu;
        case UiPalette::StatsInk: return 0xF7F1E1u;
        case UiPalette::StatsRule: return 0x3A614Du;
        case UiPalette::StatsBlu: return 0x4C88A8u;
        case UiPalette::StatsRed: return 0xC74345u;
        case UiPalette::StatsWhite: return 0xFFFFFFu;
        default: return 0x000000u;
      }
    case UiTheme::Original:
    default:
      switch (token) {
        case UiPalette::Background: return 0x2B2725u;
        case UiPalette::Panel: return 0x36302Cu;
        case UiPalette::Highlight: return 0x463E38u;
        case UiPalette::Text: return 0xEBE2CAu;
        case UiPalette::Red: return 0xBD3B3Bu;
        case UiPalette::Blu: return 0x5B7A8Cu;
        case UiPalette::Accent: return 0xCF6A32u;
        case UiPalette::Bad: return 0xFF4B3Eu;
        case UiPalette::Muted: return 0x8F8576u;
        case UiPalette::Line: return 0x5A5048u;
        case UiPalette::StatsPaper: return 0x36302Cu;
        case UiPalette::StatsStripe: return 0x463E38u;
        case UiPalette::StatsInk: return 0xEBE2CAu;
        case UiPalette::StatsRule: return 0x5A5048u;
        case UiPalette::StatsBlu: return 0x537987u;
        case UiPalette::StatsRed: return 0xA05749u;
        case UiPalette::StatsWhite: return 0xFFFFFFu;
        default: return 0x000000u;
      }
  }
}

UiThemeTokens uiThemeTokens(UiTheme theme) noexcept {
  switch (theme) {
    case UiTheme::Morning:
      return UiThemeTokens{
        0xE8E3D9u, 0xF4F1EAu, 0xFFFFFFu, 0xFFFFFFu, 0xE6EEF4u,
        0xE4E8ECu, 0xCFD6DCu, 0x9AA8B4u,
        {0xFFFFFFu, 0.80f}, {0x1E252Bu, 0.05f}, {0x1E252Bu, 0.10f},
        0x1E252Bu, 0x4A555Eu, 0x5B6770u, 0x9CA6AEu,
        0xD96B27u, 0xE47936u, 0xFFFFFFu,
        0x2B8A3Eu, 0xC67A08u, 0xD93025u,
        0xC63B3Bu, 0x2E6D99u,
        0xF4F1EAu, 0xCFD6DCu
      };
    case UiTheme::Night:
      return UiThemeTokens{
        0x0A0D14u, 0x0F131Cu, 0x171D2Bu, 0x1F283Bu, 0x232D42u,
        0x1E273Au, 0x2C3852u, 0x44577Du,
        {0xFFFFFFu, 0.07f}, {0xFFFFFFu, 0.07f}, {0x000000u, 0.18f},
        0xE3EAF6u, 0xA9B7D0u, 0x8A99B5u, 0x53607Au,
        0x5B9BFFu, 0x74ACFFu, 0x0B111Cu,
        0x3FB950u, 0xE3B341u, 0xFF5C6Cu,
        0xD44C54u, 0x4C8AC4u,
        0x0F131Cu, 0x2C3852u
      };
    case UiTheme::Christmas:
      return UiThemeTokens{
        0x0C1712u, 0x12221Au, 0x193025u, 0x213D2Fu, 0x264838u,
        0x244234u, 0xC9A24Du, 0xE3BE68u,
        {0xFFE8A3u, 0.09f}, {0xFFFFFFu, 0.07f}, {0x000000u, 0.18f},
        0xF7F1E1u, 0xC9DEC9u, 0xA3BFA8u, 0x5F7A66u,
        0xD9383Au, 0xE84C4Eu, 0xFFFFFFu,
        0x4EC978u, 0xE8B84Au, 0xFF5A4Eu,
        0xD63638u, 0x4C88A8u,
        0x12221Au, 0xC9A24Du
      };
    case UiTheme::Original:
    default:
      return UiThemeTokens{
        0x211E1Cu, 0x2B2725u, 0x36302Cu, 0x423B36u, 0x463E38u,
        0x3F3833u, 0x5A5048u, 0x7A6C61u,
        {0xFFFFFFu, 0.06f}, {0xFFFFFFu, 0.06f}, {0x000000u, 0.14f},
        0xEBE2CAu, 0xB5AA99u, 0x8F8576u, 0x665E55u,
        0xCF6A32u, 0xDF7A42u, 0x1A1614u,
        0x63A355u, 0xE0A43Bu, 0xFF4B3Eu,
        0xBD3B3Bu, 0x5B7A8Cu,
        0x2B2725u, 0x5A5048u
      };
  }
}

void applyWindowThemeChrome(HWND window, UiTheme theme) {
  if (!window || !IsWindow(window)) return;
  auto fn = resolveDwmSetWindowAttribute();
  if (!fn) return;
  const BOOL dark = uiThemeIsDark(theme) ? TRUE : FALSE;
  // DWMWA_USE_IMMERSIVE_DARK_MODE (20 on Win10 20H1+/Win11, 19 on older Win10)
  if (FAILED(fn(window, 20u, &dark, sizeof(dark)))) {
    fn(window, 19u, &dark, sizeof(dark));
  }
  const UiThemeTokens tok = uiThemeTokens(theme);
  auto toColorRef = [](std::uint32_t rgb) -> COLORREF {
    return RGB((rgb >> 16) & 0xFFu, (rgb >> 8) & 0xFFu, rgb & 0xFFu);
  };
  const COLORREF borderColor = toColorRef(tok.dwmBorder);
  const COLORREF captionColor = toColorRef(tok.dwmCaption);
  fn(window, 34u, &borderColor, sizeof(borderColor));
  fn(window, 35u, &captionColor, sizeof(captionColor));
}

}  // namespace tf2::native
