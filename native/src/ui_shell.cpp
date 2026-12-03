#include "ui_shell.h"

#include "ui_strings.h"

#include <commctrl.h>

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

namespace tf2::native {
namespace {

std::string actionShortcut(const KeyBindTable* primary, const KeyBindTable* secondary,
    const char* action, const char* fallback) {
  if (action) {
    if (primary && primary->registered(action)) {
      return formatChord(primary->actionKey(action));
    }
    if (secondary && secondary->registered(action)) {
      return formatChord(secondary->actionKey(action));
    }
  }
  return fallback ? std::string(fallback) : std::string();
}

void appendItem(HMENU menu, UINT id, UiTextId textId, const std::string& shortcut) {
  const std::wstring label = formatMenuItemLabel(textId, shortcut);
  AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(id), label.c_str());
}

void modifyShortcut(HMENU menuBar, UINT id, UiTextId textId, const std::string& shortcut) {
  if (!menuBar) return;
  const std::wstring label = formatMenuItemLabel(textId, shortcut);
  MENUITEMINFOW info{};
  info.cbSize = sizeof(info);
  info.fMask = MIIM_STRING;
  info.dwTypeData = const_cast<LPWSTR>(label.c_str());
  SetMenuItemInfoW(menuBar, id, FALSE, &info);
}

struct MenuItemShortcutBinding {
  int commandId;
  UiTextId textId;
  const char* actionName;
  const char* staticShortcut;
};

constexpr MenuItemShortcutBinding kDynamicBindings[] = {
  {kMenuFileOpen, UiTextId::MenuFileOpen, nullptr, "Ctrl+O"},
  {kMenuPlayPause, UiTextId::MenuPlayPause, nullptr, "P"},
  {kMenuPlayStepBack, UiTextId::MenuPlayStepBack, nullptr, "Left"},
  {kMenuPlayStepForward, UiTextId::MenuPlayStepForward, nullptr, "Right"},
  {kMenuPlaySecBack, UiTextId::MenuPlaySecBack, nullptr, "Shift+Left"},
  {kMenuPlaySecForward, UiTextId::MenuPlaySecForward, nullptr, "Shift+Right"},
  {kMenuPlayJumpStart, UiTextId::MenuPlayJumpStart, nullptr, "Home"},
  {kMenuPlayJumpEnd, UiTextId::MenuPlayJumpEnd, nullptr, "End"},
  {kMenuPlayReverse, UiTextId::MenuPlayReverse, nullptr, "R"},
  {kMenuPlaySlower, UiTextId::MenuPlaySlower, nullptr, "-"},
  {kMenuPlayFaster, UiTextId::MenuPlayFaster, nullptr, "+"},
  {kMenuPlayVolumeDown, UiTextId::MenuPlayVolumeDown, nullptr, "["},
  {kMenuPlayVolUp, UiTextId::MenuPlayVolumeUp, nullptr, "]"},
  {kMenuPlayMute, UiTextId::MenuPlayMute, nullptr, "Ctrl+M"},
  {kMenuViewFullscreen, UiTextId::MenuViewFullscreen, nullptr, "F11"},
  {kMenuViewHudToggle, UiTextId::MenuViewHudToggle, "hud.toggle", "Shift+H"},
  {kMenuViewHudPreview, UiTextId::MenuViewHudPreview, "hud.preview", "Ctrl+P"},
  {kMenuViewHudReset, UiTextId::MenuViewHudReset, "hud.reset", "Ctrl+Shift+H"},
  {kMenuViewMinimap, UiTextId::MenuViewMinimap, "hud.overview", "M"},
  {kMenuViewOutline, UiTextId::MenuViewOutline, "hud.outline", "H"},
  {kMenuViewPlayerPanel, UiTextId::MenuViewPlayerPanel, nullptr, "Tab"},
  {kMenuCamModeCycle, UiTextId::MenuCameraModeCycle, nullptr, "Space"},
  {kMenuCamFreeFly, UiTextId::MenuCameraFreeFly, "camera.freeFly", "F9"},
  {kMenuCamResetToPlayer, UiTextId::MenuCameraResetToPlayer, "camera.resetToPlayer", "F10"},
  {kMenuCamResetView, UiTextId::MenuCameraResetView, "camera.resetView", "Home"},
  {kMenuToolsSettings, UiTextId::MenuToolsSettings, nullptr, "Ctrl+,"},
};

void setMenuChecked(HMENU menu, UINT id, bool checked) {
  CheckMenuItem(menu, id, MF_BYCOMMAND | (checked ? MF_CHECKED : MF_UNCHECKED));
}

void setMenuEnabled(HMENU menu, UINT id, bool enabled) {
  EnableMenuItem(menu, id, MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED));
}

std::wstring widenAscii(const std::string& text) {
  std::wstring wide;
  wide.reserve(text.size());
  for (const unsigned char ch : text) {
    wide.push_back(static_cast<wchar_t>(ch));
  }
  return wide;
}

const wchar_t* classDisplayName(std::int32_t cls) {
  switch (cls) {
  case 1: return uiText(UiTextId::PanelClassScout);
  case 2: return uiText(UiTextId::PanelClassSniper);
  case 3: return uiText(UiTextId::PanelClassSoldier);
  case 4: return uiText(UiTextId::PanelClassDemoman);
  case 5: return uiText(UiTextId::PanelClassMedic);
  case 6: return uiText(UiTextId::PanelClassEngineer);
  case 7: return uiText(UiTextId::PanelClassHeavy);
  case 8: return uiText(UiTextId::PanelClassPyro);
  case 9: return uiText(UiTextId::PanelClassSpy);
  default: return uiText(UiTextId::PanelClassUnknown);
  }
}

std::uint64_t playerRowsSignature(const std::vector<UiShellPlayerRow>& rows,
    std::int32_t activeEntity) {
  std::uint64_t hash = 1469598103934665603ull;
  const auto mix = [&hash](std::uint64_t value) {
    hash ^= value;
    hash *= 1099511628211ull;
  };
  mix(static_cast<std::uint64_t>(rows.size()));
  mix(static_cast<std::uint64_t>(static_cast<std::uint32_t>(activeEntity)));
  for (const auto& r : rows) {
    mix(static_cast<std::uint64_t>(static_cast<std::uint32_t>(r.entity)));
    mix(static_cast<std::uint64_t>(static_cast<std::uint32_t>(r.team)));
    mix(static_cast<std::uint64_t>(static_cast<std::uint32_t>(r.cls)));
    mix(static_cast<std::uint64_t>(static_cast<std::uint32_t>(r.health)));
    mix(r.alive ? 1ull : 0ull);
    for (const unsigned char ch : r.name) mix(static_cast<std::uint64_t>(ch));
  }
  return hash;
}

}  // namespace

HMENU createUiShellMenuBar(const KeyBindTable* keybinds,
    const KeyBindTable* secondaryKeybinds) {
  HMENU bar = CreateMenu();
  if (!bar) return nullptr;

  HMENU fileMenu = CreatePopupMenu();
  appendItem(fileMenu, kMenuFileOpen, UiTextId::MenuFileOpen,
    actionShortcut(keybinds, secondaryKeybinds, nullptr, "Ctrl+O"));
  appendItem(fileMenu, kMenuFileConfirm, UiTextId::MenuFileConfirm, "");
  AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
  appendItem(fileMenu, kMenuFileExit, UiTextId::MenuFileExit, "");
  AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(fileMenu), uiText(UiTextId::MenuFile));

  HMENU playMenu = CreatePopupMenu();
  appendItem(playMenu, kMenuPlayPause, UiTextId::MenuPlayPause, "P");
  appendItem(playMenu, kMenuPlayStop, UiTextId::MenuPlayStop, "");
  AppendMenuW(playMenu, MF_SEPARATOR, 0, nullptr);
  appendItem(playMenu, kMenuPlayStepBack, UiTextId::MenuPlayStepBack, "Left");
  appendItem(playMenu, kMenuPlayStepForward, UiTextId::MenuPlayStepForward, "Right");
  appendItem(playMenu, kMenuPlaySecBack, UiTextId::MenuPlaySecBack, "Shift+Left");
  appendItem(playMenu, kMenuPlaySecForward, UiTextId::MenuPlaySecForward, "Shift+Right");
  appendItem(playMenu, kMenuPlayJumpStart, UiTextId::MenuPlayJumpStart, "Home");
  appendItem(playMenu, kMenuPlayJumpEnd, UiTextId::MenuPlayJumpEnd, "End");
  AppendMenuW(playMenu, MF_SEPARATOR, 0, nullptr);
  appendItem(playMenu, kMenuPlayReverse, UiTextId::MenuPlayReverse, "R");
  appendItem(playMenu, kMenuPlaySlower, UiTextId::MenuPlaySlower, "-");
  appendItem(playMenu, kMenuPlayFaster, UiTextId::MenuPlayFaster, "+");
  AppendMenuW(playMenu, MF_SEPARATOR, 0, nullptr);
  appendItem(playMenu, kMenuPlayVolumeDown, UiTextId::MenuPlayVolumeDown, "[");
  appendItem(playMenu, kMenuPlayVolUp, UiTextId::MenuPlayVolumeUp, "]");
  appendItem(playMenu, kMenuPlayMute, UiTextId::MenuPlayMute, "Ctrl+M");
  AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(playMenu), uiText(UiTextId::MenuPlayback));

  HMENU viewMenu = CreatePopupMenu();
  appendItem(viewMenu, kMenuViewFullscreen, UiTextId::MenuViewFullscreen, "F11");
  appendItem(viewMenu, kMenuViewHudToggle, UiTextId::MenuViewHudToggle,
    actionShortcut(keybinds, secondaryKeybinds, "hud.toggle", "Shift+H"));
  appendItem(viewMenu, kMenuViewHudPreview, UiTextId::MenuViewHudPreview,
    actionShortcut(keybinds, secondaryKeybinds, "hud.preview", "Ctrl+P"));
  appendItem(viewMenu, kMenuViewHudReset, UiTextId::MenuViewHudReset,
    actionShortcut(keybinds, secondaryKeybinds, "hud.reset", "Ctrl+Shift+H"));
  AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
  appendItem(viewMenu, kMenuViewMinimap, UiTextId::MenuViewMinimap,
    actionShortcut(keybinds, secondaryKeybinds, "hud.overview", "M"));
  appendItem(viewMenu, kMenuViewOutline, UiTextId::MenuViewOutline,
    actionShortcut(keybinds, secondaryKeybinds, "hud.outline", "H"));
  appendItem(viewMenu, kMenuViewPaneSplit, UiTextId::MenuViewPaneSplit, "");
  appendItem(viewMenu, kMenuViewPlayerPanel, UiTextId::MenuViewPlayerPanel, "Tab");
  AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(viewMenu), uiText(UiTextId::MenuView));

  HMENU camMenu = CreatePopupMenu();
  appendItem(camMenu, kMenuCamModeCycle, UiTextId::MenuCameraModeCycle, "Space");
  appendItem(camMenu, kMenuCamFreeFly, UiTextId::MenuCameraFreeFly,
    actionShortcut(keybinds, secondaryKeybinds, "camera.freeFly", "F9"));
  appendItem(camMenu, kMenuCamResetToPlayer, UiTextId::MenuCameraResetToPlayer,
    actionShortcut(keybinds, secondaryKeybinds, "camera.resetToPlayer", "F10"));
  appendItem(camMenu, kMenuCamResetView, UiTextId::MenuCameraResetView,
    actionShortcut(keybinds, secondaryKeybinds, "camera.resetView", "Home"));
  AppendMenuW(camMenu, MF_SEPARATOR, 0, nullptr);
  appendItem(camMenu, kMenuCamBookmarkSave, UiTextId::MenuCameraBookmarkSave, "");
  appendItem(camMenu, kMenuCamBookmarkDelete, UiTextId::MenuCameraBookmarkDelete, "");
  AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(camMenu), uiText(UiTextId::MenuCamera));

  HMENU fxMenu = CreatePopupMenu();
  appendItem(fxMenu, kMenuFxGameplay, UiTextId::MenuFxGameplay, "");
  appendItem(fxMenu, kMenuFxProjectile, UiTextId::MenuFxProjectile, "");
  appendItem(fxMenu, kMenuFxBulletTracer, UiTextId::MenuFxBulletTracer, "");
  appendItem(fxMenu, kMenuFxCosmetics, UiTextId::MenuFxCosmetics, "");
  AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(fxMenu), uiText(UiTextId::MenuEffects));

  HMENU toolsMenu = CreatePopupMenu();
  appendItem(toolsMenu, kMenuToolsSettings, UiTextId::MenuToolsSettings, "Ctrl+,");
  AppendMenuW(toolsMenu, MF_SEPARATOR, 0, nullptr);
  appendItem(toolsMenu, kMenuToolsHudImport, UiTextId::MenuToolsHudImport, "");
  appendItem(toolsMenu, kMenuToolsHudReset, UiTextId::MenuToolsHudReset, "");
  appendItem(toolsMenu, kMenuToolsKeybindReset, UiTextId::MenuToolsKeybindReset, "");
  AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(toolsMenu), uiText(UiTextId::MenuTools));

  HMENU helpMenu = CreatePopupMenu();
  appendItem(helpMenu, kMenuHelpShortcuts, UiTextId::MenuHelpShortcuts, "");
  AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(helpMenu), uiText(UiTextId::MenuHelp));

  return bar;
}

void refreshUiShellMenuShortcuts(HMENU menuBar, const KeyBindTable* keybinds,
    const KeyBindTable* secondaryKeybinds) {
  if (!menuBar) return;
  for (const auto& binding : kDynamicBindings) {
    if (!binding.actionName) continue;
    modifyShortcut(menuBar, static_cast<UINT>(binding.commandId), binding.textId,
      actionShortcut(keybinds, secondaryKeybinds, binding.actionName, binding.staticShortcut));
  }
}

void syncUiShellMenuChecks(HMENU menuBar, const UiShellMenuChecks& checks) {
  if (!menuBar) return;
  setMenuEnabled(menuBar, kMenuFileConfirm, checks.canConfirmImport);
  setMenuChecked(menuBar, kMenuPlayPause, checks.playing);
  setMenuChecked(menuBar, kMenuPlayReverse, checks.reverse);
  setMenuChecked(menuBar, kMenuPlayMute, checks.muted);
  setMenuChecked(menuBar, kMenuViewFullscreen, checks.fullscreen);
  setMenuChecked(menuBar, kMenuViewHudToggle, checks.hudVisible);
  setMenuChecked(menuBar, kMenuViewHudPreview, checks.hudPreview);
  setMenuChecked(menuBar, kMenuViewMinimap, checks.minimapOpen);
  setMenuChecked(menuBar, kMenuViewOutline, checks.outlineEnabled);
  setMenuChecked(menuBar, kMenuViewPaneSplit, checks.paneSplit);
  setMenuChecked(menuBar, kMenuViewPlayerPanel, checks.playerPanelVisible);
  setMenuChecked(menuBar, kMenuCamFreeFly, checks.freeFly);
  setMenuChecked(menuBar, kMenuFxGameplay, checks.gameplayFx);
  setMenuChecked(menuBar, kMenuFxProjectile, checks.projectileTrajectory);
  setMenuChecked(menuBar, kMenuFxBulletTracer, checks.bulletTracer);
  setMenuChecked(menuBar, kMenuFxCosmetics, checks.cosmetics);
}

bool createUiShellChrome(HWND window, HINSTANCE instance, const KeyBindTable* keybinds,
    const KeyBindTable* secondaryKeybinds, UiShellChrome& chrome, bool fullscreen) {
  if (!window || chrome.active) return false;
  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES};
  InitCommonControlsEx(&icc);

  chrome.menuBar = createUiShellMenuBar(keybinds, secondaryKeybinds);
  if (!chrome.menuBar) return false;

  chrome.toolbar = CreateWindowExW(
    0,
    TOOLBARCLASSNAMEW,
    L"",
    WS_CHILD | TBSTYLE_FLAT | TBSTYLE_LIST | CCS_NORESIZE | CCS_NOPARENTALIGN | CCS_NODIVIDER,
    0, 0, 0, 0,
    window,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kUiShellToolbar)),
    instance,
    nullptr);
  if (chrome.toolbar) {
    SendMessageW(chrome.toolbar, TB_BUTTONSTRUCTSIZE, static_cast<WPARAM>(sizeof(TBBUTTON)), 0);
    struct ButtonSpec {
      int commandId;
      UiTextId textId;
      bool separatorBefore;
    };
    static constexpr ButtonSpec kButtons[] = {
      {kMenuFileOpen, UiTextId::ToolOpen, false},
      {kMenuPlayStepBack, UiTextId::ToolBack, true},
      {kMenuPlayPause, UiTextId::ToolPlayPause, false},
      {kMenuPlayStop, UiTextId::ToolStop, false},
      {kMenuPlayStepForward, UiTextId::ToolForward, false},
      {kMenuPlayReverse, UiTextId::ToolReverse, false},
      {kMenuCamModeCycle, UiTextId::ToolCamera, true},
      {kMenuCamResetToPlayer, UiTextId::ToolToPlayer, false},
      {kMenuViewMinimap, UiTextId::ToolMinimap, true},
      {kMenuViewPaneSplit, UiTextId::ToolSplit, false},
      {kMenuViewFullscreen, UiTextId::ToolFullscreen, false},
      {kMenuToolsSettings, UiTextId::ToolSettings, true},
    };
    std::vector<TBBUTTON> items;
    items.reserve(std::size(kButtons) * 2u);
    for (const auto& spec : kButtons) {
      if (spec.separatorBefore) {
        TBBUTTON sep{};
        sep.fsStyle = BTNS_SEP;
        items.push_back(sep);
      }
      TBBUTTON btn{};
      btn.iBitmap = I_IMAGENONE;
      btn.idCommand = spec.commandId;
      btn.fsState = TBSTATE_ENABLED;
      btn.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE | BTNS_SHOWTEXT;
      btn.iString = reinterpret_cast<INT_PTR>(uiText(spec.textId));
      items.push_back(btn);
    }
    SendMessageW(chrome.toolbar, TB_ADDBUTTONSW, static_cast<WPARAM>(items.size()),
      reinterpret_cast<LPARAM>(items.data()));
    SendMessageW(chrome.toolbar, TB_AUTOSIZE, 0, 0);
  }

  chrome.statusBar = CreateWindowExW(
    0,
    STATUSCLASSNAMEW,
    L"",
    WS_CHILD | CCS_NORESIZE | CCS_NOPARENTALIGN,
    0, 0, 0, 0,
    window,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kUiShellStatusBar)),
    instance,
    nullptr);

  chrome.playerPanel = CreateWindowExW(
    0,
    WC_LISTVIEWW,
    L"",
    WS_CHILD | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
    0, 0, 0, 0,
    window,
    reinterpret_cast<HMENU>(static_cast<INT_PTR>(kUiShellPlayerPanel)),
    instance,
    nullptr);
  if (chrome.playerPanel) {
    ListView_SetExtendedListViewStyle(chrome.playerPanel,
      LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    struct ColumnSpec {
      UiTextId textId;
      int width;
    };
    static constexpr ColumnSpec kCols[] = {
      {UiTextId::PanelColTeam, 40},
      {UiTextId::PanelColPlayer, 86},
      {UiTextId::PanelColClass, 48},
      {UiTextId::PanelColHealth, 42},
    };
    for (int col = 0; col < static_cast<int>(std::size(kCols)); ++col) {
      LVCOLUMNW lvc{};
      lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
      lvc.fmt = LVCFMT_LEFT;
      lvc.cx = kCols[col].width;
      lvc.pszText = const_cast<LPWSTR>(uiText(kCols[col].textId));
      SendMessageW(chrome.playerPanel, LVM_INSERTCOLUMNW,
        static_cast<WPARAM>(col), reinterpret_cast<LPARAM>(&lvc));
    }
  }

  if (!fullscreen) {
    SetMenu(window, chrome.menuBar);
    DrawMenuBar(window);
  }
  chrome.active = true;
  chrome.playerPanelPopulated = false;
  chrome.playerPanelSignature = 0;
  return true;
}

void destroyUiShellChrome(HWND window, UiShellChrome& chrome) {
  if (!chrome.active) return;
  if (window) SetMenu(window, nullptr);
  if (chrome.menuBar) {
    DestroyMenu(chrome.menuBar);
    chrome.menuBar = nullptr;
  }
  if (chrome.toolbar) {
    DestroyWindow(chrome.toolbar);
    chrome.toolbar = nullptr;
  }
  if (chrome.statusBar) {
    DestroyWindow(chrome.statusBar);
    chrome.statusBar = nullptr;
  }
  if (chrome.playerPanel) {
    DestroyWindow(chrome.playerPanel);
    chrome.playerPanel = nullptr;
  }
  chrome.active = false;
  chrome.playerPanelPopulated = false;
  chrome.playerPanelSignature = 0;
}

void layoutUiShellChrome(HWND window, UiShellChrome& chrome, const UiShellLayoutPlan& plan) {
  if (!chrome.active || !window || !plan.valid) return;
  const bool showBars = !plan.fullscreen;
  HMENU desiredMenu = showBars ? chrome.menuBar : nullptr;
  if (GetMenu(window) != desiredMenu) {
    SetMenu(window, desiredMenu);
    DrawMenuBar(window);
  }
  const auto& tb = plan.rects[static_cast<std::size_t>(UiShellRegionId::Toolbar)];
  if (chrome.toolbar) {
    MoveWindow(chrome.toolbar, tb.x, tb.y, tb.w, tb.h, TRUE);
    ShowWindow(chrome.toolbar, (showBars && tb.h > 0) ? SW_SHOW : SW_HIDE);
  }
  const auto& sb = plan.rects[static_cast<std::size_t>(UiShellRegionId::StatusBar)];
  if (chrome.statusBar) {
    MoveWindow(chrome.statusBar, sb.x, sb.y, sb.w, sb.h, TRUE);
    if (showBars && sb.h > 0 && sb.w > 0) {
      const int rightEdges[6] = {
        (sb.w * 20) / 100,
        (sb.w * 36) / 100,
        (sb.w * 54) / 100,
        (sb.w * 72) / 100,
        (sb.w * 84) / 100,
        -1,
      };
      SendMessageW(chrome.statusBar, SB_SETPARTS, 6, reinterpret_cast<LPARAM>(rightEdges));
    }
    ShowWindow(chrome.statusBar, (showBars && sb.h > 0) ? SW_SHOW : SW_HIDE);
  }
  const auto& panel = plan.rects[static_cast<std::size_t>(UiShellRegionId::PlayerPanel)];
  if (chrome.playerPanel) {
    const bool showPanel = showBars && plan.playerPanelVisible && panel.w > 0 && panel.h > 0;
    MoveWindow(chrome.playerPanel, panel.x, panel.y, panel.w, panel.h, TRUE);
    if (showPanel) {
      const int innerW = (std::max)(40, panel.w - 4);
      const int wTeam = (std::max)(32, (innerW * 18) / 100);
      const int wClass = (std::max)(36, (innerW * 22) / 100);
      const int wHealth = (std::max)(36, (innerW * 20) / 100);
      const int wPlayer = (std::max)(24, innerW - wTeam - wClass - wHealth);
      SendMessageW(chrome.playerPanel, LVM_SETCOLUMNWIDTH, 0, static_cast<LPARAM>(wTeam));
      SendMessageW(chrome.playerPanel, LVM_SETCOLUMNWIDTH, 1, static_cast<LPARAM>(wPlayer));
      SendMessageW(chrome.playerPanel, LVM_SETCOLUMNWIDTH, 2, static_cast<LPARAM>(wClass));
      SendMessageW(chrome.playerPanel, LVM_SETCOLUMNWIDTH, 3, static_cast<LPARAM>(wHealth));
    }
    ShowWindow(chrome.playerPanel, showPanel ? SW_SHOW : SW_HIDE);
  }
}

void updateUiShellStatusBar(const UiShellChrome& chrome, const UiShellStatusFields& fields,
    int statusBarWidth) {
  if (!chrome.active || !chrome.statusBar) return;
  if (statusBarWidth > 0) {
    const int rightEdges[6] = {
      (statusBarWidth * 20) / 100,
      (statusBarWidth * 36) / 100,
      (statusBarWidth * 54) / 100,
      (statusBarWidth * 72) / 100,
      (statusBarWidth * 84) / 100,
      -1,
    };
    SendMessageW(chrome.statusBar, SB_SETPARTS, 6, reinterpret_cast<LPARAM>(rightEdges));
  }

  wchar_t tickText[64]{};
  if (fields.hasDemo) {
    _snwprintf_s(tickText, _TRUNCATE, L"tick %d / %d", fields.tick, fields.totalTicks);
  } else {
    _snwprintf_s(tickText, _TRUNCATE, L"%s", uiText(UiTextId::StatusNoDemo));
  }

  const wchar_t* playState = fields.reverse
    ? uiText(UiTextId::StatusReverse)
    : (fields.playing ? uiText(UiTextId::StatusPlaying) : uiText(UiTextId::StatusPaused));
  wchar_t speedText[64]{};
  _snwprintf_s(speedText, _TRUNCATE, L"%s · %.2gx", playState, fields.speed);

  std::wstring camText;
  if (fields.cameraMode == 1) camText = uiText(UiTextId::StatusCamThirdPerson);
  else if (fields.cameraMode == 2) camText = uiText(UiTextId::StatusCamFreeLook);
  else camText = uiText(UiTextId::StatusCamFirstPerson);
  if (fields.freeFly) camText += uiText(UiTextId::StatusCamFreeFlySuffix);

  const std::wstring mapText = fields.mapName.empty()
    ? std::wstring(uiText(UiTextId::StatusNoDemo))
    : widenAscii(fields.mapName);
  const wchar_t* fxText = fields.fxEnabled
    ? uiText(UiTextId::StatusFxOn) : uiText(UiTextId::StatusFxOff);

  SendMessageW(chrome.statusBar, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(tickText));
  SendMessageW(chrome.statusBar, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(speedText));
  SendMessageW(chrome.statusBar, SB_SETTEXTW, 2, reinterpret_cast<LPARAM>(camText.c_str()));
  SendMessageW(chrome.statusBar, SB_SETTEXTW, 3, reinterpret_cast<LPARAM>(mapText.c_str()));
  SendMessageW(chrome.statusBar, SB_SETTEXTW, 4, reinterpret_cast<LPARAM>(fxText));
  SendMessageW(chrome.statusBar, SB_SETTEXTW, 5,
    reinterpret_cast<LPARAM>(uiText(UiTextId::StatusHintDefault)));
}

std::vector<UiShellPlayerRow> buildUiShellPlayerRows(const std::vector<OverviewPlayer>& players) {
  std::vector<UiShellPlayerRow> rows;
  rows.reserve(players.size());
  for (const auto& p : players) {
    if (p.entity < 0 || (p.team != 2 && p.team != 3)) continue;
    UiShellPlayerRow row;
    row.entity = p.entity;
    row.team = p.team;
    row.cls = p.cls;
    row.health = p.healthKnown ? p.health : 0;
    row.maxHealth = p.maxHealth;
    row.alive = p.alive;
    row.name = p.nameKnown && !p.name.empty()
      ? p.name : ("player " + std::to_string(p.entity));
    rows.push_back(std::move(row));
  }
  std::sort(rows.begin(), rows.end(), [](const UiShellPlayerRow& a, const UiShellPlayerRow& b) {
    if (a.team != b.team) return a.team < b.team;
    if (a.cls != b.cls) return a.cls < b.cls;
    return a.entity < b.entity;
  });
  return rows;
}

bool updateUiShellPlayerPanel(UiShellChrome& chrome, const std::vector<UiShellPlayerRow>& rows,
    std::int32_t activeEntity) {
  if (!chrome.active || !chrome.playerPanel) return false;
  const std::uint64_t sig = playerRowsSignature(rows, activeEntity);
  if (chrome.playerPanelPopulated && sig == chrome.playerPanelSignature) return false;
  chrome.playerPanelPopulated = true;
  chrome.playerPanelSignature = sig;

  SendMessageW(chrome.playerPanel, WM_SETREDRAW, FALSE, 0);
  SendMessageW(chrome.playerPanel, LVM_DELETEALLITEMS, 0, 0);
  for (int idx = 0; idx < static_cast<int>(rows.size()); ++idx) {
    const auto& r = rows[static_cast<std::size_t>(idx)];
    const wchar_t* teamText = (r.team == 2)
      ? uiText(UiTextId::PanelTeamRed) : uiText(UiTextId::PanelTeamBlu);
    LVITEMW item{};
    item.mask = LVIF_TEXT | LVIF_PARAM | LVIF_STATE;
    item.iItem = idx;
    item.pszText = const_cast<LPWSTR>(teamText);
    item.lParam = static_cast<LPARAM>(r.entity);
    if (r.entity == activeEntity) {
      item.state = LVIS_SELECTED | LVIS_FOCUSED;
      item.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
    }
    const int inserted = static_cast<int>(SendMessageW(
      chrome.playerPanel, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&item)));
    if (inserted < 0) continue;

    const std::wstring nameW = widenAscii(r.name);
    const wchar_t* clsW = classDisplayName(r.cls);
    wchar_t hpBuf[32]{};
    if (!r.alive) {
      _snwprintf_s(hpBuf, _TRUNCATE, L"%s", uiText(UiTextId::PanelStatusDead));
    } else {
      _snwprintf_s(hpBuf, _TRUNCATE, L"%d", r.health);
    }

    auto setCol = [&](int sub, const wchar_t* text) {
      LVITEMW subItem{};
      subItem.iSubItem = sub;
      subItem.pszText = const_cast<LPWSTR>(text);
      SendMessageW(chrome.playerPanel, LVM_SETITEMTEXTW,
        static_cast<WPARAM>(inserted), reinterpret_cast<LPARAM>(&subItem));
    };
    setCol(1, nameW.c_str());
    setCol(2, clsW);
    setCol(3, hpBuf);
  }
  SendMessageW(chrome.playerPanel, WM_SETREDRAW, TRUE, 0);
  return true;
}

std::int32_t uiShellPlayerPanelEntityAtRow(const UiShellChrome& chrome, int rowIndex) {
  if (!chrome.active || !chrome.playerPanel || rowIndex < 0) return -1;
  LVITEMW item{};
  item.mask = LVIF_PARAM;
  item.iItem = rowIndex;
  if (!SendMessageW(chrome.playerPanel, LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&item))) {
    return -1;
  }
  return static_cast<std::int32_t>(item.lParam);
}

UiShellTimelineMarkerTable buildUiShellTimelineMarkers(
    const std::vector<DemoFxChargeEdge>& chargeEdges,
    std::int32_t serverToEntryOffset,
    const MatchTimelineReport& timeline,
    const CameraBookmarkStore* bookmarks,
    std::int32_t totalPlaybackTicks) {
  UiShellTimelineMarkerTable table;
  table.totalPlaybackTicks = totalPlaybackTicks > 0 ? totalPlaybackTicks : 0;
  table.uberCount = chargeEdges.size();
  table.killCount = timeline.kills.size();
  table.marks.reserve(table.uberCount + table.killCount + kCameraBookmarkSlots);

  for (const auto& edge : chargeEdges) {
    UiShellTimelineMark mark;
    mark.kind = UiShellTimelineMarkKind::Uber;
    mark.playbackTick = edge.tick - serverToEntryOffset;
    mark.team = edge.ownerTeam;
    mark.uberOn = edge.on;
    table.marks.push_back(mark);
  }
  for (const auto& kill : timeline.kills) {
    UiShellTimelineMark mark;
    mark.kind = UiShellTimelineMarkKind::Kill;
    mark.playbackTick = kill.playbackTick;
    mark.team = kill.attackerTeam;
    mark.uberOn = false;
    table.marks.push_back(mark);
  }
  if (bookmarks) {
    for (std::size_t slot = 1; slot <= kCameraBookmarkSlots; ++slot) {
      const CameraBookmark& bm = bookmarks->at(slot);
      if (!bm.saved || bm.tick < 0) continue;
      UiShellTimelineMark mark;
      mark.kind = UiShellTimelineMarkKind::Bookmark;
      mark.playbackTick = bm.tick;
      mark.team = -1;
      mark.uberOn = false;
      table.marks.push_back(mark);
      ++table.bookmarkCount;
    }
  }
  return table;
}

int computeUiShellMarkerX(std::int32_t playbackTick, std::int32_t totalPlaybackTicks,
    int channelLeft, int channelRight) {
  if (channelRight <= channelLeft) return channelLeft;
  if (totalPlaybackTicks <= 0) return channelLeft;
  const std::int64_t clamped = std::clamp<std::int64_t>(
    playbackTick, 0, static_cast<std::int64_t>(totalPlaybackTicks));
  const std::int64_t span = static_cast<std::int64_t>(channelRight - channelLeft);
  return channelLeft + static_cast<int>((clamped * span) / totalPlaybackTicks);
}

void drawUiShellTimelineMarkers(HDC hdc, const RECT& controlRect, const RECT& channelRect,
    const UiShellTimelineMarkerTable& table) {
  if (!hdc || table.marks.empty()) return;
  const int left = channelRect.right > channelRect.left ? channelRect.left : controlRect.left + 8;
  const int right = channelRect.right > channelRect.left ? channelRect.right : controlRect.right - 8;
  if (right <= left || controlRect.bottom <= controlRect.top) return;

  HBRUSH redBrush = CreateSolidBrush(RGB(224, 56, 48));
  HBRUSH bluBrush = CreateSolidBrush(RGB(56, 128, 240));
  HBRUSH neutralBrush = CreateSolidBrush(RGB(220, 215, 200));
  HBRUSH bookmarkBrush = CreateSolidBrush(RGB(245, 165, 35));

  for (const auto& mark : table.marks) {
    const int x = computeUiShellMarkerX(mark.playbackTick, table.totalPlaybackTicks, left, right);
    RECT rect{};
    HBRUSH brush = neutralBrush;
    const int topPx = static_cast<int>(controlRect.top);
    const int botPx = static_cast<int>(controlRect.bottom);
    if (mark.kind == UiShellTimelineMarkKind::Bookmark) {
      brush = bookmarkBrush;
      rect = RECT{x - 1, topPx + 2, x + 2, (std::min)(botPx, topPx + 10)};
    } else if (mark.kind == UiShellTimelineMarkKind::Uber) {
      brush = (mark.team == 2) ? redBrush : ((mark.team == 3) ? bluBrush : neutralBrush);
      const int yTop = topPx + 2;
      const int yBot = (std::max)(yTop + 4, botPx - 2);
      rect = RECT{x - 1, yTop, x + (mark.uberOn ? 2 : 1), yBot};
    } else {
      brush = (mark.team == 2) ? redBrush : ((mark.team == 3) ? bluBrush : neutralBrush);
      const int midY = (topPx + botPx) / 2;
      const int yTop = (mark.team == 3) ? midY : topPx + 3;
      const int yBot = (mark.team == 3) ? botPx - 3 : midY;
      rect = RECT{x, yTop, x + 1, (std::max)(yTop + 2, yBot)};
    }
    if (brush) FillRect(hdc, &rect, brush);
  }

  if (redBrush) DeleteObject(redBrush);
  if (bluBrush) DeleteObject(bluBrush);
  if (neutralBrush) DeleteObject(neutralBrush);
  if (bookmarkBrush) DeleteObject(bookmarkBrush);
}

}  // namespace tf2::native
