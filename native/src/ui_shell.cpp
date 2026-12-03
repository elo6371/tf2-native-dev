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
  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_BAR_CLASSES};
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

  if (!fullscreen) {
    SetMenu(window, chrome.menuBar);
    DrawMenuBar(window);
  }
  chrome.active = true;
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
  chrome.active = false;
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

}  // namespace tf2::native
