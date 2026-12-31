#include <atomic>
#include "ui_strings.h"
#include "settings_panel.h"
#include "keybinds.h"
#include "native_ui.h"
#include "ui_theme.h"
#include "ui_d2d.h"

#include <commctrl.h>
#include <d2d1.h>
#include <dwrite.h>
#include <algorithm>
#include <array>
#include <cwchar>
#include <cstring>
#include <fstream>
#include "ui_tokens.h"

namespace tf2::native {
namespace { std::atomic<double> g_settingsLiveFrameMs{0.0}; }
namespace {

constexpr wchar_t kSettingsDialogClass[] = L"TF2DemoPlayerSettingsDialog";
HWND g_activeSettingsDialog = nullptr;
SettingsPanelContext g_boundContext{};

struct SettingsDialogState;

struct SettingsControlHook {
  HWND control = nullptr;
  WNDPROC original = nullptr;
  SettingsDialogState* state = nullptr;
};

constexpr int kSettingsFocusOrder[] = {
  kSettingsCheckFirstPerson, kSettingsCheckSwitchAnim, kSettingsCheckBulletTracer,
  kSettingsCheckCosmetics, kSettingsCheckHalloweenCosmetics, kSettingsButtonReset,
  kSettingsButtonApply, kSettingsButtonClose
};
constexpr int kSettingsFocusCount =
  static_cast<int>(sizeof(kSettingsFocusOrder) / sizeof(kSettingsFocusOrder[0]));

struct SettingsDialogState {
  SettingsPanelContext* context = nullptr;
  HFONT font = nullptr;
  bool closed = false;
  HWND dialog = nullptr;
  HWND titleLabel = nullptr;
  HWND firstPersonCheck = nullptr;
  HWND switchAnimCheck = nullptr;
  HWND bulletTracerCheck = nullptr;
  HWND cosmeticsCheck = nullptr;
  HWND halloweenCosmeticsCheck = nullptr;
  HWND hintLabel = nullptr;
  HWND resetButton = nullptr;
  HWND applyButton = nullptr;
  HWND closeButton = nullptr;
  SettingsControlHook hooks[kSettingsFocusCount] = {};
  int hookCount = 0;
};

int scaleDip(int dip, float dpiScale) {
  return static_cast<int>(static_cast<float>(dip) * dpiScale + 0.5f);
}

HFONT createDialogFont(UINT dpi) {
  const int height = -MulDiv(9, static_cast<int>(dpi), 72);
  return CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
    DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

void applyFontToControls(const SettingsDialogState& state, HFONT font) {
  if (!font) return;
  const HWND controls[] = {
    state.titleLabel, state.firstPersonCheck, state.switchAnimCheck,
    state.bulletTracerCheck, state.cosmeticsCheck, state.halloweenCosmeticsCheck, state.hintLabel,
    state.resetButton, state.applyButton, state.closeButton
  };
  for (HWND control : controls) {
    if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
  }
}

void applyLayoutToDialog(HWND dialog, SettingsDialogState& state, float dpiScale) {
  const SettingsPanelLayout plan = planSettingsPanelLayout(dpiScale);
  if (!plan.valid) return;
  const auto move = [](HWND control, const SettingsRect& rect) {
    if (control) MoveWindow(control, rect.x, rect.y, rect.w, rect.h, TRUE);
  };
  move(state.titleLabel, plan.title);
  move(state.firstPersonCheck, plan.firstPersonBundle);
  move(state.switchAnimCheck, plan.switchAnimation);
  move(state.bulletTracerCheck, plan.bulletTracer);
  move(state.cosmeticsCheck, plan.cosmetics);
  move(state.halloweenCosmeticsCheck, plan.halloweenCosmetics);
  move(state.hintLabel, plan.hint);
  move(state.resetButton, plan.resetButton);
  move(state.applyButton, plan.applyButton);
  move(state.closeButton, plan.closeButton);
  InvalidateRect(dialog, nullptr, TRUE);
}

void syncCheckboxesFromState(const SettingsDialogState& state) {
  if (!state.context || !state.context->persistent) return;
  const FeatureSettings& features = state.context->persistent->features;
  const auto setCheck = [](HWND control, bool checked) {
    if (control) {
      SendMessageW(control, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
    }
  };
  setCheck(state.firstPersonCheck, features.firstPersonBundle);
  setCheck(state.switchAnimCheck, features.switchAnimation);
  setCheck(state.bulletTracerCheck, features.bulletTracer);
  setCheck(state.cosmeticsCheck, features.cosmetics);
  setCheck(state.halloweenCosmeticsCheck, features.halloweenCosmetics);
}

bool applyCheckboxToggle(SettingsDialogState& state, int id, bool checked) {
  if (!state.context || !state.context->persistent) return false;
  PersistentSettings& persistent = *state.context->persistent;
  const SettingsRuntimeBindings& bindings = state.context->bindings;
  const char* keyName = nullptr;
  switch (id) {
  case kSettingsCheckFirstPerson:
    persistent.features.firstPersonBundle = checked;
    persistent.firstPersonBundleGiven = true;
    if (bindings.firstPerson) *bindings.firstPerson = checked;
    if (bindings.gestureLayer) *bindings.gestureLayer = checked;
    if (bindings.footOrientation) *bindings.footOrientation = checked;
    keyName = "firstPersonBundle";
    break;
  case kSettingsCheckSwitchAnim:
    persistent.features.switchAnimation = checked;
    persistent.switchAnimationGiven = true;
    if (bindings.switchAnimation) *bindings.switchAnimation = checked;
    keyName = "switchAnimation";
    break;
  case kSettingsCheckBulletTracer:
    persistent.features.bulletTracer = checked;
    persistent.bulletTracerGiven = true;
    if (bindings.bulletTracer) *bindings.bulletTracer = checked;
    keyName = "bulletTracer";
    break;
  case kSettingsCheckCosmetics:
    persistent.features.cosmetics = checked;
    persistent.render.cosmetics = checked;
    persistent.cosmeticsGiven = true;
    if (bindings.cosmetics) *bindings.cosmetics = checked;
    if (bindings.onCosmeticsChanged) bindings.onCosmeticsChanged(checked);
    keyName = "cosmetics";
    break;
  case kSettingsCheckHalloweenCosmetics:
    persistent.features.halloweenCosmetics = checked;
    persistent.render.halloweenCosmetics = checked;
    persistent.halloweenCosmeticsGiven = true;
    if (bindings.halloweenCosmetics) *bindings.halloweenCosmetics = checked;
    keyName = "halloweenCosmetics";
    break;
  default:
    return false;
  }
  const bool saved = saveSettings(persistent);
  if (bindings.onToggled && keyName) {
    bindings.onToggled(keyName, checked, saved);
  }
  return true;
}

constexpr UINT kDmGetDefId = WM_USER + 0;
constexpr UINT kDmSetDefId = WM_USER + 1;
constexpr LRESULT kDcHasDefId = 0x534B;

void moveSettingsFocus(SettingsDialogState& state, int targetId) {
  HWND target = settingsPanelControl(state.dialog, targetId);
  if (target) SetFocus(target);
}

void setCheckboxChecked(HWND control, bool checked) {
  if (control) {
    SendMessageW(control, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
  }
}

void stageCompiledDefaults(SettingsDialogState& state) {
  const FeatureSettings defaults{};
  setCheckboxChecked(state.firstPersonCheck, defaults.firstPersonBundle);
  setCheckboxChecked(state.switchAnimCheck, defaults.switchAnimation);
  setCheckboxChecked(state.bulletTracerCheck, defaults.bulletTracer);
  setCheckboxChecked(state.cosmeticsCheck, defaults.cosmetics);
  setCheckboxChecked(state.halloweenCosmeticsCheck, defaults.halloweenCosmetics);
}

// Returns true when the key was consumed. Tab/arrows move focus; Enter applies
// staged changes; Esc cancels them and closes the dialog.
bool handleSettingsDialogKey(HWND hwnd, SettingsDialogState& state, WPARAM key) {
  if (key == VK_RETURN) {
    applySettingsPanelChanges(hwnd);
    return true;
  }
  if (key == VK_ESCAPE) {
    state.closed = true;
    DestroyWindow(hwnd);
    return true;
  }
  const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  const HWND focus = GetFocus();
  const int currentId = focus && GetParent(focus) == hwnd
    ? GetDlgCtrlID(focus) : kSettingsFocusOrder[0];
  const int next = settingsPanelNavigate(currentId,
    static_cast<unsigned int>(key), shift);
  if (next != 0) {
    moveSettingsFocus(state, next);
    return true;
  }
  return false;
}

LRESULT CALLBACK settingsControlKeyboardProc(HWND hwnd, UINT message,
    WPARAM wParam, LPARAM lParam) {
  SettingsControlHook* hook = reinterpret_cast<SettingsControlHook*>(
    GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!hook || !hook->state || !hook->original) {
    return DefWindowProcW(hwnd, message, wParam, lParam);
  }
  if (message == WM_KEYDOWN
      && handleSettingsDialogKey(hook->state->dialog, *hook->state, wParam)) {
    return 0;
  }
  return CallWindowProcW(hook->original, hwnd, message, wParam, lParam);
}

void installControlHook(SettingsDialogState& state, HWND control) {
  if (!control || state.hookCount >= kSettingsFocusCount) return;
  SettingsControlHook& hook = state.hooks[state.hookCount];
  hook.control = control;
  hook.state = &state;
  SetWindowLongPtrW(control, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&hook));
  hook.original = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(control,
    GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(settingsControlKeyboardProc)));
  if (hook.original) ++state.hookCount;
}

void removeControlHooks(SettingsDialogState& state) {
  for (int i = 0; i < state.hookCount; ++i) {
    SettingsControlHook& hook = state.hooks[i];
    if (hook.control && IsWindow(hook.control) && hook.original) {
      SetWindowLongPtrW(hook.control, GWLP_USERDATA, 0);
      SetWindowLongPtrW(hook.control, GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(hook.original));
    }
  }
  state.hookCount = 0;
}

LRESULT CALLBACK settingsDialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  SettingsDialogState* state = reinterpret_cast<SettingsDialogState*>(
    GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (message) {
  case WM_CREATE: {
    const CREATESTRUCTW* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
    state = create ? static_cast<SettingsDialogState*>(create->lpCreateParams) : nullptr;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    if (!state) return -1;
    state->dialog = hwnd;
    const UINT dpi = GetDpiForWindow(hwnd);
    const float dpiScale = static_cast<float>(dpi) / 96.0f;
    const SettingsPanelLayout plan = planSettingsPanelLayout(dpiScale);
    if (!plan.valid) return -1;
    const auto make = [&](LPCWSTR className, LPCWSTR text, DWORD style, int id,
        const SettingsRect& rect) {
      return CreateWindowExW(0, className, text, WS_CHILD | WS_VISIBLE | style,
        rect.x, rect.y, rect.w, rect.h, hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        create->hInstance, nullptr);
    };
    state->titleLabel = make(L"STATIC", L"Feature Settings", SS_LEFT,
      kSettingsLabelTitle, plan.title);
    state->firstPersonCheck = make(L"BUTTON", L"First-person weapons && gestures",
      BS_AUTOCHECKBOX | WS_TABSTOP, kSettingsCheckFirstPerson, plan.firstPersonBundle);
    state->switchAnimCheck = make(L"BUTTON", L"Weapon switch animation",
      BS_AUTOCHECKBOX | WS_TABSTOP, kSettingsCheckSwitchAnim, plan.switchAnimation);
    state->bulletTracerCheck = make(L"BUTTON", L"Hitscan bullet tracers",
      BS_AUTOCHECKBOX | WS_TABSTOP, kSettingsCheckBulletTracer, plan.bulletTracer);
    state->cosmeticsCheck = make(L"BUTTON", L"Player cosmetics",
      BS_AUTOCHECKBOX | WS_TABSTOP, kSettingsCheckCosmetics, plan.cosmetics);
    state->halloweenCosmeticsCheck = make(L"BUTTON", L"Halloween cosmetics",
      BS_AUTOCHECKBOX | WS_TABSTOP, kSettingsCheckHalloweenCosmetics, plan.halloweenCosmetics);
    state->hintLabel = make(L"STATIC", L"Changes apply immediately; Reset stages defaults",
      SS_LEFT, kSettingsLabelHint, plan.hint);
    state->resetButton = make(L"BUTTON", L"Reset to defaults",
      BS_PUSHBUTTON | WS_TABSTOP, kSettingsButtonReset, plan.resetButton);
    state->applyButton = make(L"BUTTON", L"Apply",
      BS_DEFPUSHBUTTON | WS_TABSTOP, kSettingsButtonApply, plan.applyButton);
    state->closeButton = make(L"BUTTON", L"Close",
      BS_PUSHBUTTON | WS_TABSTOP, kSettingsButtonClose, plan.closeButton);
    state->font = createDialogFont(dpi);
    applyFontToControls(*state, state->font);
    syncCheckboxesFromState(*state);
    const HWND interactive[] = {
      state->firstPersonCheck, state->switchAnimCheck, state->bulletTracerCheck,
      state->cosmeticsCheck, state->halloweenCosmeticsCheck, state->resetButton, state->applyButton,
      state->closeButton
    };
    for (HWND control : interactive) installControlHook(*state, control);
    return 0;
  }
  case WM_COMMAND: {
    if (!state) break;
    const int id = LOWORD(wParam);
    const int notification = HIWORD(wParam);
    // IsDialogMessageW reports Esc as WM_COMMAND(IDCANCEL) and Enter as
    // WM_COMMAND(default ID) with no BN_CLICKED, so these are not gated on the
    // notification code.
    if (id == kSettingsButtonClose || id == IDCANCEL) {
      state->closed = true;
      DestroyWindow(hwnd);
      return 0;
    }
    if (id == kSettingsButtonReset) {
      resetSettingsPanelDefaults(hwnd);
      return 0;
    }
    if (id == kSettingsButtonApply || id == IDOK) {
      applySettingsPanelChanges(hwnd);
      return 0;
    }
    if (notification == BN_CLICKED) {
      HWND control = settingsPanelControl(hwnd, id);
      if (!control && lParam) control = reinterpret_cast<HWND>(lParam);
      if (control) {
        const bool checked = SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
        if (applyCheckboxToggle(*state, id, checked)) return 0;
      }
    }
    break;
  }
  case WM_KEYDOWN:
    if (state && handleSettingsDialogKey(hwnd, *state, wParam)) return 0;
    break;
  case kDmGetDefId:
    // IsDialogMessageW asks the dialog for its default push button; without
    // this a plain window class has none and Enter would not reach Apply.
    return static_cast<LRESULT>(MAKELRESULT(kSettingsButtonApply, kDcHasDefId));
  case kDmSetDefId:
    return DefWindowProcW(hwnd, message, wParam, lParam);
  case WM_DPICHANGED: {
    if (!state) break;
    const UINT newDpi = HIWORD(wParam);
    const float dpiScale = static_cast<float>(newDpi) / 96.0f;
    if (lParam) {
      const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
      SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
        suggested->right - suggested->left, suggested->bottom - suggested->top,
        SWP_NOZORDER | SWP_NOACTIVATE);
    }
    HFONT newFont = createDialogFont(newDpi);
    if (newFont) {
      if (state->font) DeleteObject(state->font);
      state->font = newFont;
      applyFontToControls(*state, state->font);
    }
    applyLayoutToDialog(hwnd, *state, dpiScale);
    return 0;
  }
  case WM_CTLCOLORSTATIC: {
    HDC hdc = reinterpret_cast<HDC>(wParam);
    if (hdc) {
      SetBkColor(hdc, GetSysColor(COLOR_BTNFACE));
      SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
    }
    return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
  }
  case WM_CLOSE:
    if (state) state->closed = true;
    DestroyWindow(hwnd);
    return 0;
  case WM_DESTROY:
    if (state) {
      removeControlHooks(*state);
      state->closed = true;
    }
    if (g_activeSettingsDialog == hwnd) g_activeSettingsDialog = nullptr;
    return 0;
  case WM_NCDESTROY:
    if (state) {
      if (state->font) DeleteObject(state->font);
      delete state;
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    }
    return 0;
  }
  return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool ensureSettingsDialogClassRegistered(HINSTANCE instance) {
  WNDCLASSEXW existing{};
  existing.cbSize = sizeof(existing);
  if (GetClassInfoExW(instance, kSettingsDialogClass, &existing)) return true;
  WNDCLASSEXW windowClass{};
  windowClass.cbSize = sizeof(windowClass);
  windowClass.lpfnWndProc = settingsDialogProc;
  windowClass.hInstance = instance;
  windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  windowClass.lpszClassName = kSettingsDialogClass;
  return RegisterClassExW(&windowClass) != 0;
}

} // namespace

SettingsPanelLayout planSettingsPanelLayout(float dpiScale) {
  const float scale = (std::max)(0.5f, (std::min)(dpiScale, 4.0f));
  SettingsPanelLayout plan{};
  plan.clientWidth = scaleDip(420, scale);
  const int margin = scaleDip(20, scale);
  const int rowWidth = plan.clientWidth - 2 * margin;
  const int titleHeight = scaleDip(22, scale);
  const int checkHeight = scaleDip(26, scale);
  const int gap = scaleDip(10, scale);
  const int hintHeight = scaleDip(20, scale);
  const int buttonWidth = scaleDip(96, scale);
  const int resetWidth = scaleDip(132, scale);
  const int buttonHeight = scaleDip(30, scale);

  int y = margin;
  plan.title = {margin, y, rowWidth, titleHeight};
  y += titleHeight + gap;
  plan.firstPersonBundle = {margin, y, rowWidth, checkHeight};
  y += checkHeight + gap;
  plan.switchAnimation = {margin, y, rowWidth, checkHeight};
  y += checkHeight + gap;
  plan.bulletTracer = {margin, y, rowWidth, checkHeight};
  y += checkHeight + gap;
  plan.cosmetics = {margin, y, rowWidth, checkHeight};
  y += checkHeight + gap;
  plan.halloweenCosmetics = {margin, y, rowWidth, checkHeight};
  y += checkHeight + scaleDip(12, scale);
  plan.hint = {margin, y, rowWidth, hintHeight};
  y += hintHeight + scaleDip(14, scale);
  plan.closeButton = {plan.clientWidth - margin - buttonWidth, y, buttonWidth, buttonHeight};
  plan.applyButton = {plan.closeButton.x - gap - buttonWidth, y, buttonWidth, buttonHeight};
  plan.resetButton = {margin, y, resetWidth, buttonHeight};
  plan.clientHeight = y + buttonHeight + margin;
  plan.valid = plan.clientWidth > 0 && plan.clientHeight > 0 && rowWidth > 0;
  return plan;
}

int settingsPanelNavigate(int currentId, unsigned int virtualKey, bool shift) {
  int index = -1;
  for (int i = 0; i < kSettingsFocusCount; ++i) {
    if (kSettingsFocusOrder[i] == currentId) {
      index = i;
      break;
    }
  }
  if (index < 0) return 0;
  bool previous = false;
  switch (virtualKey) {
  case VK_TAB: previous = shift; break;
  case VK_UP:
  case VK_LEFT: previous = true; break;
  case VK_DOWN:
  case VK_RIGHT: previous = false; break;
  default: return 0;
  }
  const int next = previous
    ? (index + kSettingsFocusCount - 1) % kSettingsFocusCount
    : (index + 1) % kSettingsFocusCount;
  return kSettingsFocusOrder[next];
}

void resetSettingsPanelDefaults(HWND dialog) {
  if (!dialog || !IsWindow(dialog)) return;
  SettingsDialogState* state = reinterpret_cast<SettingsDialogState*>(
    GetWindowLongPtrW(dialog, GWLP_USERDATA));
  if (state) stageCompiledDefaults(*state);
}

int applySettingsPanelChanges(HWND dialog) {
  if (!dialog || !IsWindow(dialog)) return -1;
  SettingsDialogState* state = reinterpret_cast<SettingsDialogState*>(
    GetWindowLongPtrW(dialog, GWLP_USERDATA));
  if (!state || !state->context || !state->context->persistent) return -1;
  struct Staged { int id; HWND control; bool current; };
  const FeatureSettings& features = state->context->persistent->features;
  const Staged staged[] = {
    {kSettingsCheckFirstPerson, state->firstPersonCheck, features.firstPersonBundle},
    {kSettingsCheckSwitchAnim, state->switchAnimCheck, features.switchAnimation},
    {kSettingsCheckBulletTracer, state->bulletTracerCheck, features.bulletTracer},
    {kSettingsCheckCosmetics, state->cosmeticsCheck, features.cosmetics},
    {kSettingsCheckHalloweenCosmetics, state->halloweenCosmeticsCheck, features.halloweenCosmetics}
  };
  int applied = 0;
  for (const Staged& item : staged) {
    if (!item.control) continue;
    const bool value = SendMessageW(item.control, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (value == item.current) continue;
    if (applyCheckboxToggle(*state, item.id, value)) ++applied;
  }
  return applied;
}

HWND createSettingsPanelWindow(HWND owner, HINSTANCE instance,
    SettingsPanelContext& context, bool showWindow) {
  if (!context.persistent) return nullptr;
  HINSTANCE effectiveInstance = instance ? instance : GetModuleHandleW(nullptr);
  if (!ensureSettingsDialogClassRegistered(effectiveInstance)) return nullptr;

  const UINT ownerDpi = owner ? GetDpiForWindow(owner) : 96u;
  const float dpiScale = static_cast<float>(ownerDpi ? ownerDpi : 96u) / 96.0f;
  const SettingsPanelLayout plan = planSettingsPanelLayout(dpiScale);
  if (!plan.valid) return nullptr;

  constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
  constexpr DWORD kExStyle = WS_EX_DLGMODALFRAME;
  RECT windowRect{0, 0, plan.clientWidth, plan.clientHeight};
  if (!AdjustWindowRectExForDpi(&windowRect, kStyle, FALSE, kExStyle, ownerDpi ? ownerDpi : 96u)) {
    AdjustWindowRectEx(&windowRect, kStyle, FALSE, kExStyle);
  }
  const int outerWidth = windowRect.right - windowRect.left;
  const int outerHeight = windowRect.bottom - windowRect.top;

  int posX = CW_USEDEFAULT;
  int posY = CW_USEDEFAULT;
  if (owner) {
    RECT ownerRect{};
    if (GetWindowRect(owner, &ownerRect)) {
      posX = ownerRect.left + ((ownerRect.right - ownerRect.left) - outerWidth) / 2;
      posY = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - outerHeight) / 2;
    }
  }

  SettingsDialogState* state = new SettingsDialogState();
  state->context = &context;
  HWND dialog = CreateWindowExW(
    kExStyle, kSettingsDialogClass, L"Settings - TF2 Demo Player",
    kStyle | (showWindow ? WS_VISIBLE : 0u),
    posX, posY, outerWidth, outerHeight,
    owner, nullptr, effectiveInstance, state);
  if (!dialog) {
    delete state;
    return nullptr;
  }
  g_activeSettingsDialog = dialog;
  if (showWindow) {
    ShowWindow(dialog, SW_SHOW);
    UpdateWindow(dialog);
    // Start keyboard navigation on the first feature checkbox, not on the
    // frame, so Tab/arrows reach every control immediately.
    if (state->firstPersonCheck) SetFocus(state->firstPersonCheck);
  }
  return dialog;
}

bool openSettingsPanel(HWND owner, HINSTANCE instance, SettingsPanelContext& context) {
  if (!context.persistent) return false;
  if (g_activeSettingsDialog && IsWindow(g_activeSettingsDialog)) {
    SetForegroundWindow(g_activeSettingsDialog);
    return true;
  }
  HWND dialog = createSettingsPanelWindow(owner, instance, context, true);
  if (!dialog) return false;

  const bool ownerWasEnabled = owner && IsWindowEnabled(owner) != FALSE;
  if (owner && ownerWasEnabled) EnableWindow(owner, FALSE);

  MSG msg{};
  while (IsWindow(dialog)) {
    const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
    if (got <= 0) {
      if (got == 0) PostQuitMessage(static_cast<int>(msg.wParam));
      break;
    }
    if (IsDialogMessageW(dialog, &msg)) continue;
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  if (owner && ownerWasEnabled && IsWindow(owner)) {
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
  }
  return true;
}

bool closeSettingsPanel(HWND dialog) {
  if (!dialog || !IsWindow(dialog)) return false;
  return DestroyWindow(dialog) != FALSE;
}

void syncSettingsPanelCheckboxes(HWND dialog) {
  if (!dialog || !IsWindow(dialog)) return;
  const SettingsDialogState* state = reinterpret_cast<const SettingsDialogState*>(
    GetWindowLongPtrW(dialog, GWLP_USERDATA));
  if (state) syncCheckboxesFromState(*state);
}

HWND settingsPanelControl(HWND dialog, int controlId) {
  if (!dialog || !IsWindow(dialog)) return nullptr;
  const SettingsDialogState* state = reinterpret_cast<const SettingsDialogState*>(
    GetWindowLongPtrW(dialog, GWLP_USERDATA));
  if (!state) return nullptr;
  switch (controlId) {
  case kSettingsLabelTitle: return state->titleLabel;
  case kSettingsCheckFirstPerson: return state->firstPersonCheck;
  case kSettingsCheckSwitchAnim: return state->switchAnimCheck;
  case kSettingsCheckBulletTracer: return state->bulletTracerCheck;
  case kSettingsCheckCosmetics: return state->cosmeticsCheck;
  case kSettingsCheckHalloweenCosmetics: return state->halloweenCosmeticsCheck;
  case kSettingsLabelHint: return state->hintLabel;
  case kSettingsButtonReset: return state->resetButton;
  case kSettingsButtonApply: return state->applyButton;
  case kSettingsButtonClose: return state->closeButton;
  default: return nullptr;
  }
}

void applyFeatureSettingsToRuntime(const FeatureSettings& features,
    const SettingsRuntimeBindings& bindings) {
  if (bindings.firstPerson) *bindings.firstPerson = features.firstPersonBundle;
  if (bindings.gestureLayer) *bindings.gestureLayer = features.firstPersonBundle;
  if (bindings.footOrientation) *bindings.footOrientation = features.firstPersonBundle;
  if (bindings.switchAnimation) *bindings.switchAnimation = features.switchAnimation;
  if (bindings.bulletTracer) *bindings.bulletTracer = features.bulletTracer;
  if (bindings.cosmetics) *bindings.cosmetics = features.cosmetics;
  if (bindings.halloweenCosmetics) *bindings.halloweenCosmetics = features.halloweenCosmetics;
  if (bindings.onCosmeticsChanged) bindings.onCosmeticsChanged(features.cosmetics);
}

void applyGivenFeatureSettingsToRuntime(const PersistentSettings& persistent,
    const SettingsRuntimeBindings& bindings) {
  if (persistent.firstPersonBundleGiven) {
    if (bindings.firstPerson) *bindings.firstPerson = persistent.features.firstPersonBundle;
    if (bindings.gestureLayer) *bindings.gestureLayer = persistent.features.firstPersonBundle;
    if (bindings.footOrientation) *bindings.footOrientation = persistent.features.firstPersonBundle;
  }
  if (persistent.switchAnimationGiven && bindings.switchAnimation) {
    *bindings.switchAnimation = persistent.features.switchAnimation;
  }
  if (persistent.bulletTracerGiven && bindings.bulletTracer) {
    *bindings.bulletTracer = persistent.features.bulletTracer;
  }
  if (persistent.cosmeticsGiven) {
    if (bindings.cosmetics) *bindings.cosmetics = persistent.features.cosmetics;
    if (bindings.onCosmeticsChanged) bindings.onCosmeticsChanged(persistent.features.cosmetics);
  }
  if (persistent.halloweenCosmeticsGiven && bindings.halloweenCosmetics) {
    *bindings.halloweenCosmetics = persistent.features.halloweenCosmetics;
  }
}

void bindSettingsPanelContext(PersistentSettings* persistent,
    const SettingsRuntimeBindings& bindings) {
  g_boundContext.persistent = persistent;
  g_boundContext.bindings = bindings;
}

SettingsPanelContext* boundSettingsPanelContext() {
  return g_boundContext.persistent ? &g_boundContext : nullptr;
}

namespace {
constexpr int kShortcutActions = 4470;
constexpr int kShortcutChord = 4471;
constexpr int kShortcutApply = 4472;
constexpr int kShortcutStatus = 4473;
constexpr int kFullscreenMinimap = 4474;
constexpr int kWorkspacePage = 4500;
constexpr int kWorkspaceSearch = 4510;
constexpr int kWorkspaceQuality = 4511;
constexpr int kWorkspaceScale = 4512;
constexpr int kWorkspaceVsync = 4513;
// FPS cap selector removed (fixed 240Hz default).
constexpr int kWorkspaceKills = 4514;
constexpr int kWorkspaceDamage = 4515;
constexpr int kWorkspaceTrails = 4516;
constexpr int kWorkspaceBullets = 4517;
constexpr int kWorkspaceSightLines = 4590;
constexpr int kWorkspaceRagdolls = 4591;
constexpr int kWorkspaceExplosions = 4592;
constexpr int kWorkspaceStickyRadius = 4593;
constexpr int kWorkspaceExtTaunts = 4594;
constexpr int kWorkspaceTauntAuto3P = 4595;
constexpr int kWorkspaceVolume = 4518;
constexpr int kWorkspaceReset = 4519;
constexpr int kWorkspaceQualityLabel = 4520;
constexpr int kWorkspaceScaleLabel = 4521;
constexpr int kWorkspaceVolumeLabel = 4522;
constexpr int kWorkspaceShortcutLabel = 4523;
constexpr int kWorkspaceChordLabel = 4524;
constexpr int kWorkspacePath = 4525;
constexpr int kWorkspaceDetection = 4526;
constexpr int kWorkspaceLanguageLabel = 4527;
constexpr int kWorkspaceLanguage = 4528;
constexpr int kWorkspaceHeading = 4529;
constexpr int kHitFeedbackVolumeLabel = 4530;
constexpr int kHitFeedbackVolume = 4531;
constexpr int kWorkspaceSection = 4532;
constexpr int kWorkspaceScaleSlider = 4533;
constexpr int kWorkspaceVolumeSlider = 4534;
constexpr int kHitFeedbackVolumeSlider = 4535;
constexpr int kDemoCacheLabel = 4536;
constexpr int kDemoCachePath = 4537;
constexpr int kDemoCacheSave = 4538;
constexpr int kWorkspaceAntiAliasingLabel = 4539;
constexpr int kWorkspaceAntiAliasing = 4540;
constexpr int kWorkspaceTexResLabel = 4541;
constexpr int kWorkspaceTexRes = 4542;
constexpr int kWorkspaceTexDetailLabel = 4543;
constexpr int kWorkspaceTexDetail = 4544;
constexpr int kWorkspaceAnisoLabel = 4545;
constexpr int kWorkspaceAniso = 4546;
constexpr int kWorkspaceCosmetics = 4547;
constexpr int kWorkspaceLivePerf = 4548;
constexpr int kWorkspaceModelLodLabel = 4549;
constexpr int kWorkspaceModelLod = 4550;
constexpr int kWorkspaceSky3d = 4551;
constexpr int kWorkspaceWater = 4552;
constexpr int kWorkspaceWorldLights = 4553;
constexpr int kWorkspaceTrajHigh = 4554;
constexpr int kWorkspaceRapidFire = 4555;
constexpr int kWorkspaceHalloweenCosmetics = 4556;
constexpr int kWorkspaceDamageBatch = 4557;

int aaComboIndex(int aa) {
  if (aa >= 8) return 3;
  if (aa >= 4) return 2;
  if (aa >= 2) return 1;
  return 0;
}
int aaFromComboIndex(LRESULT idx) {
  if (idx == 3) return 8;
  if (idx == 2) return 4;
  if (idx == 1) return 2;
  return 0;
}
int texResComboIndex(int atlasMax) {
  if (atlasMax >= 1024) return 2;
  if (atlasMax >= 512) return 1;
  return 0;
}
int texResFromComboIndex(LRESULT idx) {
  if (idx == 2) return 1024;
  if (idx == 1) return 512;
  return 128;
}
int texDetailComboIndex(int mipBias) {
  if (mipBias <= 0) return 0;
  if (mipBias == 1) return 1;
  if (mipBias == 2) return 2;
  return 3;
}
int texDetailFromComboIndex(LRESULT idx) {
  if (idx <= 0) return 0;
  if (idx == 1) return 1;
  if (idx == 2) return 2;
  return 3;
}
int anisoComboIndex(int level) {
  if (level >= 16) return 4;
  if (level >= 8) return 3;
  if (level >= 4) return 2;
  if (level >= 2) return 1;
  return 0;
}
int anisoFromComboIndex(LRESULT idx) {
  if (idx == 4) return 16;
  if (idx == 3) return 8;
  if (idx == 2) return 4;
  if (idx == 1) return 2;
  return 1;
}
int modelLodComboIndex(int lod) { return lod <= 0 ? 0 : lod == 1 ? 1 : lod == 2 ? 2 : 3; }
int modelLodFromComboIndex(LRESULT idx) { return idx == 0 ? 0 : idx == 1 ? 1 : idx == 2 ? 2 : 4; }
int qualityPresetComboIndex(QualityPreset p) { return p == QualityPreset::Standard ? 1 : p == QualityPreset::LowMemory ? 2 : 0; }
inline COLORREF rgbFromThemeToken(UiPalette token) {
  const std::uint32_t c = uiThemePaletteRgb(uiTheme(), token);
  return RGB((c >> 16) & 0xFFu, (c >> 8) & 0xFFu, c & 0xFFu);
}
inline COLORREF settingsBackground() { return rgbFromThemeToken(UiPalette::Background); }
inline COLORREF settingsSidebar() { return rgbFromThemeToken(UiPalette::Background); }
inline COLORREF settingsPanel() { return rgbFromThemeToken(UiPalette::Panel); }
inline COLORREF settingsHighlight() { return rgbFromThemeToken(UiPalette::Highlight); }
inline COLORREF settingsLine() { return rgbFromThemeToken(UiPalette::Line); }
inline COLORREF settingsText() { return rgbFromThemeToken(UiPalette::Text); }
inline COLORREF settingsMuted() { return rgbFromThemeToken(UiPalette::Muted); }
inline COLORREF settingsAccent() { return rgbFromThemeToken(UiPalette::Accent); }
inline COLORREF settingsAccentText() {
  const COLORREF a = settingsAccent();
  const int luma = (299 * GetRValue(a) + 587 * GetGValue(a) + 114 * GetBValue(a)) / 1000;
  return luma > 165 ? RGB(20, 22, 26) : RGB(250, 250, 252);
}

inline D2D1_COLOR_F d2dColor(COLORREF c, float alpha = 1.0f) {
  return D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, alpha);
}

struct SettingsD2DContext {
  ID2D1Factory* factory = nullptr;
  ID2D1DCRenderTarget* target = nullptr;
  bool attempted = false;

  bool ensure() {
    if (target) return true;
    if (attempted) return false;
    attempted = true;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory)) || !factory) return false;
    const D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
      D2D1_RENDER_TARGET_TYPE_DEFAULT,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
      96.0f, 96.0f, D2D1_RENDER_TARGET_USAGE_GDI_COMPATIBLE, D2D1_FEATURE_LEVEL_DEFAULT);
    if (FAILED(factory->CreateDCRenderTarget(&props, &target)) || !target) {
      factory->Release();
      factory = nullptr;
      return false;
    }
    target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    return true;
  }
  ~SettingsD2DContext() {
    if (target) target->Release();
    if (factory) factory->Release();
  }
};

SettingsD2DContext& settingsD2D() {
  static SettingsD2DContext ctx;
  return ctx;
}

const UiTextId kPageNames[] = {UiTextId::Graphics, UiTextId::Playback, UiTextId::Display, UiTextId::Sound,
  UiTextId::Shortcuts, UiTextId::AnomalyDetection, UiTextId::PathsAndCache};

// fpsCap combo helpers removed (fixed 240Hz default).

constexpr std::array kWorkspaceToggles{kWorkspaceVsync, kWorkspaceKills, kWorkspaceDamage,
  kWorkspaceDamageBatch, kWorkspaceTrails, kWorkspaceBullets, kFullscreenMinimap, kWorkspaceCosmetics,
  kWorkspaceSky3d, kWorkspaceWater, kWorkspaceWorldLights, kWorkspaceTrajHigh, kWorkspaceRapidFire,
  kWorkspaceHalloweenCosmetics, kWorkspaceSightLines, kWorkspaceRagdolls,
  kWorkspaceExplosions, kWorkspaceStickyRadius, kWorkspaceExtTaunts, kWorkspaceTauntAuto3P};

void paintRoundedRect(HDC dc, const RECT& r, int radius, COLORREF fill, COLORREF border) {
  if (r.right <= r.left || r.bottom <= r.top) return;
  auto& d2d = settingsD2D();
  if (d2d.ensure()) {
    RECT bindRc = r;
    if (SUCCEEDED(d2d.target->BindDC(dc, &bindRc))) {
      d2d.target->BeginDraw();
      const float w = static_cast<float>(r.right - r.left);
      const float h = static_cast<float>(r.bottom - r.top);
      const float rad = (std::min)(static_cast<float>(radius) * 0.5f, (std::min)(w, h) * 0.5f);
      const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(
        D2D1::RectF(0.5f, 0.5f, w - 0.5f, h - 0.5f), rad, rad);
      ID2D1SolidColorBrush* fillBr = nullptr;
      ID2D1SolidColorBrush* borderBr = nullptr;
      if (SUCCEEDED(d2d.target->CreateSolidColorBrush(d2dColor(fill), &fillBr)) && fillBr) {
        d2d.target->FillRoundedRectangle(rr, fillBr);
        fillBr->Release();
      }
      if (border != fill && SUCCEEDED(d2d.target->CreateSolidColorBrush(d2dColor(border), &borderBr)) && borderBr) {
        d2d.target->DrawRoundedRectangle(rr, borderBr, 1.0f);
        borderBr->Release();
      }
      d2d.target->EndDraw();
      return;
    }
  }
  HBRUSH br = CreateSolidBrush(fill);
  HPEN pen = CreatePen(PS_SOLID, 1, border);
  HGDIOBJ oldBr = SelectObject(dc, br);
  HGDIOBJ oldPen = SelectObject(dc, pen);
  RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
  SelectObject(dc, oldPen);
  SelectObject(dc, oldBr);
  DeleteObject(pen);
  DeleteObject(br);
}

void paintToggleSwitch(HDC dc, const RECT& track, bool checked) {
  if (track.right <= track.left || track.bottom <= track.top) return;
  const COLORREF trackFill = checked ? settingsAccent() : settingsBackground();
  const COLORREF trackBorder = checked ? settingsAccent() : settingsLine();
  const COLORREF knobColor = checked ? RGB(250, 248, 245) : settingsMuted();
  auto& d2d = settingsD2D();
  if (d2d.ensure()) {
    RECT bindRc = track;
    if (SUCCEEDED(d2d.target->BindDC(dc, &bindRc))) {
      d2d.target->BeginDraw();
      const float w = static_cast<float>(track.right - track.left);
      const float h = static_cast<float>(track.bottom - track.top);
      const float pillR = h * 0.5f;
      const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(
        D2D1::RectF(0.5f, 0.5f, w - 0.5f, h - 0.5f), pillR, pillR);
      ID2D1SolidColorBrush* fillBr = nullptr;
      ID2D1SolidColorBrush* borderBr = nullptr;
      ID2D1SolidColorBrush* knobBr = nullptr;
      if (SUCCEEDED(d2d.target->CreateSolidColorBrush(d2dColor(trackFill), &fillBr)) && fillBr) {
        d2d.target->FillRoundedRectangle(rr, fillBr);
        fillBr->Release();
      }
      if (!checked && SUCCEEDED(d2d.target->CreateSolidColorBrush(d2dColor(trackBorder), &borderBr)) && borderBr) {
        d2d.target->DrawRoundedRectangle(rr, borderBr, 1.0f);
        borderBr->Release();
      }
      if (SUCCEEDED(d2d.target->CreateSolidColorBrush(d2dColor(knobColor), &knobBr)) && knobBr) {
        const float pad = (std::max)(2.5f, h * 0.15f);
        const float knobR = (h * 0.5f) - pad;
        const float cx = checked ? (w - pad - knobR) : (pad + knobR);
        d2d.target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, h * 0.5f), knobR, knobR), knobBr);
        knobBr->Release();
      }
      d2d.target->EndDraw();
      return;
    }
  }
  paintRoundedRect(dc, track, track.bottom - track.top, trackFill, trackBorder);
  const LONG pad = 3;
  const LONG diam = (track.bottom - track.top) - pad * 2;
  const LONG kx = checked ? (track.right - pad - diam) : (track.left + pad);
  paintRoundedRect(dc, RECT{kx, track.top + pad, kx + diam, track.bottom - pad}, diam, knobColor, knobColor);
}

std::size_t workspaceToggleIndex(int id) {
  return static_cast<std::size_t>(std::find(kWorkspaceToggles.begin(),
    kWorkspaceToggles.end(), id) - kWorkspaceToggles.begin());
}

void paintSettingsRect(HDC dc, const RECT& region, COLORREF color) {
  const HBRUSH brush = CreateSolidBrush(color);
  FillRect(dc, &region, brush);
  DeleteObject(brush);
}

unsigned& hitFeedbackVolumePreference() {
  static unsigned percent = (std::min)(100u, GetPrivateProfileIntW(
    L"audio", L"hitFeedbackVolume", 100, settingsPath().c_str()));
  return percent;
}

bool& fullscreenMinimapPreference() {
  static bool enabled = GetPrivateProfileIntW(L"display", L"fullscreenMinimap", 0,
    settingsPath().c_str()) != 0;
  return enabled;
}

struct ShortcutAction {
  KeyBindTable* table;
  std::string id;
  std::wstring label;
};

struct ShortcutEditor {
  std::vector<ShortcutAction> actions;
  Renderer* renderer = nullptr;
  NativeUiController* ui = nullptr;
  bool* stackDamageNumbers = nullptr;
  int page = 0;
  HFONT font = nullptr;
  std::array<bool, kWorkspaceToggles.size()> toggleValues{};
};

LRESULT CALLBACK shortcutListProc(HWND list, UINT message, WPARAM wp, LPARAM lp,
                                  UINT_PTR id, DWORD_PTR) {
  if (message == WM_NCDESTROY) RemoveWindowSubclass(list, shortcutListProc, id);
  if (message == WM_LBUTTONUP) {
    const LRESULT hit = SendMessageW(list, LB_ITEMFROMPOINT, 0, lp);
    const int item = LOWORD(hit);
    RECT row{};
    const LONG x = static_cast<short>(LOWORD(lp));
    const UINT dpi = GetDpiForWindow(list);
    if (!HIWORD(hit) && SendMessageW(list, LB_GETITEMRECT, item,
          reinterpret_cast<LPARAM>(&row)) != LB_ERR
        && x >= row.right - MulDiv(151, dpi, 96) && x < row.right - MulDiv(8, dpi, 96)) {
      const LRESULT result = DefSubclassProc(list, message, wp, lp);
      SendMessageW(list, LB_SETCURSEL, item, 0);
      const HWND dialog = GetParent(list);
      SendMessageW(dialog, WM_COMMAND, MAKEWPARAM(kShortcutActions, LBN_DBLCLK),
        reinterpret_cast<LPARAM>(list));
      return result;
    }
  }
  return DefSubclassProc(list, message, wp, lp);
}

std::wstring shortcutLabel(const std::string& action) {
  if (action == "hud.broadcast") return uiText(UiTextId::BroadcastHud);
  if (action == "playback.slower") return uiText(UiTextId::SlowPlayback);
  if (action == "playback.resetSpeed") return uiText(UiTextId::ResetPlaybackSpeed);
  if (action == "playback.faster") return uiText(UiTextId::FasterPlayback);
  if (action == "hud.outline") return uiText(UiTextId::Outline);
  if (action == "hud.overview") return uiText(UiTextId::ToolMinimap);
  if (action == "hud.toggle") return uiText(UiTextId::MenuViewHudToggle);
  if (action == "hud.preview") return uiText(UiTextId::MenuViewHudPreview);
  if (action == "hud.reset") return uiText(UiTextId::MenuViewHudReset);
  if (action == "ui.matchStats") return uiText(UiTextId::MatchStats);
  return std::wstring(action.begin(), action.end());
}

LRESULT CALLBACK shortcutEditorProc(HWND dialog, UINT message, WPARAM wp, LPARAM lp) {
  if (message == WM_NCCREATE) {
    const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lp);
    SetWindowLongPtrW(dialog, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
  }
  auto* editor = reinterpret_cast<ShortcutEditor*>(GetWindowLongPtrW(dialog, GWLP_USERDATA));
  if (!editor) return DefWindowProcW(dialog, message, wp, lp);
  const auto px = [dpi = GetDpiForWindow(dialog)](int dip) { return MulDiv(dip, dpi, 96); };
  const auto showPage = [&]() {
    const int page = editor->page;
    SetDlgItemTextW(dialog, kWorkspaceSection, uiText(kPageNames[page]));
    for (int i = 0; i < static_cast<int>(std::size(kPageNames)); ++i) {
      InvalidateRect(GetDlgItem(dialog, kWorkspacePage + i), nullptr, TRUE);
    }
    const int ids[][26] = {
      {kWorkspaceQualityLabel, kWorkspaceQuality, kWorkspaceScaleLabel, kWorkspaceScale, kWorkspaceVsync, kWorkspaceReset, kWorkspaceScaleSlider,
        kWorkspaceAntiAliasingLabel, kWorkspaceAntiAliasing, kWorkspaceTexResLabel, kWorkspaceTexRes,
        kWorkspaceTexDetailLabel, kWorkspaceTexDetail, kWorkspaceAnisoLabel, kWorkspaceAniso,
        kWorkspaceModelLodLabel, kWorkspaceModelLod, kWorkspaceSky3d, kWorkspaceWater, kWorkspaceWorldLights, kWorkspaceTrajHigh, kWorkspaceLivePerf},
      {kWorkspaceKills, kWorkspaceExtTaunts, kWorkspaceTauntAuto3P},
      {kWorkspaceDamage, kWorkspaceDamageBatch, kWorkspaceTrails, kWorkspaceBullets, kFullscreenMinimap, kWorkspaceCosmetics, kWorkspaceHalloweenCosmetics, kWorkspaceSightLines, kWorkspaceRagdolls, kWorkspaceExplosions, kWorkspaceStickyRadius, kWorkspaceLanguageLabel, kWorkspaceLanguage},
      {kWorkspaceVolumeLabel, kWorkspaceVolume, kHitFeedbackVolumeLabel, kHitFeedbackVolume, kWorkspaceVolumeSlider, kHitFeedbackVolumeSlider},
      {kWorkspaceShortcutLabel, kShortcutActions, kWorkspaceChordLabel, kShortcutChord, kShortcutApply},
      {kWorkspaceDetection, kWorkspaceRapidFire},
      {kWorkspacePath, kDemoCacheLabel, kDemoCachePath, kDemoCacheSave},
    };
    for (int i = 0; i < static_cast<int>(std::size(ids)); ++i) {
      for (const int id : ids[i]) {
        if (id != 0) ShowWindow(GetDlgItem(dialog, id), page == i ? SW_SHOW : SW_HIDE);
      }
    }
    if (const HWND statusCtrl = GetDlgItem(dialog, kShortcutStatus)) {
      if (page == 4) {
        SetWindowTextW(statusCtrl, uiText(UiTextId::CaptureShortcut));
        ShowWindow(statusCtrl, SW_SHOW);
      } else {
        SetWindowTextW(statusCtrl, L"");
        ShowWindow(statusCtrl, SW_HIDE);
      }
    }
    InvalidateRect(dialog, nullptr, FALSE);
  };
  const auto applyMasterVolume = [&](UINT rawPercent, bool persist, bool syncControls) {
    if (!editor->ui) return;
    const UINT clamped = (std::min)(rawPercent, 100u);
    if (clamped > 0 && editor->ui->muted()) editor->ui->toggleMute();
    editor->ui->setVolume(static_cast<float>(clamped) / 100.0f);
    if (persist) editor->ui->saveSettings();
    if (syncControls) {
      SetDlgItemInt(dialog, kWorkspaceVolume, clamped, FALSE);
      SendDlgItemMessageW(dialog, kWorkspaceVolumeSlider, TBM_SETPOS, TRUE, clamped);
      if (const HWND s = GetDlgItem(dialog, kWorkspaceVolumeSlider)) {
        InvalidateRect(s, nullptr, FALSE);
      }
    }
  };
  const auto applyHitFeedbackVolume = [&](UINT rawPercent, bool persist, bool syncControls) {
    const UINT clamped = (std::min)(rawPercent, 100u);
    if (persist) {
      if (WritePrivateProfileStringW(L"audio", L"hitFeedbackVolume",
          std::to_wstring(clamped).c_str(), settingsPath().c_str())) {
        hitFeedbackVolumePreference() = clamped;
      }
    } else {
      hitFeedbackVolumePreference() = clamped;
    }
    if (syncControls) {
      SetDlgItemInt(dialog, kHitFeedbackVolume, hitFeedbackVolumePreference(), FALSE);
      SendDlgItemMessageW(dialog, kHitFeedbackVolumeSlider, TBM_SETPOS, TRUE, hitFeedbackVolumePreference());
      if (const HWND s = GetDlgItem(dialog, kHitFeedbackVolumeSlider)) {
        InvalidateRect(s, nullptr, FALSE);
      }
    }
  };
  const auto commitPendingAudioEdits = [&]() {
    if (editor->ui) {
      BOOL valid = FALSE;
      const UINT volume = GetDlgItemInt(dialog, kWorkspaceVolume, &valid, FALSE);
      if (valid) applyMasterVolume(volume, true, false);
    }
    BOOL validHit = FALSE;
    const UINT hitPct = GetDlgItemInt(dialog, kHitFeedbackVolume, &validHit, FALSE);
    if (validHit) applyHitFeedbackVolume(hitPct, true, false);
  };
  const auto populateShortcuts = [&](LRESULT selected) {
    const HWND list = GetDlgItem(dialog, kShortcutActions);
    const LRESULT top = SendMessageW(list, LB_GETTOPINDEX, 0, 0);
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    for (const auto& action : editor->actions) {
      SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(action.label.c_str()));
    }
    SendMessageW(list, LB_SETCURSEL, selected, 0);
    SendMessageW(list, LB_SETTOPINDEX, top, 0);
  };
  const auto refresh = [&]() {
    const LRESULT index = SendDlgItemMessageW(dialog, kShortcutActions, LB_GETCURSEL, 0, 0);
    if (index < 0 || static_cast<std::size_t>(index) >= editor->actions.size()) return;
    const auto& action = editor->actions[static_cast<std::size_t>(index)];
    const auto chord = formatChord(action.table->actionKey(action.id));
    SetDlgItemTextW(dialog, kShortcutChord, std::wstring(chord.begin(), chord.end()).c_str());
    SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::CaptureShortcut));
  };
  switch (message) {
  case WM_CREATE: {
    editor->font = CreateFontW(-px(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
      DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    const auto child = [&](DWORD ex, const wchar_t* type, const wchar_t* label, DWORD style,
                           int id, int x, int y, int w, int h) {
      const HWND control = CreateWindowExW(ex, type, label, WS_CHILD | WS_VISIBLE | style,
        px(x), px(y), px(w), px(h), dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
      if (control) SendMessageW(control, WM_SETFONT,
        reinterpret_cast<WPARAM>(editor->font
          ? editor->font : reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT))), TRUE);
      return control;
    };
    const auto toggle = [&](int id, UiTextId label, int y, bool checked) {
      editor->toggleValues[workspaceToggleIndex(id)] = checked;
      child(0, L"BUTTON", uiText(label), WS_TABSTOP | BS_OWNERDRAW, id, 169, y, 632, 40);
    };
    INITCOMMONCONTROLSEX common{sizeof(common), ICC_BAR_CLASSES};
    InitCommonControlsEx(&common);
    const auto slider = [&](int id, int y, int minimum, int value) {
      const HWND control = child(0, TRACKBAR_CLASSW, L"", WS_TABSTOP | TBS_NOTICKS,
        id, 516, y, 165, 29);
      SendMessageW(control, TBM_SETRANGE, TRUE, MAKELONG(minimum, id == kWorkspaceScaleSlider ? 125 : 100));
      SendMessageW(control, TBM_SETPOS, TRUE, value);
    };
    for (int i = 0; i < static_cast<int>(std::size(kPageNames)); ++i) {
      child(0, L"BUTTON", uiText(kPageNames[i]), WS_TABSTOP | BS_OWNERDRAW,
        kWorkspacePage + i, 0, 52 + i * 38, 150, 38);
    }
    const HWND search = child(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL,
      kWorkspaceSearch, 565, 9, 246, 28);
    SendMessageW(search, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(uiText(UiTextId::SearchSettings)));
    child(0, L"STATIC", uiText(UiTextId::ToolSettings), 0, kWorkspaceHeading, 16, 13, 150, 24);
    child(0, L"STATIC", uiText(kPageNames[editor->page]), 0,
      kWorkspaceSection, 169, 61, 630, 22);
    child(0, L"STATIC", uiText(UiTextId::Quality), 0, kWorkspaceQualityLabel, 170, 103, 280, 26);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, kWorkspaceQuality, 584, 98, 216, 116);
    SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiText(UiTextId::DefaultQuality)));
    SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiPick(L"标准画质 (高细节)", L"Standard (High Quality)", L"표준 화질 (고품질)")));
    SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiText(UiTextId::LowQuality)));
    const auto* context = boundSettingsPanelContext();
    const auto render = editor->renderer ? editor->renderer->settings()
      : context ? context->persistent->render : RenderSettings{};
    SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_SETCURSEL, qualityPresetComboIndex(render.preset), 0);
    const auto scale = static_cast<int>(render.renderScale * 100.0f + 0.5f);
    child(0, L"STATIC", uiText(UiTextId::RenderScale), 0, kWorkspaceScaleLabel, 170, 145, 300, 26);
    slider(kWorkspaceScaleSlider, 137, 50, scale);
    child(0, L"EDIT", std::to_wstring(scale).c_str(), WS_BORDER | WS_TABSTOP | ES_NUMBER,
      kWorkspaceScale, 691, 140, 49, 25);
    child(0, L"BUTTON", uiText(UiTextId::Save), WS_TABSTOP | BS_OWNERDRAW, kWorkspaceReset, 748, 140, 52, 25);
    const auto toggleHalf = [&](int id, const wchar_t* text, int x, int y, int w, bool checked) {
      editor->toggleValues[workspaceToggleIndex(id)] = checked;
      child(0, L"BUTTON", text, WS_TABSTOP | BS_OWNERDRAW, id, x, y, w, 36);
    };
    toggleHalf(kWorkspaceVsync, uiText(UiTextId::Vsync), 169, 177, 631, render.vsync);
    child(0, L"STATIC", uiText(UiTextId::AntiAliasingLabel), 0, kWorkspaceAntiAliasingLabel, 170, 236, 360, 26);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, kWorkspaceAntiAliasing, 584, 231, 216, 150);
    SendDlgItemMessageW(dialog, kWorkspaceAntiAliasing, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiText(UiTextId::OptionOff)));
    SendDlgItemMessageW(dialog, kWorkspaceAntiAliasing, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"2x MSAA"));
    SendDlgItemMessageW(dialog, kWorkspaceAntiAliasing, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"4x MSAA"));
    SendDlgItemMessageW(dialog, kWorkspaceAntiAliasing, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"8x MSAA"));
      {
        const double liveMs = g_settingsLiveFrameMs.load(std::memory_order_relaxed);
        wchar_t perfBuf[128]{};
        if (liveMs > 0.01) {
          std::swprintf(perfBuf, 128, L"实时性能: %.0f FPS (%.2f ms/frame)", 1000.0 / liveMs, liveMs);
        } else {
          std::swprintf(perfBuf, 128, L"实时性能: 播放 Demo 后显示 FPS / 帧耗时");
        }
        child(0, L"STATIC", perfBuf, 0, kWorkspaceLivePerf, 170, 402, 520, 24);
      }
    SendDlgItemMessageW(dialog, kWorkspaceAntiAliasing, CB_SETCURSEL, aaComboIndex(render.antiAliasingQuality), 0);
    child(0, L"STATIC", uiText(UiTextId::TextureResolutionLabel), 0, kWorkspaceTexResLabel, 170, 278, 390, 26);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, kWorkspaceTexRes, 584, 273, 216, 130);
    for (const auto label : {UiTextId::TexResLow, UiTextId::TexResMedium, UiTextId::TexResHigh})
      SendDlgItemMessageW(dialog, kWorkspaceTexRes, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiText(label)));
    SendDlgItemMessageW(dialog, kWorkspaceTexRes, CB_SETCURSEL, texResComboIndex(render.textureAtlasMax), 0);
    child(0, L"STATIC", uiText(UiTextId::TextureDetailLabel), 0, kWorkspaceTexDetailLabel, 170, 320, 360, 26);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, kWorkspaceTexDetail, 584, 315, 216, 150);
    for (const auto label : {UiTextId::TexDetailUltra, UiTextId::TexDetailHigh, UiTextId::TexDetailStandard, UiTextId::TexDetailLow})
      SendDlgItemMessageW(dialog, kWorkspaceTexDetail, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiText(label)));
    SendDlgItemMessageW(dialog, kWorkspaceTexDetail, CB_SETCURSEL, texDetailComboIndex(render.textureMipBias), 0);
    child(0, L"STATIC", uiText(UiTextId::AnisotropicLabel), 0, kWorkspaceAnisoLabel, 170, 362, 360, 26);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, kWorkspaceAniso, 584, 357, 216, 160);
    SendDlgItemMessageW(dialog, kWorkspaceAniso, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiText(UiTextId::OptionOff)));
    for (const auto* label : {L"2x", L"4x", L"8x", L"16x"})
      SendDlgItemMessageW(dialog, kWorkspaceAniso, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendDlgItemMessageW(dialog, kWorkspaceAniso, CB_SETCURSEL, anisoComboIndex(render.anisotropicLevel), 0);
    const bool povLodLocked = isSettingsPanelPovLodLocked();
    child(0, L"STATIC",
      povLodLocked
        ? uiPick(L"模型细节等级 (LOD · POV强制关闭)", L"Model Detail (LOD - Disabled in POV)", L"모델 세부 수준 (LOD · POV 강제 해제)")
        : uiPick(L"模型细节等级 (LOD)", L"Model Detail (LOD)", L"모델 세부 수준 (LOD)"),
      0, kWorkspaceModelLodLabel, 170, 402, 390, 24);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, kWorkspaceModelLod, 584, 398, 216, 150);
    for (const auto* label : {uiPick(L"极高 (LOD 0)", L"Ultra (LOD 0)", L"매우 높음 (LOD 0)"), uiPick(L"高 (LOD 1)", L"High (LOD 1)", L"높음 (LOD 1)"), uiPick(L"标准 (LOD 2)", L"Standard (LOD 2)", L"표준 (LOD 2)"), uiPick(L"流畅 (LOD 4)", L"Performance (LOD 4)", L"성능 (LOD 4)")})
      SendDlgItemMessageW(dialog, kWorkspaceModelLod, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendDlgItemMessageW(dialog, kWorkspaceModelLod, CB_SETCURSEL,
      povLodLocked ? 0 : modelLodComboIndex(render.modelLod), 0);
    if (povLodLocked) {
      EnableWindow(GetDlgItem(dialog, kWorkspaceModelLod), FALSE);
      EnableWindow(GetDlgItem(dialog, kWorkspaceModelLodLabel), FALSE);
    }
    toggleHalf(kWorkspaceSky3d, uiPick(L"3D 天空盒", L"3D Skybox", L"3D 스카이박스"), 169, 442, 306, render.worldSky3d);
    toggleHalf(kWorkspaceWater, uiPick(L"水面渲染", L"Water Surface", L"수면 렌더링"), 495, 442, 306, render.waterSurface);
    toggleHalf(kWorkspaceWorldLights, uiPick(L"地图实体光源", L"Map World Lights", L"맵 엔티티 광원"), 169, 484, 306, render.worldLights);
    toggleHalf(kWorkspaceTrajHigh, uiPick(L"高精度弹道曲线", L"High-Density Trajectories", L"고정밀 탄도 곡선"), 495, 484, 306, render.trajectoryQuality == RenderSettings::TrajectoryQuality::High);
    toggle(kWorkspaceKills, UiTextId::FilteredTimeline, 94, render.workspaceFollowOnlyKills);
    toggleHalf(kWorkspaceExtTaunts, uiPick(L"扩展嘲讽动作显示", L"Extended Taunt Animations", L"확장 도발 애니메이션"), 169, 134, 632,
      context ? context->persistent->enableExtendedTaunts : true);
    toggleHalf(kWorkspaceTauntAuto3P, uiPick(L"嘲讽时自动切换第三人称视角", L"Auto Third-Person Camera on Taunt", L"도발 시 3인칭 시점 자동 전환"), 169, 174, 632,
      context ? context->persistent->tauntAutoThirdPerson : false);
    toggleHalf(kWorkspaceDamage, uiText(UiTextId::DamageNumbers), 169, 94, 306, render.showDamageNumbers);
    toggleHalf(kWorkspaceDamageBatch, uiPick(L"伤害数字叠加（累加）", L"Accumulate Damage", L"피해량 숫자 누적"), 495, 94, 306,
      editor->stackDamageNumbers ? !(*editor->stackDamageNumbers) : false);
    toggle(kWorkspaceTrails, UiTextId::ProjectileTrails, 134, render.projectileTrajectory);
    toggle(kWorkspaceBullets, UiTextId::BulletTrails, 174, render.bulletTracer);
    const int volume = editor->ui ? static_cast<int>(editor->ui->volume() * 100.0f + 0.5f) : 100;
    child(0, L"STATIC", uiText(UiTextId::VolumeSetting), 0, kWorkspaceVolumeLabel, 170, 103, 325, 25);
    slider(kWorkspaceVolumeSlider, 95, 0, volume);
    child(WS_EX_CLIENTEDGE, L"EDIT", std::to_wstring(volume).c_str(),
      WS_TABSTOP | ES_NUMBER | ES_RIGHT, kWorkspaceVolume, 691, 98, 109, 25);
    child(0, L"STATIC", uiText(UiTextId::HitFeedbackVolume), 0, kHitFeedbackVolumeLabel, 170, 145, 325, 25);
    slider(kHitFeedbackVolumeSlider, 137, 0, static_cast<int>(hitFeedbackVolumePreference()));
    child(WS_EX_CLIENTEDGE, L"EDIT", std::to_wstring(hitFeedbackVolumePreference()).c_str(),
      WS_TABSTOP | ES_NUMBER | ES_RIGHT, kHitFeedbackVolume, 691, 140, 109, 25);
    child(0, L"STATIC",
      uiPick(L"已启用 14 项 TF2 鉴挂检测引擎：pSilent 静默自瞄、Aimbot 暴力锁头、Triggerbot 自动扳机、Bhop 连跳、Wallhack 透视预瞄、Crit-Hack 暴击操纵、FakeLag 假卡回溯、Anti-Backstab 反背刺、Spinbot 陀螺反自瞄、异常俯仰角、急速开火。\n自动标注已知外挂家族特征：LMAOBOX / Amalgam / Cathook / Rijin.", L"Active TF2 Anti-Cheat Engines (14 detectors): pSilent, AimLock, Triggerbot, Bhop/Warp, Wallhack Pre-Aim, Crit-Hack (bucket model), FakeLag/Backtrack, Anti-Backstab (180 snap-back), Spinbot/Anti-Aim, OOB Pitch, RapidFire.\nKnown cheat families tagged: LMAOBOX / Amalgam / Cathook / Rijin.", L"활성화된 14종 TF2 안티치트 탐지 엔진: pSilent, AimLock, Triggerbot, Bhop/Warp, 월핵 프리-에임, 크리티컬 핵(버킷 모델), FakeLag/백트랙, 안티-백스탭, 스핀봇/안티-에임, 피치 범위 초과, 연사(RapidFire).\n알려진 치트 계열 자동 태깅: LMAOBOX / Amalgam / Cathook / Rijin."),
      0, kWorkspaceDetection, 170, 101, 630, 74);
    toggleHalf(kWorkspaceRapidFire, uiPick(L"启用急速开火 / Doubletap 检测", L"Enable RapidFire / Doubletap Detection", L"연사 / 더블탭(RapidFire) 탐지 활성화"), 169, 186, 632,
      context ? context->persistent->detection.rapidFireEnabled : false);
    const auto path = context ? context->persistent->tfRoot.wstring() : std::wstring{};
    child(0, L"STATIC", (uiText(UiTextId::TfFolderHeading) + path + uiText(UiTextId::SettingsFileHeading) + settingsPath().wstring()).c_str(),
      0, kWorkspacePath, 170, 101, 620, 130);
    if constexpr (kDemoDiskCacheEnabled) {
      child(0, L"STATIC", uiText(UiTextId::DemoCacheFolder), 0, kDemoCacheLabel, 170, 240, 620, 24);
      child(0, L"EDIT", demoCacheDirectory().c_str(), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
        kDemoCachePath, 170, 273, 530, 28);
      child(0, L"BUTTON", uiText(UiTextId::Save), WS_TABSTOP, kDemoCacheSave, 710, 273, 80, 28);
    }
    child(0, L"STATIC", uiText(UiTextId::Action), 0, kWorkspaceShortcutLabel, 170, 96, 250, 22);
    const HWND shortcuts = child(0, L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
      kShortcutActions, 170, 120, 630, 337);
    if (shortcuts) SetWindowSubclass(shortcuts, shortcutListProc, 1, 0);
    SendDlgItemMessageW(dialog, kShortcutActions, LB_SETITEMHEIGHT, 0, px(29));
    child(0, L"STATIC", uiText(UiTextId::Shortcuts), 0, kWorkspaceChordLabel, 651, 96, 125, 22);
    child(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL,
      kShortcutChord, 455, 467, 225, 28);
    child(0, L"STATIC", L"", 0, kShortcutStatus, 16, 529, 650, 26);
    toggle(kFullscreenMinimap, UiTextId::FullscreenMinimap, 214, fullscreenMinimapPreference());
    toggle(kWorkspaceCosmetics, UiTextId::PlayerCosmetics, 254, render.cosmetics);
    toggle(kWorkspaceHalloweenCosmetics, UiTextId::HalloweenCosmetics, 294, render.halloweenCosmetics);
    toggleHalf(kWorkspaceSightLines, uiPick(L"玩家视线方向线", L"Player Sight Lines", L"플레이어 시선 방향선"), 169, 334, 306, render.playerSightLines);
    toggleHalf(kWorkspaceRagdolls, uiPick(L"死亡布娃娃物理", L"Death Ragdolls", L"사망 래그돌 물리"), 495, 334, 306, render.ragdolls);
    toggleHalf(kWorkspaceExplosions, uiPick(L"爆炸小球效果（红/蓝）", L"Explosion Spheres (RED/BLU)", L"폭발 구체 효과 (RED/BLU)"), 169, 374, 306, render.explosionEffects);
    toggleHalf(kWorkspaceStickyRadius, uiPick(L"粘弹爆炸范围（红/蓝透明球）", L"Sticky Blast Radius", L"점착 폭탄 폭발 범위"), 495, 374, 306, render.stickyBlastRadius);
    child(0, L"STATIC", uiText(UiTextId::LanguageLabel), 0, kWorkspaceLanguageLabel, 170, 424, 360, 28);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, kWorkspaceLanguage, 584, 418, 216, 116);
    SendDlgItemMessageW(dialog, kWorkspaceLanguage, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiText(UiTextId::LanguageChinese)));
    SendDlgItemMessageW(dialog, kWorkspaceLanguage, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"English"));
    SendDlgItemMessageW(dialog, kWorkspaceLanguage, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"한국어"));
    SendDlgItemMessageW(dialog, kWorkspaceLanguage, CB_SETCURSEL, static_cast<WPARAM>(uiLanguage()), 0);
    child(0, L"BUTTON", uiText(UiTextId::Save), WS_TABSTOP | BS_OWNERDRAW, kShortcutApply, 700, 467, 100, 28);
    populateShortcuts(0);
    SendDlgItemMessageW(dialog, kShortcutChord, EM_SETLIMITTEXT, 40, 0);
    refresh();
    showPage();
    return 0;
  }
  case WM_PAINT: {
    PAINTSTRUCT paint{};
    const HDC dc = BeginPaint(dialog, &paint);
    RECT client{};
    GetClientRect(dialog, &client);
    const LONG footerTop = client.bottom - px(40);
    paintSettingsRect(dc, client, settingsBackground());
    paintSettingsRect(dc, RECT{0, 0, client.right, px(46)}, settingsSidebar());
    paintSettingsRect(dc, RECT{0, px(46), px(152), footerTop}, settingsSidebar());
    paintSettingsRect(dc, RECT{0, footerTop, client.right, client.bottom}, settingsSidebar());
    paintSettingsRect(dc, RECT{0, px(46), client.right, px(47)}, settingsLine());
    paintSettingsRect(dc, RECT{px(152), px(46), px(153), footerTop}, settingsLine());
    paintSettingsRect(dc, RECT{0, footerTop, client.right, footerTop + px(1)}, settingsLine());
    paintRoundedRect(dc, RECT{px(162), px(54), client.right - px(12), footerTop - px(10)}, px(14), settingsPanel(), settingsLine());
    paintSettingsRect(dc, RECT{px(172), px(86), client.right - px(22), px(87)}, settingsLine());
    paintSettingsRect(dc, RECT{px(172), px(85), px(224), px(87)}, settingsAccent());
    EndPaint(dialog, &paint);
    return 0;
  }
  case WM_CTLCOLORSTATIC:
  case WM_CTLCOLORBTN:
  case WM_CTLCOLOREDIT:
  case WM_CTLCOLORLISTBOX: {
    const auto dc = reinterpret_cast<HDC>(wp);
    static UiTheme cachedTheme = static_cast<UiTheme>(-1);
    static HBRUSH background = nullptr;
    static HBRUSH panel = nullptr;
    static HBRUSH sidebar = nullptr;
    const UiTheme curTheme = uiTheme();
    if (cachedTheme != curTheme || !background) {
      if (background) DeleteObject(background);
      if (panel) DeleteObject(panel);
      if (sidebar) DeleteObject(sidebar);
      background = CreateSolidBrush(settingsBackground());
      panel = CreateSolidBrush(settingsPanel());
      sidebar = CreateSolidBrush(settingsSidebar());
      cachedTheme = curTheme;
    }
    const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
    const bool sidebarText = id == kWorkspaceHeading || id == kShortcutStatus;
    const bool editBox = (message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX);
    SetTextColor(dc, id == kWorkspaceShortcutLabel || id == kWorkspaceChordLabel ? settingsMuted()
      : id == kWorkspaceSection ? settingsAccent() : settingsText());
    SetBkColor(dc, sidebarText ? settingsSidebar() : editBox ? settingsBackground() : settingsPanel());
    if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN) SetBkMode(dc, TRANSPARENT);
    return reinterpret_cast<LRESULT>(sidebarText ? sidebar : editBox ? background : panel);
  }
  case WM_NOTIFY: {
    const auto* hdr = reinterpret_cast<const NMHDR*>(lp);
    const auto id = hdr->idFrom;
    if (hdr->code != NM_CUSTOMDRAW || (id != kWorkspaceScaleSlider
        && id != kWorkspaceVolumeSlider && id != kHitFeedbackVolumeSlider)) break;
    const auto* draw = reinterpret_cast<const NMCUSTOMDRAW*>(lp);
    if (draw->dwDrawStage != CDDS_PREPAINT) break;
    RECT bounds{};
    GetClientRect(hdr->hwndFrom, &bounds);
    const int w = bounds.right - bounds.left;
    const int h = bounds.bottom - bounds.top;
    if (w <= 0 || h <= 0) return CDRF_SKIPDEFAULT;
    // Derive thumb position from TBM_GETPOS and double-buffer the draw so
    // dragging never flickers or leaves a detached thumb tick artifact.
    const int minPos = static_cast<int>(SendMessageW(hdr->hwndFrom, TBM_GETRANGEMIN, 0, 0));
    const int maxPos = static_cast<int>(SendMessageW(hdr->hwndFrom, TBM_GETRANGEMAX, 0, 0));
    const int curPos = static_cast<int>(SendMessageW(hdr->hwndFrom, TBM_GETPOS, 0, 0));
    const LONG mid = h / 2;
    const LONG trackL = px(8);
    const LONG trackR = w - px(8);
    const double frac = (maxPos > minPos)
      ? std::clamp(static_cast<double>(curPos - minPos) / static_cast<double>(maxPos - minPos), 0.0, 1.0)
      : 0.0;
    const LONG position = trackL + static_cast<LONG>(std::lround(frac * static_cast<double>(trackR - trackL)));
    HDC memDc = CreateCompatibleDC(draw->hdc);
    HBITMAP memBmp = memDc ? CreateCompatibleBitmap(draw->hdc, w, h) : nullptr;
    HGDIOBJ oldBmp = (memDc && memBmp) ? SelectObject(memDc, memBmp) : nullptr;
    HDC target = oldBmp ? memDc : draw->hdc;
    RECT local{0, 0, w, h};
    paintSettingsRect(target, local, settingsPanel());
    paintRoundedRect(target, RECT{trackL, mid - px(3), trackR, mid + px(3)}, px(6), settingsLine(), settingsLine());
    if (position > trackL + px(2)) {
      paintRoundedRect(target, RECT{trackL, mid - px(3), position, mid + px(3)}, px(6), settingsAccent(), settingsAccent());
    }
    paintRoundedRect(target, RECT{position - px(7), mid - px(7), position + px(7), mid + px(7)}, px(14), settingsText(), settingsAccent());
    if (oldBmp) {
      BitBlt(draw->hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
      SelectObject(memDc, oldBmp);
    }
    if (memBmp) DeleteObject(memBmp);
    if (memDc) DeleteDC(memDc);
    return CDRF_SKIPDEFAULT;
  }
  case WM_HSCROLL: {
    if (!lp) break;
    const auto slider = reinterpret_cast<HWND>(lp);
    const int sliderId = GetDlgCtrlID(slider);
    const int editId = sliderId == kWorkspaceScaleSlider ? kWorkspaceScale
      : sliderId == kWorkspaceVolumeSlider ? kWorkspaceVolume
      : sliderId == kHitFeedbackVolumeSlider ? kHitFeedbackVolume : 0;
    if (!editId) break;
    const UINT value = static_cast<UINT>(SendMessageW(slider, TBM_GETPOS, 0, 0));
    const WORD code = LOWORD(wp);
    const bool persist = code != TB_THUMBTRACK;
    SetDlgItemInt(dialog, editId, value, FALSE);
    InvalidateRect(slider, nullptr, FALSE);
    if (sliderId == kWorkspaceVolumeSlider) {
      applyMasterVolume(value, persist, false);
    } else if (sliderId == kHitFeedbackVolumeSlider) {
      applyHitFeedbackVolume(value, persist, false);
    } else if (code == TB_ENDTRACK || code == TB_THUMBPOSITION) {
      SendMessageW(dialog, WM_COMMAND, MAKEWPARAM(kWorkspaceReset, BN_CLICKED), 0);
    }
    return 0;
  }
  case WM_DRAWITEM: {
    const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
    if (item.CtlID == kShortcutActions && item.itemID < editor->actions.size()) {
      const auto& action = editor->actions[item.itemID];
      const auto formatted = formatChord(action.table->actionKey(action.id));
      const std::wstring chord(formatted.begin(), formatted.end());
      const bool selected = (item.itemState & ODS_SELECTED) != 0;
      RECT row = item.rcItem;
      paintSettingsRect(item.hDC, row, selected ? settingsHighlight() : settingsBackground());
      paintSettingsRect(item.hDC, RECT{row.left, row.bottom - px(1), row.right, row.bottom}, settingsLine());
      RECT key{row.right - px(151), row.top + px(3), row.right - px(8), row.bottom - px(3)};
      paintRoundedRect(item.hDC, key, px(8), settingsPanel(), selected ? settingsAccent() : settingsLine());
      row.left += px(8);
      row.right = key.left - px(8);
      SetBkMode(item.hDC, TRANSPARENT);
      SetTextColor(item.hDC, settingsText());
      DrawTextW(item.hDC, action.label.c_str(), -1, &row,
        DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
      SetTextColor(item.hDC, chord.empty() ? settingsMuted() : settingsText());
      DrawTextW(item.hDC, chord.empty() ? L"—" : chord.c_str(), -1, &key,
        DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
      return TRUE;
    }
    if (item.CtlType != ODT_BUTTON) break;
    const int id = static_cast<int>(item.CtlID);
    const auto toggleIndex = workspaceToggleIndex(id);
    const bool toggle = toggleIndex < kWorkspaceToggles.size();
    const bool pageButton = item.CtlID >= kWorkspacePage && item.CtlID < kWorkspacePage + std::size(kPageNames);
    const bool active = pageButton && static_cast<int>(item.CtlID) == kWorkspacePage + editor->page;
    const COLORREF bg = (item.itemState & ODS_SELECTED) ? settingsHighlight()
      : active ? settingsPanel()
      : pageButton ? settingsSidebar()
      : toggle ? settingsPanel()
      : settingsHighlight();
    if (!pageButton && !toggle) {
      paintSettingsRect(item.hDC, item.rcItem, settingsPanel());
      paintRoundedRect(item.hDC, item.rcItem, px(10), (item.itemState & ODS_SELECTED) ? settingsAccent() : settingsHighlight(), settingsLine());
    } else {
      paintSettingsRect(item.hDC, item.rcItem, bg);
    }
    if (active) {
      RECT accent = item.rcItem;
      accent.left += px(4);
      accent.right = accent.left + px(3);
      accent.top += px(7);
      accent.bottom -= px(7);
      paintRoundedRect(item.hDC, accent, px(4), settingsAccent(), settingsAccent());
    }
    if (toggle) {
      const auto& bounds = item.rcItem;
      const bool checked = editor->toggleValues[toggleIndex];
      paintSettingsRect(item.hDC, RECT{bounds.left + px(4), bounds.bottom - px(1), bounds.right - px(4), bounds.bottom}, settingsLine());
      const LONG midY = (bounds.top + bounds.bottom) / 2;
      RECT track{bounds.right - px(46), midY - px(11), bounds.right - px(4), midY + px(11)};
      paintToggleSwitch(item.hDC, track, checked);
    }
    wchar_t text[128]{};
    GetWindowTextW(item.hwndItem, text, static_cast<int>(std::size(text)));
    RECT label = item.rcItem;
    if (pageButton) label.left += px(18);
    if (toggle) { label.left += px(4); label.right -= px(56); }
    SetBkMode(item.hDC, TRANSPARENT);
    const bool btnSelected = !pageButton && !toggle && (item.itemState & ODS_SELECTED);
    SetTextColor(item.hDC, active ? settingsAccent() : pageButton ? settingsMuted() : btnSelected ? settingsAccentText() : settingsText());
    DrawTextW(item.hDC, text, -1, &label, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS
      | (pageButton || toggle ? DT_LEFT : DT_CENTER));
    return TRUE;
  }
  case WM_COMMAND:
    if (LOWORD(wp) == kDemoCacheSave && HIWORD(wp) == BN_CLICKED) {
      if constexpr (!kDemoDiskCacheEnabled) return 0;
      const HWND edit = GetDlgItem(dialog, kDemoCachePath);
      const int length = GetWindowTextLengthW(edit);
      std::wstring path(static_cast<std::size_t>(length) + 1, L'\0');
      GetWindowTextW(edit, path.data(), length + 1);
      path.resize(static_cast<std::size_t>(length));
      const bool saved = setDemoCacheDirectory(path);
      if (saved) SetWindowTextW(edit, demoCacheDirectory().c_str());
      SetDlgItemTextW(dialog, kShortcutStatus,
        uiText(saved ? UiTextId::SettingsSaved : UiTextId::SettingsSaveFailed));
      return 0;
    }
    if (LOWORD(wp) == kWorkspaceLanguage && HIWORD(wp) == CBN_SELCHANGE) {
      const int sel = static_cast<int>(SendDlgItemMessageW(dialog, kWorkspaceLanguage, CB_GETCURSEL, 0, 0));
      if (sel < 0 || sel >= static_cast<int>(UiLanguage::Count)) return 0;
      const UiLanguage nextLang = static_cast<UiLanguage>(sel);
      if (nextLang == uiLanguage()) return 0;
      if (!saveUiLanguage(nextLang)) {
        SendDlgItemMessageW(dialog, kWorkspaceLanguage, CB_SETCURSEL, static_cast<WPARAM>(uiLanguage()), 0);
        SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::LanguageSaveFailed));
        return 0;
      }
      const std::pair<int, UiTextId> captions[] = {
        {kWorkspaceHeading, UiTextId::ToolSettings}, {kWorkspaceQualityLabel, UiTextId::Quality},
        {kWorkspaceScaleLabel, UiTextId::RenderScale}, {kWorkspaceReset, UiTextId::Save},
        {kWorkspaceVsync, UiTextId::Vsync}, {kWorkspaceKills, UiTextId::FilteredTimeline},
        {kWorkspaceDamage, UiTextId::DamageNumbers}, {kWorkspaceTrails, UiTextId::ProjectileTrails},
        {kWorkspaceBullets, UiTextId::BulletTrails}, {kWorkspaceVolumeLabel, UiTextId::VolumeSetting},
        {kHitFeedbackVolumeLabel, UiTextId::HitFeedbackVolume},
        {kWorkspaceDetection, UiTextId::DetectionHelp}, {kWorkspaceShortcutLabel, UiTextId::Action},
        {kWorkspaceChordLabel, UiTextId::Shortcuts}, {kFullscreenMinimap, UiTextId::FullscreenMinimap},
        {kWorkspaceCosmetics, UiTextId::PlayerCosmetics},
        {kWorkspaceHalloweenCosmetics, UiTextId::HalloweenCosmetics},
        {kShortcutApply, UiTextId::Save}, {kWorkspaceLanguageLabel, UiTextId::LanguageLabel},
        {kDemoCacheLabel, UiTextId::DemoCacheFolder}, {kDemoCacheSave, UiTextId::Save},
        {kWorkspaceAntiAliasingLabel, UiTextId::AntiAliasingLabel},
        {kWorkspaceTexResLabel, UiTextId::TextureResolutionLabel},
        {kWorkspaceTexDetailLabel, UiTextId::TextureDetailLabel},
        {kWorkspaceAnisoLabel, UiTextId::AnisotropicLabel},
      };
      for (const auto& [id, label] : captions) SetDlgItemTextW(dialog, id, uiText(label));
      for (int i = 0; i < static_cast<int>(std::size(kPageNames)); ++i)
        SetDlgItemTextW(dialog, kWorkspacePage + i, uiText(kPageNames[i]));
      SetWindowTextW(dialog, uiText(UiTextId::ToolSettings));
      SendDlgItemMessageW(dialog, kWorkspaceSearch, EM_SETCUEBANNER, TRUE,
        reinterpret_cast<LPARAM>(uiText(UiTextId::SearchSettings)));
      const auto* context = boundSettingsPanelContext();
      const auto path = context ? context->persistent->tfRoot.wstring() : std::wstring{};
      SetDlgItemTextW(dialog, kWorkspacePath, (uiText(UiTextId::TfFolderHeading) + path
        + uiText(UiTextId::SettingsFileHeading) + settingsPath().wstring()).c_str());
      const LRESULT quality = SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_GETCURSEL, 0, 0);
      SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_RESETCONTENT, 0, 0);
      for (const auto label : {UiTextId::DefaultQuality, UiTextId::LowQuality})
        SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(uiText(label)));
      SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_SETCURSEL, quality, 0);
      const auto repopulateCombo = [&](int ctlId, std::initializer_list<const wchar_t*> items) {
        const LRESULT sel = SendDlgItemMessageW(dialog, ctlId, CB_GETCURSEL, 0, 0);
        SendDlgItemMessageW(dialog, ctlId, CB_RESETCONTENT, 0, 0);
        for (const auto* s : items) SendDlgItemMessageW(dialog, ctlId, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        SendDlgItemMessageW(dialog, ctlId, CB_SETCURSEL, sel, 0);
      };
      repopulateCombo(kWorkspaceAntiAliasing, {uiText(UiTextId::OptionOff), L"2x MSAA", L"4x MSAA", L"8x MSAA"});
      repopulateCombo(kWorkspaceTexRes, {uiText(UiTextId::TexResLow), uiText(UiTextId::TexResMedium), uiText(UiTextId::TexResHigh)});
      repopulateCombo(kWorkspaceTexDetail, {uiText(UiTextId::TexDetailUltra), uiText(UiTextId::TexDetailHigh), uiText(UiTextId::TexDetailStandard), uiText(UiTextId::TexDetailLow)});
      repopulateCombo(kWorkspaceAniso, {uiText(UiTextId::OptionOff), L"2x", L"4x", L"8x", L"16x"});
      const LRESULT action = SendDlgItemMessageW(dialog, kShortcutActions, LB_GETCURSEL, 0, 0);
      for (auto& item : editor->actions) {
        item.label = shortcutLabel(item.id);
      }
      populateShortcuts(action);
      showPage();
      SetDlgItemTextW(dialog, kShortcutStatus, L"");
      RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
      RedrawWindow(GetWindow(dialog, GW_OWNER), nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
      return 0;
    }
    if (LOWORD(wp) >= kWorkspacePage && LOWORD(wp) < kWorkspacePage + std::size(kPageNames)) {
      editor->page = LOWORD(wp) - kWorkspacePage;
      showPage();
      return 0;
    }
    if (LOWORD(wp) == kWorkspaceSearch && HIWORD(wp) == EN_CHANGE) {
      wchar_t query[80]{};
      GetDlgItemTextW(dialog, kWorkspaceSearch, query, static_cast<int>(std::size(query)));
      if (query[0] == 0) return 0;
      const wchar_t* terms[] = {uiText(UiTextId::GraphicsSearch), uiText(UiTextId::PlaybackSearch),
        uiText(UiTextId::DisplaySearch), uiText(UiTextId::SoundSearch), uiText(UiTextId::ShortcutsSearch),
        uiText(UiTextId::DetectionSearch), uiText(UiTextId::PathsSearch)};
      for (int i = 0; i < static_cast<int>(std::size(terms)); ++i) {
        if (std::wcsstr(terms[i], query)) { editor->page = i; showPage(); break; }
      }
      return 0;
    }
    if (LOWORD(wp) == kHitFeedbackVolume && HIWORD(wp) == EN_KILLFOCUS) {
      BOOL valid = FALSE;
      const UINT percent = GetDlgItemInt(dialog, kHitFeedbackVolume, &valid, FALSE);
      applyHitFeedbackVolume(valid ? percent : hitFeedbackVolumePreference(), valid != FALSE, true);
      return 0;
    }
    if (LOWORD(wp) == kWorkspaceVolume && HIWORD(wp) == EN_KILLFOCUS && editor->ui) {
      BOOL valid = FALSE;
      const UINT volume = GetDlgItemInt(dialog, kWorkspaceVolume, &valid, FALSE);
      const UINT fallback = static_cast<UINT>(editor->ui->volume() * 100.0f + 0.5f);
      applyMasterVolume(valid ? volume : fallback, valid != FALSE, true);
      return 0;
    }
    if (const int id = LOWORD(wp);
        ((id == kWorkspaceQuality || id == kWorkspaceAntiAliasing || id == kWorkspaceTexRes
          || id == kWorkspaceTexDetail || id == kWorkspaceAniso || id == kWorkspaceModelLod
) && HIWORD(wp) == CBN_SELCHANGE)
        || (id == kWorkspaceReset && HIWORD(wp) == BN_CLICKED)
        || ((id == kWorkspaceVsync || id == kWorkspaceKills || id == kWorkspaceDamage
          || id == kWorkspaceTrails || id == kWorkspaceBullets || id == kWorkspaceCosmetics
        || id == kWorkspaceHalloweenCosmetics
          || id == kWorkspaceSky3d || id == kWorkspaceWater || id == kWorkspaceWorldLights
          || id == kWorkspaceTrajHigh || id == kWorkspaceRapidFire
          || id == kWorkspaceSightLines || id == kWorkspaceRagdolls
          || id == kWorkspaceExplosions || id == kWorkspaceStickyRadius
          || id == kWorkspaceExtTaunts || id == kWorkspaceTauntAuto3P) && HIWORD(wp) == BN_CLICKED)) {
      if (auto* context = boundSettingsPanelContext()) {
        auto updated = *context->persistent;
        auto render = editor->renderer ? editor->renderer->settings() : updated.render;
        const auto toggleIndex = workspaceToggleIndex(id);
        const bool checked = toggleIndex < kWorkspaceToggles.size() && !editor->toggleValues[toggleIndex];
        if (id == kWorkspaceQuality) {
          const LRESULT sel = SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0);
          if (sel == 1) {
            render.preset = QualityPreset::Standard;
            render.renderScale = 1.0f;
            render.textureAtlasMax = 1024;
            render.textureMipBias = 0;
            render.anisotropicLevel = 8;
            render.modelLod = 0;
          } else if (sel == 2) {
            render.preset = QualityPreset::LowMemory;
            render.renderScale = 0.75f;
            render.textureAtlasMax = 128;
            render.textureMipBias = 3;
            render.anisotropicLevel = 1;
            render.modelLod = 4;
          } else {
            render.preset = QualityPreset::Performance;
            render.renderScale = 1.0f;
            render.textureAtlasMax = 512;
            render.textureMipBias = 2;
            render.anisotropicLevel = 4;
            render.modelLod = 2;
          }
          updated.textureMipBiasGiven = true;
          updated.textureAtlasMaxGiven = true;
          updated.anisotropicLevelGiven = true;
          updated.modelLodGiven = true;
          SetDlgItemInt(dialog, kWorkspaceScale, static_cast<UINT>(render.renderScale * 100.0f + 0.5f), FALSE);
        }
        if (id == kWorkspaceReset) {
          BOOL valid = FALSE;
          const UINT scale = GetDlgItemInt(dialog, kWorkspaceScale, &valid, FALSE);
          if (valid) render.renderScale = std::clamp(scale, 50u, 125u) / 100.0f;
          SetDlgItemInt(dialog, kWorkspaceScale, static_cast<UINT>(render.renderScale * 100.0f + 0.5f), FALSE);
        }
        if (id == kWorkspaceModelLod && !isSettingsPanelPovLodLocked()) {
          render.modelLod = modelLodFromComboIndex(SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0));
          updated.modelLodGiven = true;
        }
        if (id == kWorkspaceSky3d) { render.worldSky3d = checked; updated.worldSky3dGiven = true; }
        if (id == kWorkspaceWater) { render.waterSurface = checked; updated.waterSurfaceGiven = true; }
        if (id == kWorkspaceWorldLights) { render.worldLights = checked; updated.worldLightsGiven = true; }
        if (id == kWorkspaceTrajHigh) { render.trajectoryQuality = checked ? RenderSettings::TrajectoryQuality::High : RenderSettings::TrajectoryQuality::Low; }
        if (id == kWorkspaceRapidFire) { updated.detection.rapidFireEnabled = checked; updated.rapidFireEnabledGiven = true; }
        if (id == kWorkspaceAntiAliasing) {
          render.antiAliasingQuality = aaFromComboIndex(SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0));
          updated.antiAliasingQualityGiven = true;
        }
        if (id == kWorkspaceTexRes) {
          render.textureAtlasMax = texResFromComboIndex(SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0));
          updated.textureAtlasMaxGiven = true;
        }
        if (id == kWorkspaceTexDetail) {
          render.textureMipBias = texDetailFromComboIndex(SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0));
          updated.textureMipBiasGiven = true;
        }
        if (id == kWorkspaceAniso) {
          render.anisotropicLevel = anisoFromComboIndex(SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0));
          updated.anisotropicLevelGiven = true;
        }
        if (id == kWorkspaceVsync) render.vsync = checked;
        if (id == kWorkspaceKills) render.workspaceFollowOnlyKills = checked;
        if (id == kWorkspaceDamage) render.showDamageNumbers = checked;
        if (id == kWorkspaceDamageBatch && editor->stackDamageNumbers) *editor->stackDamageNumbers = !checked;
        if (id == kWorkspaceTrails) render.projectileTrajectory = checked;
        if (id == kWorkspaceBullets) {
          render.bulletTracer = checked;
          updated.features.bulletTracer = checked;
          updated.bulletTracerGiven = true;
        }
        if (id == kWorkspaceCosmetics) {
          render.cosmetics = checked;
          updated.features.cosmetics = checked;
          updated.cosmeticsGiven = true;
        }
        if (id == kWorkspaceHalloweenCosmetics) {
          render.halloweenCosmetics = checked;
          updated.features.halloweenCosmetics = checked;
          updated.halloweenCosmeticsGiven = true;
        }
        if (id == kWorkspaceSightLines) {
          render.playerSightLines = checked;
          updated.playerSightLinesGiven = true;
        }
        if (id == kWorkspaceRagdolls) {
          render.ragdolls = checked;
          updated.ragdollsGiven = true;
        }
        if (id == kWorkspaceExplosions) {
          render.explosionEffects = checked;
          updated.explosionEffectsGiven = true;
        }
        if (id == kWorkspaceStickyRadius) {
          render.stickyBlastRadius = checked;
          updated.stickyBlastRadiusGiven = true;
        }
        if (id == kWorkspaceExtTaunts) {
          updated.enableExtendedTaunts = checked;
          updated.enableExtendedTauntsGiven = true;
          if (context->bindings.enableExtendedTaunts) *context->bindings.enableExtendedTaunts = checked;
        }
        if (id == kWorkspaceTauntAuto3P) {
          updated.tauntAutoThirdPerson = checked;
          updated.tauntAutoThirdPersonGiven = true;
          if (context->bindings.tauntAutoThirdPerson) *context->bindings.tauntAutoThirdPerson = checked;
        }
        updated.render = render;
        if (saveSettings(updated)) {
          *context->persistent = std::move(updated);
          if (editor->renderer) editor->renderer->setSettings(render);
        if (toggleIndex < kWorkspaceToggles.size()) {
          editor->toggleValues[toggleIndex] = checked;
          InvalidateRect(GetDlgItem(dialog, id), nullptr, FALSE);
        }
          if (id == kWorkspaceBullets && context->bindings.bulletTracer) *context->bindings.bulletTracer = checked;
          if (id == kWorkspaceCosmetics) {
            if (context->bindings.cosmetics) *context->bindings.cosmetics = checked;
            if (context->bindings.onCosmeticsChanged) context->bindings.onCosmeticsChanged(checked);
          }
          if (id == kWorkspaceHalloweenCosmetics && context->bindings.halloweenCosmetics) {
            *context->bindings.halloweenCosmetics = checked;
          }
          SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::SettingsSaved));
        } else {
          SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::SettingsSaveFailed));
        }
      const auto savedScale = static_cast<UINT>(context->persistent->render.renderScale * 100.0f + 0.5f);
      if (id == kWorkspaceQuality || id == kWorkspaceReset) {
        SetDlgItemInt(dialog, kWorkspaceScale, savedScale, FALSE);
        SendDlgItemMessageW(dialog, kWorkspaceScaleSlider, TBM_SETPOS, TRUE, savedScale);
        SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_SETCURSEL,
          qualityPresetComboIndex(context->persistent->render.preset), 0);
        SendDlgItemMessageW(dialog, kWorkspaceModelLod, CB_SETCURSEL,
          isSettingsPanelPovLodLocked() ? 0 : modelLodComboIndex(context->persistent->render.modelLod), 0);
        SendDlgItemMessageW(dialog, kWorkspaceAntiAliasing, CB_SETCURSEL,
          aaComboIndex(context->persistent->render.antiAliasingQuality), 0);
        SendDlgItemMessageW(dialog, kWorkspaceTexRes, CB_SETCURSEL,
          texResComboIndex(context->persistent->render.textureAtlasMax), 0);
        SendDlgItemMessageW(dialog, kWorkspaceTexDetail, CB_SETCURSEL,
          texDetailComboIndex(context->persistent->render.textureMipBias), 0);
        SendDlgItemMessageW(dialog, kWorkspaceAniso, CB_SETCURSEL,
          anisoComboIndex(context->persistent->render.anisotropicLevel), 0);
      }
      }
      return 0;
    }
    if (LOWORD(wp) == IDCANCEL) { SendMessageW(dialog, WM_CLOSE, 0, 0); return 0; }
    if (LOWORD(wp) == kFullscreenMinimap && HIWORD(wp) == BN_CLICKED) {
      const auto toggleIndex = workspaceToggleIndex(kFullscreenMinimap);
      const bool enabled = !editor->toggleValues[toggleIndex];
      const auto path = settingsPath();
      if (WritePrivateProfileStringW(L"display", L"fullscreenMinimap", enabled ? L"1" : L"0",
          path.c_str())) {
        fullscreenMinimapPreference() = enabled;
        editor->toggleValues[toggleIndex] = enabled;
        InvalidateRect(GetDlgItem(dialog, kFullscreenMinimap), nullptr, FALSE);
      } else {
        SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::MinimapSaveFailed));
      }
      return 0;
    }
    if (LOWORD(wp) == kShortcutActions && (HIWORD(wp) == LBN_SELCHANGE || HIWORD(wp) == LBN_DBLCLK)) {
      refresh();
      if (HIWORD(wp) == LBN_DBLCLK) SetFocus(GetDlgItem(dialog, kShortcutChord));
      return 0;
    }
    if (LOWORD(wp) == kShortcutApply) {
      const LRESULT index = SendDlgItemMessageW(dialog, kShortcutActions, LB_GETCURSEL, 0, 0);
      if (index < 0 || static_cast<std::size_t>(index) >= editor->actions.size()) return 0;
      const auto& action = editor->actions[static_cast<std::size_t>(index)];
      wchar_t input[41]{};
      GetDlgItemTextW(dialog, kShortcutChord, input, 41);
      std::string value;
      bool ascii = true;
      for (const wchar_t c : std::wstring(input)) {
        if (c > 127) ascii = false;
        value.push_back(static_cast<char>(c));
      }
      const auto chord = parseChord(value);
      if (!ascii || (!value.empty() && !chord.bound())) {
        SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::ShortcutUnknown));
        return 0;
      }
      const bool unchanged = action.table->actionKey(action.id) == chord;
      if (chord.bound() && !unchanged) {
        const bool hardReserved = chord.vk == VK_ESCAPE || chord.vk == VK_F11
          || chord.vk == VK_F12 || (chord.alt && chord.vk == VK_RETURN)
          || (chord.ctrl && !chord.alt && !chord.shift
            && (chord.vk == VK_OEM_COMMA || chord.vk == 'O'));
        if (hardReserved) {
          SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::ShortcutReserved));
          return 0;
        }
        for (const auto& other : editor->actions) {
          if (&other != &action && other.table->actionKey(other.id) == chord) {
            SetDlgItemTextW(dialog, kShortcutStatus, (uiText(UiTextId::ShortcutUsedBy) + other.label).c_str());
            return 0;
          }
        }
      }
      auto updated = *action.table;
      if (!unchanged && !updated.set(action.id, chord)) {
        SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::ShortcutOccupied));
        return 0;
      }
      if (!updated.saveToSettings(settingsPath())) {
        SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::ShortcutSaveFailed));
        return 0;
      }
      *action.table = std::move(updated);
      populateShortcuts(index);
      refresh();
      SetDlgItemTextW(dialog, kShortcutStatus, uiText(UiTextId::ShortcutSaved));
      return 0;
    }
    break;
  case WM_DESTROY:
    if (editor->font) DeleteObject(editor->font);
    editor->font = nullptr;
    return 0;
  case WM_CLOSE:
    commitPendingAudioEdits();
    DestroyWindow(dialog);
    return 0;
  default:
    break;
  }
  return DefWindowProcW(dialog, message, wp, lp);
}
} // namespace

bool fullscreenMinimapEnabled() { return fullscreenMinimapPreference(); }
void setSettingsLiveFrameMs(double ms) { g_settingsLiveFrameMs.store(ms, std::memory_order_relaxed); }
std::atomic<bool> g_settingsPovLodLocked{false};
void setSettingsPanelPovLodLocked(bool locked) { g_settingsPovLodLocked.store(locked, std::memory_order_relaxed); }
bool isSettingsPanelPovLodLocked() { return g_settingsPovLodLocked.load(std::memory_order_relaxed); }
unsigned hitFeedbackVolume() { return hitFeedbackVolumePreference(); }

bool openShortcutSettings(HWND owner, KeyBindTable& display, KeyBindTable& camera,
                          Renderer* renderer, NativeUiController* ui,
                          bool* stackDamageNumbers) {
  ShortcutEditor editor;
  editor.renderer = renderer;
  editor.ui = ui;
  editor.stackDamageNumbers = stackDamageNumbers;
  for (const auto& action : display.actions()) {
    if (!camera.registered(action)) editor.actions.push_back({&display, action, shortcutLabel(action)});
  }
  for (const auto& action : camera.actions()) {
    editor.actions.push_back({&camera, action, shortcutLabel(action)});
  }
  const HINSTANCE instance = GetModuleHandleW(nullptr);
  constexpr wchar_t className[] = L"TF2DemoShortcutSettings";
  WNDCLASSW type{};
  type.lpfnWndProc = shortcutEditorProc;
  type.hInstance = instance;
  type.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
  type.lpszClassName = className;
  if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
  const UINT dpi = owner ? GetDpiForWindow(owner) : 96u;
  constexpr DWORD style = WS_CAPTION | WS_SYSMENU;
  RECT bounds{0, 0, MulDiv(826, dpi, 96), MulDiv(610, dpi, 96)};
  AdjustWindowRectExForDpi(&bounds, style, FALSE, WS_EX_DLGMODALFRAME, dpi);
  RECT parent{};
  GetWindowRect(owner, &parent);
  const int width = bounds.right - bounds.left;
  const int height = bounds.bottom - bounds.top;
  const HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME, className, uiText(UiTextId::ToolSettings), style,
    parent.left + (parent.right - parent.left - width) / 2,
    parent.top + (parent.bottom - parent.top - height) / 2, width, height,
    owner, nullptr, instance, &editor);
  if (!dialog) return false;
  applyWindowThemeChrome(dialog, uiTheme());
  const bool ownerEnabled = owner && IsWindowEnabled(owner);
  if (ownerEnabled) EnableWindow(owner, FALSE);
  ShowWindow(dialog, SW_SHOW);
  SetFocus(GetDlgItem(dialog, kWorkspacePage));
  MSG msg{};
  while (IsWindow(dialog)) {
    const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
    if (got <= 0) {
      DestroyWindow(dialog);
      if (got == 0) PostQuitMessage(static_cast<int>(msg.wParam));
      break;
    }
    if (msg.hwnd == dialog || IsChild(dialog, msg.hwnd)) {
      if (msg.hwnd == GetDlgItem(dialog, kShortcutChord)
          && (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN)) {
        const auto vk = static_cast<unsigned>(msg.wParam);
        if (vk == VK_ESCAPE) {
          SendMessageW(dialog, WM_COMMAND, MAKEWPARAM(kShortcutActions, LBN_SELCHANGE), 0);
          SetFocus(GetDlgItem(dialog, kShortcutActions));
          continue;
        }
        if (vk == VK_BACK) {
          SetDlgItemTextW(dialog, kShortcutChord, L"");
          SendMessageW(dialog, WM_COMMAND, kShortcutApply, 0);
          continue;
        }
        if (vk != VK_SHIFT && vk != VK_CONTROL && vk != VK_MENU && vk != VK_TAB
            && vk != VK_RETURN) {
          const KeyChord chord{vk, (GetKeyState(VK_CONTROL) & 0x8000) != 0,
            (GetKeyState(VK_MENU) & 0x8000) != 0, (GetKeyState(VK_SHIFT) & 0x8000) != 0};
          const auto value = formatChord(chord);
          if (!value.empty() && parseChord(value) == chord) {
            SetDlgItemTextW(dialog, kShortcutChord, std::wstring(value.begin(), value.end()).c_str());
            SendMessageW(dialog, WM_COMMAND, kShortcutApply, 0);
          }
          continue;
        }
      }
      if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
        SendMessageW(dialog, WM_CLOSE, 0, 0);
        continue;
      }
      if (IsDialogMessageW(dialog, &msg)) continue;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (ownerEnabled && IsWindow(owner)) {
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
  }
  return true;
}

bool isSettingsPanelOpenHotkey(WPARAM wParam, LPARAM lParam) {
  if ((lParam & (1u << 30)) != 0u) return false;
  if (wParam != VK_OEM_COMMA) return false;
  const bool control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
  const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  return control && !alt && !shift;
}


namespace {

constexpr float kDispDipW = 680.0f;
constexpr float kDispDipH = 598.0f;
constexpr UINT_PTR kDispSavedTimerId = 1u;

constexpr int kDispClose = 4600;
constexpr int kDispDeathKiller = 4601;
constexpr int kDispDeathTeammate = 4602;
constexpr int kDispDeathStay = 4603;
constexpr int kDispPresetPerf = 4604;
constexpr int kDispPresetStd = 4605;
constexpr int kDispPresetLow = 4606;

constexpr int kDispKillsOnly = 4610;
constexpr int kDispDamageNum = 4611;
constexpr int kDispStackDamage = 4612;
constexpr int kDispProjTrails = 4613;
constexpr int kDispBulletTrails = 4614;
constexpr int kDispSightLines = 4615;
constexpr int kDispExplosions = 4616;
constexpr int kDispStickyRadius = 4617;

constexpr int kDispAaBase = 4620;      // 0, 2, 4, 8
constexpr int kDispScaleBase = 4624;   // 75, 90, 100, 125
constexpr int kDispAnisoBase = 4628;   // 1, 4, 8, 16
constexpr int kDispLodBase = 4632;     // 0, 1, 2, 4

constexpr int kDispVsync = 4640;
constexpr int kDispTrajHigh = 4641;

constexpr int kDispExtTaunts = 4650;
constexpr int kDispTauntAuto3P = 4651;
constexpr int kDispCosmetics = 4652;
constexpr int kDispHalloweenCosmetics = 4653;
constexpr int kDispSky3d = 4654;
constexpr int kDispRagdolls = 4655;
constexpr int kDispHudHealth = 4656;
constexpr int kDispHudAmmo = 4657;
constexpr int kDispHudName = 4658;
constexpr int kDispHudKillfeed = 4659;
constexpr int kDispFsBroadcast = 4661;

constexpr int kDispResetDefaults = 4660;

struct DisplayPanelState {
  Renderer* renderer = nullptr;
  int* deathViewMode = nullptr;
  bool* stackDamage = nullptr;
  bool killsOnly = true;
  bool damageNum = true;
  bool projTrails = true;
  bool bulletTrails = true;
  bool sightLines = true;
  bool explosions = true;
  bool stickyRadius = false;
  bool cosmetics = true;
  bool halloweenCosmetics = true;
  bool sky3d = true;
  bool ragdolls = true;
  bool hudShowHealth = true;
  bool hudShowAmmo = true;
  bool hudShowCenterName = true;
  bool hudShowKillfeed = true;
  bool fsBroadcastHud = true;
  bool extendedTaunts = true;
  bool tauntAuto3P = false;
  bool vsync = false;
  bool trajHigh = true;
  QualityPreset preset = QualityPreset::Performance;
  int aa = 0;
  int scalePct = 100;
  int aniso = 4;
  int modelLod = 2;
  int hoveredId = -1;
  int pressedId = -1;
  bool trackingMouse = false;
  bool savedFlash = false;
};

struct DispRenderView {
  UiTheme theme = UiTheme::Original;
  UiLanguage language = UiLanguage::Chinese;
  int deathViewMode = 1;
  bool stackDamage = true; // true = separate rising numbers, false = accumulate/merge
  bool killsOnly = true;
  bool damageNum = true;
  bool projTrails = true;
  bool bulletTrails = true;
  bool sightLines = true;
  bool explosions = true;
  bool stickyRadius = false;
  bool cosmetics = true;
  bool halloweenCosmetics = true;
  bool sky3d = true;
  bool ragdolls = true;
  bool hudShowHealth = true;
  bool hudShowAmmo = true;
  bool hudShowCenterName = true;
  bool hudShowKillfeed = true;
  bool fsBroadcastHud = true;
  bool extendedTaunts = true;
  bool tauntAuto3P = false;
  bool vsync = false;
  bool trajHigh = true;
  QualityPreset preset = QualityPreset::Performance;
  int aa = 0;
  int scalePct = 100;
  int aniso = 4;
  int modelLod = 2;
  bool povLodLocked = false;
  double liveFrameMs = 0.0;
  int hoveredId = -1;
  int pressedId = -1;
  bool savedFlash = false;
};

struct DispHitItem {
  int id = -1;
  D2D1_RECT_F rect{};
  bool enabled = true;
};

D2D1_COLOR_F tokColor(std::uint32_t rgb, float alpha = 1.0f) {
  return D2D1::ColorF(
    static_cast<float>((rgb >> 16) & 0xFFu) / 255.0f,
    static_cast<float>((rgb >> 8) & 0xFFu) / 255.0f,
    static_cast<float>(rgb & 0xFFu) / 255.0f,
    alpha);
}

D2D1_COLOR_F tokColor(const UiRgba& rgba) {
  return tokColor(rgba.rgb, rgba.alpha);
}

const wchar_t* dispPick(UiLanguage lang, const wchar_t* zh, const wchar_t* en, const wchar_t* ko) {
  if (lang == UiLanguage::English) return en;
  if (lang == UiLanguage::Korean) return ko;
  return zh;
}

void buildDisplayPanelHitItems(std::vector<DispHitItem>& items, bool povLodLocked) {
  items.clear();
  items.reserve(40);
  const auto add = [&](int id, float l, float t, float r, float b, bool en = true) {
    items.push_back(DispHitItem{id, D2D1::RectF(l, t, r, b), en});
  };
  // Header close button
  add(kDispClose, 636.0f, 11.0f, 664.0f, 39.0f);
  // Top quick row: Death Camera (left) & Quality Preset (right)
  for (int i = 0; i < 3; ++i) {
    const float w = (296.0f - 4.0f) / 3.0f;
    const float x = 26.0f + i * (w + 2.0f);
    add(kDispDeathKiller + i, x, 88.0f, x + w, 114.0f);
    const float qx = 358.0f + i * (w + 2.0f);
    add(kDispPresetPerf + i, qx, 88.0f, qx + w, 114.0f);
  }
  // Left column: 8 overlay rows
  for (int i = 0; i < 8; ++i) {
    const float y = 170.0f + static_cast<float>(i) * 36.0f;
    add(kDispKillsOnly + i, 20.0f, y, 328.0f, y + 36.0f);
  }
  // Right top card: 4 segmented selectors + 2 compact toggle pills
  for (int row = 0; row < 4; ++row) {
    const int baseId = row == 0 ? kDispAaBase : row == 1 ? kDispScaleBase
      : row == 2 ? kDispAnisoBase : kDispLodBase;
    const bool enabled = (row != 3) || !povLodLocked;
    const float y = 171.0f + static_cast<float>(row) * 30.0f;
    const float segW = (212.0f - 6.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
      const float x = 440.0f + static_cast<float>(i) * (segW + 2.0f);
      add(baseId + i, x, y, x + segW, y + 24.0f, enabled);
    }
  }
  add(kDispVsync, 358.0f, 294.0f, 501.0f, 322.0f);
  add(kDispTrajHigh, 511.0f, 294.0f, 654.0f, 322.0f);
  // Right bottom card: 3x2 taunt & scene toggles
  const int sceneIds[6] = {
    kDispExtTaunts, kDispTauntAuto3P,
    kDispCosmetics, kDispHalloweenCosmetics,
    kDispSky3d, kDispRagdolls
  };
  for (int i = 0; i < 6; ++i) {
    const int col = i % 2;
    const int row = i / 2;
    const float l = col == 0 ? 358.0f : 511.0f;
    const float t = 373.0f + static_cast<float>(row) * 29.0f;
    add(sceneIds[i], l, t, l + 143.0f, t + 27.0f);
  }
  // Bottom HUD Elements & Fullscreen Spectate card (5 chips)
  const int hudIds[5] = {
    kDispHudHealth, kDispHudAmmo, kDispHudName, kDispHudKillfeed, kDispFsBroadcast
  };
  for (int i = 0; i < 5; ++i) {
    const float l = 26.0f + static_cast<float>(i) * 127.0f;
    add(hudIds[i], l, 505.0f, l + 120.0f, 532.0f);
  }
  // Footer reset button
  add(kDispResetDefaults, 574.0f, 562.0f, 664.0f, 588.0f);
}

int hitTestDisplayPanel(float dipX, float dipY, bool povLodLocked) {
  std::vector<DispHitItem> items;
  buildDisplayPanelHitItems(items, povLodLocked);
  for (const auto& item : items) {
    if (!item.enabled) continue;
    if (dipX >= item.rect.left && dipX <= item.rect.right
        && dipY >= item.rect.top && dipY <= item.rect.bottom) {
      return item.id;
    }
  }
  return -1;
}

IDWriteFactory* settingsDWriteFactory() {
  static IDWriteFactory* factory = []() -> IDWriteFactory* {
    IDWriteFactory* f = nullptr;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
          reinterpret_cast<IUnknown**>(&f)))) {
      return nullptr;
    }
    return f;
  }();
  return factory;
}

IDWriteTextFormat* makeDispTextFormat(IDWriteFactory* dw, const wchar_t* family, float sizeDip,
    DWRITE_FONT_WEIGHT weight, DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
  if (!dw) return nullptr;
  IDWriteTextFormat* fmt = nullptr;
  if (FAILED(dw->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, sizeDip, L"", &fmt)) || !fmt) {
    return nullptr;
  }
  fmt->SetTextAlignment(align);
  fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
  fmt->SetTrimming(&trim, nullptr);
  return fmt;
}

bool paintDisplayPanelSurface(HDC dc, int pxW, int pxH, UINT dpi, const DispRenderView& v) {
  auto& d2d = settingsD2D();
  IDWriteFactory* dw = settingsDWriteFactory();
  if (!d2d.ensure() || !dw) return false;
  RECT bindRc{0, 0, pxW, pxH};
  if (FAILED(d2d.target->BindDC(dc, &bindRc))) return false;

  const UiThemeTokens tok = uiThemeTokens(v.theme);
  const bool dark = uiThemeIsDark(v.theme);
  const wchar_t* fontName = (v.language == UiLanguage::Korean) ? L"Malgun Gothic" : L"Microsoft YaHei UI";

  IDWriteTextFormat* fTitle = makeDispTextFormat(dw, fontName, 14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
  IDWriteTextFormat* fSub = makeDispTextFormat(dw, fontName, 11.0f, DWRITE_FONT_WEIGHT_NORMAL);
  IDWriteTextFormat* fEyebrow = makeDispTextFormat(dw, fontName, 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
  IDWriteTextFormat* fRow = makeDispTextFormat(dw, fontName, 12.0f, DWRITE_FONT_WEIGHT_NORMAL);
  IDWriteTextFormat* fCell = makeDispTextFormat(dw, fontName, 11.5f, DWRITE_FONT_WEIGHT_NORMAL);
  IDWriteTextFormat* fPill = makeDispTextFormat(dw, fontName, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, DWRITE_TEXT_ALIGNMENT_CENTER);
  IDWriteTextFormat* fPillActive = makeDispTextFormat(dw, fontName, 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER);
  IDWriteTextFormat* fBadge = makeDispTextFormat(dw, fontName, 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER);
  IDWriteTextFormat* fClose = makeDispTextFormat(dw, L"Segoe UI", 16.0f, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER);

  d2d.target->SetDpi(static_cast<float>(dpi), static_cast<float>(dpi));
  d2d.target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
  d2d.target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
  d2d.target->BeginDraw();

  ID2D1SolidColorBrush* br = nullptr;
  d2d.target->CreateSolidColorBrush(tokColor(tok.textPrimary), &br);
  const auto setBr = [&](D2D1_COLOR_F c) { br->SetColor(c); };
  const auto fillRR = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F c) {
    setBr(c);
    d2d.target->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), br);
  };
  const auto strokeRR = [&](D2D1_RECT_F r, float rad, D2D1_COLOR_F c, float sw = 1.0f) {
    setBr(c);
    d2d.target->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), br, sw);
  };
  const auto drawText = [&](const wchar_t* s, IDWriteTextFormat* f, D2D1_RECT_F r, D2D1_COLOR_F c) {
    if (!f || !s) return;
    setBr(c);
    d2d.target->DrawTextW(s, static_cast<UINT32>(std::wcslen(s)), f, r, br,
      D2D1_DRAW_TEXT_OPTIONS_CLIP);
  };
  const auto drawCard = [&](float l, float t, float r, float b) {
    fillRR(D2D1::RectF(l, t, r, b), 9.0f, tokColor(tok.surfaceCard));
    strokeRR(D2D1::RectF(l + 0.5f, t + 0.5f, r - 0.5f, b - 0.5f), 9.0f, tokColor(tok.borderSubtle));
    setBr(tokColor(tok.innerHighlight));
    d2d.target->DrawLine(D2D1::Point2F(l + 10.0f, t + 1.0f), D2D1::Point2F(r - 10.0f, t + 1.0f), br, 1.0f);
  };
  const auto drawSwitch = [&](float rightX, float midY, float w, float h, bool checked, bool hovered) {
    const float l = rightX - w;
    const float t = midY - h * 0.5f;
    const D2D1_RECT_F tr = D2D1::RectF(l, t, rightX, t + h);
    const float r = h * 0.5f;
    if (checked) {
      fillRR(tr, r, tokColor(hovered ? tok.accentHover : tok.accent));
      if (dark) {
        setBr(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f));
        d2d.target->DrawLine(D2D1::Point2F(l + r, t + 1.0f), D2D1::Point2F(rightX - r, t + 1.0f), br, 1.0f);
      }
    } else {
      fillRR(tr, r, tokColor(tok.surfaceSunken));
      strokeRR(D2D1::RectF(l + 0.5f, t + 0.5f, rightX - 0.5f, t + h - 0.5f), r,
        tokColor(hovered ? tok.borderStrong : tok.borderDefault));
    }
    const float pad = (std::max)(2.2f, h * 0.14f);
    const float kr = h * 0.5f - pad;
    const float cx = checked ? (rightX - pad - kr) : (l + pad + kr);
    if (dark) {
      setBr(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.28f));
      d2d.target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY + 0.8f), kr, kr), br);
    }
    setBr(checked ? D2D1::ColorF(0.985f, 0.978f, 0.968f, 1.0f) : tokColor(tok.textMuted));
    d2d.target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, midY), kr, kr), br);
  };
  const auto drawSegmented = [&](float l, float t, float r, float b, int count, int activeIdx,
      int baseId, const wchar_t* const* labels, bool enabled) {
    fillRR(D2D1::RectF(l, t, r, b), 6.0f, tokColor(tok.surfaceSunken));
    strokeRR(D2D1::RectF(l + 0.5f, t + 0.5f, r - 0.5f, b - 0.5f), 6.0f, tokColor(tok.borderSubtle));
    const float innerW = (r - l) - 4.0f;
    const float gap = 2.0f;
    const float segW = (innerW - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
      const int id = baseId + i;
      const float sl = l + 2.0f + static_cast<float>(i) * (segW + gap);
      const D2D1_RECT_F sr = D2D1::RectF(sl, t + 2.0f, sl + segW, b - 2.0f);
      const bool active = (i == activeIdx);
      const bool hovered = enabled && (v.hoveredId == id);
      const bool pressed = enabled && (v.pressedId == id);
      if (active) {
        fillRR(sr, 4.5f, tokColor(enabled ? (pressed ? tok.accent : (hovered ? tok.accentHover : tok.accent)) : tok.surfaceSelected));
        if (enabled && dark) {
          setBr(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f));
          d2d.target->DrawLine(D2D1::Point2F(sr.left + 4.0f, sr.top + 0.8f), D2D1::Point2F(sr.right - 4.0f, sr.top + 0.8f), br, 1.0f);
        }
      } else if (hovered || pressed) {
        fillRR(sr, 4.5f, tokColor(pressed ? tok.pressOverlay : tok.hoverOverlay));
      }
      const D2D1_COLOR_F ink = !enabled ? tokColor(active && !dark ? tok.textSecondary : tok.textDisabled)
        : active ? tokColor(tok.accentText)
        : hovered ? tokColor(tok.textPrimary)
        : tokColor(tok.textSecondary);
      drawText(labels[i], active ? fPillActive : fPill, sr, ink);
    }
  };
  const auto drawCountPill = [&](float rightX, float midY, int onCount, int total) {
    wchar_t buf[16]{};
    std::swprintf(buf, 16, L"%d/%d", onCount, total);
    const D2D1_RECT_F pr = D2D1::RectF(rightX - 38.0f, midY - 8.5f, rightX, midY + 8.5f);
    fillRR(pr, 8.5f, tokColor(tok.surfaceSunken));
    strokeRR(D2D1::RectF(pr.left + 0.5f, pr.top + 0.5f, pr.right - 0.5f, pr.bottom - 0.5f), 8.5f, tokColor(tok.borderSubtle));
    drawText(buf, fBadge, pr, onCount > 0 ? tokColor(tok.accent) : tokColor(tok.textMuted));
  };

  if (br) {
    // 1. Base window surface & outer frame border
    d2d.target->Clear(tokColor(tok.surfaceBase));
    // Header bar
    setBr(tokColor(tok.surfaceSunken));
    d2d.target->FillRectangle(D2D1::RectF(0.0f, 0.0f, kDispDipW, 48.0f), br);
    setBr(tokColor(tok.borderSubtle));
    d2d.target->DrawLine(D2D1::Point2F(0.0f, 48.5f), D2D1::Point2F(kDispDipW, 48.5f), br, 1.0f);
    // Accent bar + title + subtitle
    fillRR(D2D1::RectF(16.0f, 16.0f, 19.5f, 32.0f), 1.75f, tokColor(tok.accent));
    drawText(dispPick(v.language, L"显示与画质控制", L"Display & Quality", L"표시 및 화질 제어"),
      fTitle, D2D1::RectF(28.0f, 10.0f, 200.0f, 38.0f), tokColor(tok.textPrimary));
    drawText(dispPick(v.language, L"实时生效 · 自动保存", L"Live · Auto-saved", L"실시간 적용 · 자동 저장"),
      fSub, D2D1::RectF(v.language == UiLanguage::Chinese ? 148.0f : 176.0f, 12.0f, 460.0f, 37.0f),
      tokColor(tok.textMuted));
    // Header status pill: hidden at rest; briefly confirms save after toggling.
    if (v.savedFlash) {
      const D2D1_RECT_F statusRc = D2D1::RectF(534.0f, 13.0f, 624.0f, 35.0f);
      fillRR(statusRc, 11.0f, tokColor(tok.accent, dark ? 0.14f : 0.11f));
      strokeRR(D2D1::RectF(statusRc.left + 0.5f, statusRc.top + 0.5f, statusRc.right - 0.5f, statusRc.bottom - 0.5f),
        11.0f, tokColor(tok.accent, 0.42f));
      setBr(tokColor(tok.accent));
      d2d.target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(statusRc.left + 12.0f, 24.0f), 3.0f, 3.0f), br);
      drawText(dispPick(v.language, L"已自动保存", L"Saved", L"저장됨"),
        fBadge, D2D1::RectF(statusRc.left + 17.0f, statusRc.top, statusRc.right - 5.0f, statusRc.bottom),
        tokColor(tok.accent));
    }
    // Header close button
    const D2D1_RECT_F closeRc = D2D1::RectF(636.0f, 11.0f, 664.0f, 39.0f);
    if (v.hoveredId == kDispClose || v.pressedId == kDispClose) {
      fillRR(closeRc, 7.0f, v.pressedId == kDispClose ? tokColor(tok.danger) : tokColor(tok.hoverOverlay));
    }
    drawText(L"×", fClose, closeRc,
      v.pressedId == kDispClose ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f)
        : (v.hoveredId == kDispClose ? tokColor(tok.textPrimary) : tokColor(tok.textMuted)));

    // 2. Top Quick Strip: Death Camera & Quality Preset
    drawCard(14.0f, 60.0f, 334.0f, 124.0f);
    drawText(dispPick(v.language, L"死亡后视角策略", L"DEATH CAMERA", L"사망 후 카메라"),
      fEyebrow, D2D1::RectF(26.0f, 66.0f, 310.0f, 84.0f), tokColor(tok.textMuted));
    const wchar_t* deathLabels[3] = {
      dispPick(v.language, L"观察击杀者", L"Killer", L"처치자"),
      dispPick(v.language, L"观察队友", L"Teammate", L"팀원"),
      dispPick(v.language, L"停在原地", L"Stay", L"유지"),
    };
    drawSegmented(24.0f, 86.0f, 324.0f, 116.0f, 3,
      std::clamp(v.deathViewMode - 1, 0, 2), kDispDeathKiller, deathLabels, true);

    drawCard(346.0f, 60.0f, 666.0f, 124.0f);
    drawText(dispPick(v.language, L"画质预设", L"QUALITY PRESET", L"화질 프리셋"),
      fEyebrow, D2D1::RectF(358.0f, 66.0f, 650.0f, 84.0f), tokColor(tok.textMuted));
    const wchar_t* presetLabels[3] = {
      dispPick(v.language, L"性能优先", L"Performance", L"성능"),
      dispPick(v.language, L"标准高画质", L"Standard", L"표준"),
      dispPick(v.language, L"低内存", L"Low Mem", L"저메모리"),
    };
    const int activePreset = v.preset == QualityPreset::Standard ? 1
      : v.preset == QualityPreset::LowMemory ? 2 : 0;
    drawSegmented(356.0f, 86.0f, 656.0f, 116.0f, 3, activePreset, kDispPresetPerf, presetLabels, true);

    // 3. Left Column: Combat & FX Overlays (8 rows)
    drawCard(14.0f, 136.0f, 334.0f, 466.0f);
    drawText(dispPick(v.language, L"战斗与特效叠加", L"COMBAT & FX OVERLAYS", L"전투 및 효과 오버레이"),
      fEyebrow, D2D1::RectF(26.0f, 144.0f, 270.0f, 164.0f), tokColor(tok.textMuted));
    const bool overlayStates[8] = {
      v.killsOnly, v.damageNum, !v.stackDamage, v.projTrails,
      v.bulletTrails, v.sightLines, v.explosions, v.stickyRadius
    };
    int overlayOn = 0;
    for (bool b : overlayStates) if (b) ++overlayOn;
    drawCountPill(322.0f, 154.0f, overlayOn, 8);
    const wchar_t* overlayLabels[8] = {
      dispPick(v.language, L"时间轴仅显示当前击杀/死亡", L"Current Player Kills/Deaths", L"현재 플레이어 킬/데스만 표시"),
      dispPick(v.language, L"伤害数字", L"Damage Numbers", L"피해량 숫자"),
      dispPick(v.language, L"伤害数字叠加（累加合并）", L"Accumulate Damage", L"피해량 누적 합산"),
      dispPick(v.language, L"飞行物轨迹", L"Projectile Trails", L"투사체 궤적"),
      dispPick(v.language, L"子弹轨迹", L"Bullet Tracers", L"탄환 궤적"),
      dispPick(v.language, L"玩家视线方向线", L"Player Sight Lines", L"플레이어 시선 방향선"),
      dispPick(v.language, L"爆炸小球效果（红/蓝）", L"Explosion Spheres (RED/BLU)", L"폭발 구체 효과 (RED/BLU)"),
      dispPick(v.language, L"粘弹爆炸范围（红/蓝透明球）", L"Sticky Blast Radius", L"점착 폭탄 폭발 범위"),
    };
    for (int i = 0; i < 8; ++i) {
      const int id = kDispKillsOnly + i;
      const float y = 170.0f + static_cast<float>(i) * 36.0f;
      const D2D1_RECT_F rowRc = D2D1::RectF(20.0f, y, 328.0f, y + 36.0f);
      if (v.hoveredId == id || v.pressedId == id) {
        fillRR(D2D1::RectF(rowRc.left + 2.0f, rowRc.top + 2.0f, rowRc.right - 2.0f, rowRc.bottom - 2.0f),
          6.0f, tokColor(v.pressedId == id ? tok.pressOverlay : tok.hoverOverlay));
      }
      if (i < 7) {
        setBr(tokColor(tok.borderSubtle));
        d2d.target->DrawLine(D2D1::Point2F(28.0f, rowRc.bottom - 0.5f),
          D2D1::Point2F(320.0f, rowRc.bottom - 0.5f), br, 1.0f);
      }
      const bool on = overlayStates[i];
      drawText(overlayLabels[i], fRow, D2D1::RectF(30.0f, rowRc.top, 276.0f, rowRc.bottom),
        on || v.hoveredId == id ? tokColor(tok.textPrimary) : tokColor(tok.textSecondary));
      drawSwitch(318.0f, (rowRc.top + rowRc.bottom) * 0.5f, 34.0f, 18.0f, on, v.hoveredId == id);
    }

    // 4. Right Top Card: Quality & Render
    drawCard(346.0f, 136.0f, 666.0f, 330.0f);
    drawText(dispPick(v.language, L"画质与渲染参数", L"QUALITY & RENDER", L"화질 및 렌더링"),
      fEyebrow, D2D1::RectF(358.0f, 144.0f, 520.0f, 164.0f), tokColor(tok.textMuted));
    if (v.liveFrameMs > 0.01) {
      wchar_t fpsBuf[48]{};
      std::swprintf(fpsBuf, 48, L"%.0f FPS · %.1f ms", 1000.0 / v.liveFrameMs, v.liveFrameMs);
      const D2D1_RECT_F fp = D2D1::RectF(556.0f, 145.5f, 654.0f, 162.5f);
      fillRR(fp, 8.5f, tokColor(tok.surfaceSunken));
      strokeRR(D2D1::RectF(fp.left + 0.5f, fp.top + 0.5f, fp.right - 0.5f, fp.bottom - 0.5f), 8.5f, tokColor(tok.borderSubtle));
      drawText(fpsBuf, fBadge, fp, tokColor(tok.textSecondary));
    } else if (v.povLodLocked) {
      drawText(dispPick(v.language, L"POV 锁定 LOD 0", L"POV locks LOD 0", L"POV LOD 0 고정"),
        fBadge, D2D1::RectF(550.0f, 145.0f, 654.0f, 163.0f), tokColor(tok.warning));
    }

    const wchar_t* aaLabels[4] = {dispPick(v.language, L"关", L"Off", L"끔"), L"2×", L"4×", L"8×"};
    const wchar_t* scaleLabels[4] = {L"75%", L"90%", L"100%", L"125%"};
    const wchar_t* anisoLabels[4] = {dispPick(v.language, L"关", L"Off", L"끔"), L"4×", L"8×", L"16×"};
    const wchar_t* lodLabels[4] = {
      dispPick(v.language, L"极高", L"Ultra", L"최상"),
      dispPick(v.language, L"高", L"High", L"높음"),
      dispPick(v.language, L"标准", L"Std", L"표준"),
      dispPick(v.language, L"流畅", L"Low", L"낮음"),
    };
    const int scaleIdx = v.scalePct <= 82 ? 0 : v.scalePct <= 95 ? 1 : v.scalePct <= 112 ? 2 : 3;
    const int anisoIdx = v.aniso >= 16 ? 3 : v.aniso >= 8 ? 2 : v.aniso >= 4 ? 1 : 0;
    const int lodIdx = v.povLodLocked ? 0 : modelLodComboIndex(v.modelLod);

    struct SegRowSpec { const wchar_t* label; int baseId; int active; const wchar_t* const* opts; bool en; };
    const SegRowSpec segRows[4] = {
      {dispPick(v.language, L"抗锯齿", L"MSAA", L"안티앨리어싱"), kDispAaBase, aaComboIndex(v.aa), aaLabels, true},
      {dispPick(v.language, L"渲染缩放", L"Scale", L"렌더 스케일"), kDispScaleBase, scaleIdx, scaleLabels, true},
      {dispPick(v.language, L"各向异性", L"Aniso", L"이방성"), kDispAnisoBase, anisoIdx, anisoLabels, true},
      {dispPick(v.language, L"模型细节", L"Model LOD", L"모델 LOD"), kDispLodBase, lodIdx, lodLabels, !v.povLodLocked},
    };
    for (int r = 0; r < 4; ++r) {
      const float y = 171.0f + static_cast<float>(r) * 30.0f;
      drawText(segRows[r].label, fRow, D2D1::RectF(358.0f, y, 434.0f, y + 24.0f),
        segRows[r].en ? tokColor(tok.textSecondary) : tokColor(tok.textDisabled));
      drawSegmented(438.0f, y, 654.0f, y + 24.0f, 4, segRows[r].active,
        segRows[r].baseId, segRows[r].opts, segRows[r].en);
    }
    const auto drawMiniChip = [&](int id, float l, float t, float r, float b, const wchar_t* label, bool on) {
      const bool hov = (v.hoveredId == id);
      fillRR(D2D1::RectF(l, t, r, b), 6.0f,
        on ? (hov ? tokColor(tok.accent, dark ? 0.14f : 0.11f) : tokColor(tok.accent, dark ? 0.065f : 0.055f))
           : tokColor(hov ? tok.surfaceSelected : tok.surfaceSunken));
      strokeRR(D2D1::RectF(l + 0.5f, t + 0.5f, r - 0.5f, b - 0.5f), 6.0f,
        on ? tokColor(tok.accent, hov ? 0.58f : (dark ? 0.34f : 0.40f))
           : tokColor(hov ? tok.borderStrong : tok.borderSubtle), 1.0f);
      drawText(label, fCell, D2D1::RectF(l + 9.0f, t, r - 38.0f, b),
        on || hov ? tokColor(tok.textPrimary) : tokColor(tok.textSecondary));
      drawSwitch(r - 7.0f, (t + b) * 0.5f, 30.0f, 16.0f, on, hov);
    };
    drawMiniChip(kDispVsync, 358.0f, 294.0f, 501.0f, 322.0f,
      dispPick(v.language, L"垂直同步", L"VSync", L"수직 동기"), v.vsync);
    drawMiniChip(kDispTrajHigh, 511.0f, 294.0f, 654.0f, 322.0f,
      dispPick(v.language, L"高清弹道", L"Hi-Res Trails", L"고정밀 궤적"), v.trajHigh);

    // 5. Right Bottom Card: Taunts & Scene (3x2 grid)
    drawCard(346.0f, 342.0f, 666.0f, 466.0f);
    drawText(dispPick(v.language, L"嘲讽与场景", L"TAUNTS & SCENE", L"도발 및 장면"),
      fEyebrow, D2D1::RectF(358.0f, 349.0f, 560.0f, 368.0f), tokColor(tok.textMuted));
    const struct CellSpec { int id; const wchar_t* label; bool on; } cells[6] = {
      {kDispExtTaunts, dispPick(v.language, L"扩展嘲讽显示", L"Ext. Taunts", L"확장 도발"), v.extendedTaunts},
      {kDispTauntAuto3P, dispPick(v.language, L"嘲讽切第三人称", L"Taunt 3P Cam", L"도발 3인칭"), v.tauntAuto3P},
      {kDispCosmetics, dispPick(v.language, L"玩家饰品", L"Cosmetics", L"장식 아이템"), v.cosmetics},
      {kDispHalloweenCosmetics, dispPick(v.language, L"万圣节饰品", L"Halloween", L"할로윈 장식"), v.halloweenCosmetics},
      {kDispSky3d, dispPick(v.language, L"3D 天空盒", L"3D Skybox", L"3D 스카이"), v.sky3d},
      {kDispRagdolls, dispPick(v.language, L"死亡布娃娃", L"Ragdolls", L"래그돌 물리"), v.ragdolls},
    };
    int sceneOn = 0;
    for (const auto& c : cells) if (c.on) ++sceneOn;
    drawCountPill(654.0f, 358.5f, sceneOn, 6);
    for (int i = 0; i < 6; ++i) {
      const int col = i % 2;
      const int row = i / 2;
      const float l = col == 0 ? 358.0f : 511.0f;
      const float t = 373.0f + static_cast<float>(row) * 29.0f;
      drawMiniChip(cells[i].id, l, t, l + 143.0f, t + 27.0f, cells[i].label, cells[i].on);
    }

    // 6. Bottom Card: HUD Elements & Fullscreen Spectate HUD (5 chips)
    drawCard(14.0f, 478.0f, 666.0f, 540.0f);
    drawText(dispPick(v.language, L"HUD 元素与全屏观战", L"HUD ELEMENTS & FULLSCREEN", L"HUD 요소 및 전체 중계"),
      fEyebrow, D2D1::RectF(26.0f, 485.0f, 420.0f, 504.0f), tokColor(tok.textMuted));
    const struct HudChipSpec { int id; const wchar_t* label; bool on; } hudChips[5] = {
      {kDispHudHealth, dispPick(v.language, L"血量", L"Health", L"체력"), v.hudShowHealth},
      {kDispHudAmmo, dispPick(v.language, L"子弹数", L"Ammo", L"탄약"), v.hudShowAmmo},
      {kDispHudName, dispPick(v.language, L"屏幕名", L"Name", L"이름"), v.hudShowCenterName},
      {kDispHudKillfeed, dispPick(v.language, L"击杀信息", L"Killfeed", L"킬피드"), v.hudShowKillfeed},
      {kDispFsBroadcast, dispPick(v.language, L"全屏观战", L"FS HUD", L"전체 중계"), v.fsBroadcastHud},
    };
    int hudOn = 0;
    for (const auto& c : hudChips) if (c.on) ++hudOn;
    drawCountPill(654.0f, 494.5f, hudOn, 5);
    for (int i = 0; i < 5; ++i) {
      const float l = 26.0f + static_cast<float>(i) * 127.0f;
      drawMiniChip(hudChips[i].id, l, 505.0f, l + 120.0f, 532.0f, hudChips[i].label, hudChips[i].on);
    }

    // 7. Footer Bar: Live Config Summary + Reset Defaults
    setBr(tokColor(tok.surfaceSunken));
    d2d.target->FillRectangle(D2D1::RectF(0.0f, 552.0f, kDispDipW, kDispDipH), br);
    setBr(tokColor(tok.borderSubtle));
    d2d.target->DrawLine(D2D1::Point2F(0.0f, 552.5f), D2D1::Point2F(kDispDipW, 552.5f), br, 1.0f);
    wchar_t summary[128]{};
    const wchar_t* aaTxt = v.aa >= 8 ? L"8× MSAA" : v.aa >= 4 ? L"4× MSAA" : v.aa >= 2 ? L"2× MSAA"
      : dispPick(v.language, L"MSAA 关", L"MSAA Off", L"MSAA 끔");
    const wchar_t* afTxt = v.aniso >= 16 ? L"16× AF" : v.aniso >= 8 ? L"8× AF" : v.aniso >= 4 ? L"4× AF"
      : v.aniso >= 2 ? L"2× AF" : dispPick(v.language, L"AF 关", L"AF Off", L"AF 끔");
    std::swprintf(summary, 128, L"%d%%  ·  %s  ·  %s  ·  LOD %d  ·  %s",
      v.scalePct, aaTxt, afTxt, v.povLodLocked ? 0 : v.modelLod,
      dispPick(v.language, L"ESC 或点击外部关闭", L"ESC to close", L"ESC 닫기"));
    drawText(summary, fSub, D2D1::RectF(18.0f, 554.0f, 560.0f, 596.0f), tokColor(tok.textMuted));

    const D2D1_RECT_F rstRc = D2D1::RectF(574.0f, 562.0f, 664.0f, 588.0f);
    const bool rstHov = (v.hoveredId == kDispResetDefaults);
    fillRR(rstRc, 6.0f, tokColor(rstHov ? tok.surfaceSelected : tok.surfaceCard));
    strokeRR(D2D1::RectF(rstRc.left + 0.5f, rstRc.top + 0.5f, rstRc.right - 0.5f, rstRc.bottom - 0.5f),
      6.0f, tokColor(rstHov ? tok.accent : tok.borderDefault));
    drawText(dispPick(v.language, L"恢复默认", L"Reset Defaults", L"기본값 복원"),
      rstHov ? fPillActive : fPill, rstRc, rstHov ? tokColor(tok.accent) : tokColor(tok.textSecondary));

    // Outer hairline border
    strokeRR(D2D1::RectF(0.5f, 0.5f, kDispDipW - 0.5f, kDispDipH - 0.5f), 10.0f, tokColor(tok.borderDefault), 1.0f);
    br->Release();
  }

  const HRESULT hr = d2d.target->EndDraw();
  d2d.target->SetDpi(96.0f, 96.0f);
  for (auto* f : {fTitle, fSub, fEyebrow, fRow, fCell, fPill, fPillActive, fBadge, fClose}) {
    if (f) f->Release();
  }
  return SUCCEEDED(hr);
}

bool renderDisplayPanelToDib(HDC refDc, int pxW, int pxH, UINT dpi, const DispRenderView& v,
    HBITMAP& outBmp, void*& outBits) {
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = pxW;
  bi.bmiHeader.biHeight = -pxH; // top-down for Direct2D BindDC
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  outBits = nullptr;
  outBmp = CreateDIBSection(refDc, &bi, DIB_RGB_COLORS, &outBits, nullptr, 0);
  if (!outBmp || !outBits) return false;
  HDC memDc = CreateCompatibleDC(refDc);
  HGDIOBJ oldBmp = SelectObject(memDc, outBmp);
  const bool ok = paintDisplayPanelSurface(memDc, pxW, pxH, dpi, v);
  SelectObject(memDc, oldBmp);
  DeleteDC(memDc);
  if (!ok) {
    DeleteObject(outBmp);
    outBmp = nullptr;
    outBits = nullptr;
  }
  return ok;
}

void syncStateFromRender(DisplayPanelState& st, const RenderSettings& r, const PersistentSettings* ps) {
  st.killsOnly = r.workspaceFollowOnlyKills;
  st.damageNum = r.showDamageNumbers;
  st.projTrails = r.projectileTrajectory;
  st.bulletTrails = r.bulletTracer;
  st.sightLines = r.playerSightLines;
  st.explosions = r.explosionEffects;
  st.stickyRadius = r.stickyBlastRadius;
  st.cosmetics = r.cosmetics;
  st.halloweenCosmetics = r.halloweenCosmetics;
  st.sky3d = r.worldSky3d;
  st.ragdolls = r.ragdolls;
  st.hudShowHealth = r.hudShowHealth;
  st.hudShowAmmo = r.hudShowAmmo;
  st.hudShowCenterName = r.hudShowCenterName;
  st.hudShowKillfeed = r.hudShowKillfeed;
  st.fsBroadcastHud = r.fullscreenBroadcastHud;
  st.vsync = r.vsync;
  st.trajHigh = r.trajectoryQuality == RenderSettings::TrajectoryQuality::High;
  st.preset = r.preset;
  st.aa = r.antiAliasingQuality;
  st.scalePct = static_cast<int>(r.renderScale * 100.0f + 0.5f);
  st.aniso = r.anisotropicLevel;
  st.modelLod = r.modelLod;
  if (ps) {
    st.extendedTaunts = ps->enableExtendedTaunts;
    st.tauntAuto3P = ps->tauntAutoThirdPerson;
  }
}

void applyDisplayAction(HWND hwnd, DisplayPanelState& st, int id) {
  if (id == kDispClose) {
    DestroyWindow(hwnd);
    return;
  }
  if (id >= kDispDeathKiller && id <= kDispDeathStay) {
    if (st.deathViewMode) *st.deathViewMode = id - kDispDeathKiller + 1;
    st.savedFlash = true;
    SetTimer(hwnd, kDispSavedTimerId, 1400u, nullptr);
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (id == kDispStackDamage) {
    if (st.stackDamage) *st.stackDamage = !*st.stackDamage;
    st.savedFlash = true;
    SetTimer(hwnd, kDispSavedTimerId, 1400u, nullptr);
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  auto* context = boundSettingsPanelContext();
  if (!st.renderer || !context || !context->persistent) return;
  auto updated = *context->persistent;
  auto render = st.renderer->settings();
  const bool povLodLocked = isSettingsPanelPovLodLocked();

  if (id == kDispPresetPerf || id == kDispPresetStd || id == kDispPresetLow) {
    if (id == kDispPresetStd) {
      render.preset = QualityPreset::Standard;
      render.renderScale = 1.0f;
      render.textureAtlasMax = 1024;
      render.textureMipBias = 0;
      render.anisotropicLevel = 8;
      render.modelLod = 0;
    } else if (id == kDispPresetLow) {
      render.preset = QualityPreset::LowMemory;
      render.renderScale = 0.75f;
      render.textureAtlasMax = 128;
      render.textureMipBias = 3;
      render.anisotropicLevel = 1;
      render.modelLod = 4;
    } else {
      render.preset = QualityPreset::Performance;
      render.renderScale = 1.0f;
      render.textureAtlasMax = 512;
      render.textureMipBias = 2;
      render.anisotropicLevel = 4;
      render.modelLod = 2;
    }
    updated.textureMipBiasGiven = true;
    updated.textureAtlasMaxGiven = true;
    updated.anisotropicLevelGiven = true;
    updated.modelLodGiven = true;
  } else if (id >= kDispAaBase && id < kDispAaBase + 4) {
    static constexpr int kAaVals[4] = {0, 2, 4, 8};
    render.antiAliasingQuality = kAaVals[id - kDispAaBase];
    updated.antiAliasingQualityGiven = true;
  } else if (id >= kDispScaleBase && id < kDispScaleBase + 4) {
    static constexpr float kScaleVals[4] = {0.75f, 0.90f, 1.0f, 1.25f};
    render.renderScale = kScaleVals[id - kDispScaleBase];
  } else if (id >= kDispAnisoBase && id < kDispAnisoBase + 4) {
    static constexpr int kAnisoVals[4] = {1, 4, 8, 16};
    render.anisotropicLevel = kAnisoVals[id - kDispAnisoBase];
    updated.anisotropicLevelGiven = true;
  } else if (id >= kDispLodBase && id < kDispLodBase + 4) {
    if (povLodLocked) return;
    static constexpr int kLodVals[4] = {0, 1, 2, 4};
    render.modelLod = kLodVals[id - kDispLodBase];
    updated.modelLodGiven = true;
  } else if (id == kDispKillsOnly) {
    render.workspaceFollowOnlyKills = !render.workspaceFollowOnlyKills;
  } else if (id == kDispDamageNum) {
    render.showDamageNumbers = !render.showDamageNumbers;
  } else if (id == kDispProjTrails) {
    render.projectileTrajectory = !render.projectileTrajectory;
  } else if (id == kDispBulletTrails) {
    const bool next = !render.bulletTracer;
    render.bulletTracer = next;
    updated.features.bulletTracer = next;
    updated.bulletTracerGiven = true;
    if (context->bindings.bulletTracer) *context->bindings.bulletTracer = next;
  } else if (id == kDispSightLines) {
    render.playerSightLines = !render.playerSightLines;
    updated.playerSightLinesGiven = true;
  } else if (id == kDispExplosions) {
    render.explosionEffects = !render.explosionEffects;
    updated.explosionEffectsGiven = true;
  } else if (id == kDispStickyRadius) {
    render.stickyBlastRadius = !render.stickyBlastRadius;
    updated.stickyBlastRadiusGiven = true;
  } else if (id == kDispVsync) {
    render.vsync = !render.vsync;
  } else if (id == kDispTrajHigh) {
    render.trajectoryQuality = (render.trajectoryQuality == RenderSettings::TrajectoryQuality::High)
      ? RenderSettings::TrajectoryQuality::Low : RenderSettings::TrajectoryQuality::High;
  } else if (id == kDispExtTaunts) {
    const bool next = !updated.enableExtendedTaunts;
    updated.enableExtendedTaunts = next;
    updated.enableExtendedTauntsGiven = true;
    if (context->bindings.enableExtendedTaunts) *context->bindings.enableExtendedTaunts = next;
  } else if (id == kDispTauntAuto3P) {
    const bool next = !updated.tauntAutoThirdPerson;
    updated.tauntAutoThirdPerson = next;
    updated.tauntAutoThirdPersonGiven = true;
    if (context->bindings.tauntAutoThirdPerson) *context->bindings.tauntAutoThirdPerson = next;
  } else if (id == kDispCosmetics) {
    const bool next = !render.cosmetics;
    render.cosmetics = next;
    updated.features.cosmetics = next;
    updated.cosmeticsGiven = true;
    if (context->bindings.cosmetics) *context->bindings.cosmetics = next;
    if (context->bindings.onCosmeticsChanged) context->bindings.onCosmeticsChanged(next);
  } else if (id == kDispHalloweenCosmetics) {
    const bool next = !render.halloweenCosmetics;
    render.halloweenCosmetics = next;
    updated.features.halloweenCosmetics = next;
    updated.halloweenCosmeticsGiven = true;
    if (context->bindings.halloweenCosmetics) *context->bindings.halloweenCosmetics = next;
  } else if (id == kDispSky3d) {
    render.worldSky3d = !render.worldSky3d;
    updated.worldSky3dGiven = true;
  } else if (id == kDispRagdolls) {
    render.ragdolls = !render.ragdolls;
    updated.ragdollsGiven = true;
  } else if (id == kDispHudHealth) {
    render.hudShowHealth = !render.hudShowHealth;
    updated.hudShowHealthGiven = true;
  } else if (id == kDispHudAmmo) {
    render.hudShowAmmo = !render.hudShowAmmo;
    updated.hudShowAmmoGiven = true;
  } else if (id == kDispHudName) {
    render.hudShowCenterName = !render.hudShowCenterName;
    updated.hudShowCenterNameGiven = true;
  } else if (id == kDispHudKillfeed) {
    render.hudShowKillfeed = !render.hudShowKillfeed;
    updated.hudShowKillfeedGiven = true;
  } else if (id == kDispFsBroadcast) {
    render.fullscreenBroadcastHud = !render.fullscreenBroadcastHud;
    updated.fullscreenBroadcastHudGiven = true;
  } else if (id == kDispResetDefaults) {
    if (st.deathViewMode) *st.deathViewMode = 1;
    if (st.stackDamage) *st.stackDamage = true;
    render.preset = QualityPreset::Performance;
    render.renderScale = 1.0f;
    render.textureAtlasMax = 512;
    render.textureMipBias = 2;
    render.anisotropicLevel = 4;
    render.modelLod = povLodLocked ? 0 : 2;
    render.antiAliasingQuality = 0;
    render.vsync = false;
    render.trajectoryQuality = RenderSettings::TrajectoryQuality::High;
    render.workspaceFollowOnlyKills = true;
    render.showDamageNumbers = true;
    render.projectileTrajectory = true;
    render.bulletTracer = true;
    render.playerSightLines = true;
    render.explosionEffects = true;
    render.stickyBlastRadius = false;
    render.cosmetics = true;
    render.halloweenCosmetics = true;
    render.worldSky3d = true;
    render.ragdolls = true;
    render.hudShowHealth = true;
    render.hudShowAmmo = true;
    render.hudShowCenterName = true;
    render.hudShowKillfeed = true;
    render.fullscreenBroadcastHud = true;
    updated.features.bulletTracer = true;
    updated.features.cosmetics = true;
    updated.features.halloweenCosmetics = true;
    updated.enableExtendedTaunts = true;
    updated.tauntAutoThirdPerson = false;
    updated.bulletTracerGiven = true;
    updated.playerSightLinesGiven = true;
    updated.explosionEffectsGiven = true;
    updated.stickyBlastRadiusGiven = true;
    updated.cosmeticsGiven = true;
    updated.halloweenCosmeticsGiven = true;
    updated.worldSky3dGiven = true;
    updated.ragdollsGiven = true;
    updated.hudShowHealthGiven = true;
    updated.hudShowAmmoGiven = true;
    updated.hudShowCenterNameGiven = true;
    updated.hudShowKillfeedGiven = true;
    updated.fullscreenBroadcastHudGiven = true;
    updated.antiAliasingQualityGiven = true;
    updated.anisotropicLevelGiven = true;
    updated.modelLodGiven = true;
    updated.textureAtlasMaxGiven = true;
    updated.textureMipBiasGiven = true;
    updated.enableExtendedTauntsGiven = true;
    updated.tauntAutoThirdPersonGiven = true;
    if (context->bindings.bulletTracer) *context->bindings.bulletTracer = true;
    if (context->bindings.cosmetics) *context->bindings.cosmetics = true;
    if (context->bindings.onCosmeticsChanged) context->bindings.onCosmeticsChanged(true);
    if (context->bindings.halloweenCosmetics) *context->bindings.halloweenCosmetics = true;
    if (context->bindings.enableExtendedTaunts) *context->bindings.enableExtendedTaunts = true;
    if (context->bindings.tauntAutoThirdPerson) *context->bindings.tauntAutoThirdPerson = false;
  } else {
    return;
  }

  updated.render = render;
  const bool saved = saveSettings(updated);
  if (saved) *context->persistent = std::move(updated);
  st.renderer->setSettings(render);
  syncStateFromRender(st, render, context->persistent);
  if (saved) {
    st.savedFlash = true;
    SetTimer(hwnd, kDispSavedTimerId, 1400u, nullptr);
  }
  InvalidateRect(hwnd, nullptr, FALSE);
}

LRESULT CALLBACK displayPanelProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_NCCREATE) {
    const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lp);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
  }
  auto* st = reinterpret_cast<DisplayPanelState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!st) return DefWindowProcW(hwnd, msg, wp, lp);
  const UINT dpi = GetDpiForWindow(hwnd);
  const float scale = static_cast<float>(dpi) / 96.0f;

  switch (msg) {
  case WM_ACTIVATE:
    if (LOWORD(wp) == WA_INACTIVE) {
      DestroyWindow(hwnd);
      return 0;
    }
    break;
  case WM_KEYDOWN:
    if (wp == VK_ESCAPE) {
      DestroyWindow(hwnd);
      return 0;
    }
    break;
  case WM_TIMER:
    if (wp == kDispSavedTimerId) {
      KillTimer(hwnd, kDispSavedTimerId);
      st->savedFlash = false;
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    break;
  case WM_SETCURSOR:
    if (LOWORD(lp) == HTCLIENT) {
      SetCursor(LoadCursorW(nullptr, st->hoveredId >= 0 ? IDC_HAND : IDC_ARROW));
      return TRUE;
    }
    break;
  case WM_MOUSEMOVE: {
    if (!st->trackingMouse) {
      TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
      TrackMouseEvent(&tme);
      st->trackingMouse = true;
    }
    const float dx = static_cast<float>(static_cast<short>(LOWORD(lp))) / scale;
    const float dy = static_cast<float>(static_cast<short>(HIWORD(lp))) / scale;
    const int hit = hitTestDisplayPanel(dx, dy, isSettingsPanelPovLodLocked());
    if (hit != st->hoveredId) {
      st->hoveredId = hit;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return 0;
  }
  case WM_MOUSELEAVE:
    st->trackingMouse = false;
    if (st->hoveredId != -1) {
      st->hoveredId = -1;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return 0;
  case WM_LBUTTONDOWN: {
    const float dx = static_cast<float>(static_cast<short>(LOWORD(lp))) / scale;
    const float dy = static_cast<float>(static_cast<short>(HIWORD(lp))) / scale;
    const int hit = hitTestDisplayPanel(dx, dy, isSettingsPanelPovLodLocked());
    st->pressedId = hit;
    SetCapture(hwnd);
    InvalidateRect(hwnd, nullptr, FALSE);
    return 0;
  }
  case WM_LBUTTONUP: {
    const int downId = st->pressedId;
    st->pressedId = -1;
    if (GetCapture() == hwnd) ReleaseCapture();
    const float dx = static_cast<float>(static_cast<short>(LOWORD(lp))) / scale;
    const float dy = static_cast<float>(static_cast<short>(HIWORD(lp))) / scale;
    const int upId = hitTestDisplayPanel(dx, dy, isSettingsPanelPovLodLocked());
    if (downId >= 0 && downId == upId) {
      applyDisplayAction(hwnd, *st, upId);
      return 0;
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT: {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (w > 0 && h > 0) {
      DispRenderView v{};
      v.theme = uiTheme();
      v.language = uiLanguage();
      v.deathViewMode = st->deathViewMode ? *st->deathViewMode : 1;
      v.stackDamage = st->stackDamage ? *st->stackDamage : true;
      v.killsOnly = st->killsOnly;
      v.damageNum = st->damageNum;
      v.projTrails = st->projTrails;
      v.bulletTrails = st->bulletTrails;
      v.sightLines = st->sightLines;
      v.explosions = st->explosions;
      v.stickyRadius = st->stickyRadius;
      v.cosmetics = st->cosmetics;
      v.halloweenCosmetics = st->halloweenCosmetics;
      v.sky3d = st->sky3d;
      v.ragdolls = st->ragdolls;
      v.hudShowHealth = st->hudShowHealth;
      v.hudShowAmmo = st->hudShowAmmo;
      v.hudShowCenterName = st->hudShowCenterName;
      v.hudShowKillfeed = st->hudShowKillfeed;
      v.fsBroadcastHud = st->fsBroadcastHud;
      v.extendedTaunts = st->extendedTaunts;
      v.tauntAuto3P = st->tauntAuto3P;
      v.vsync = st->vsync;
      v.trajHigh = st->trajHigh;
      v.preset = st->preset;
      v.aa = st->aa;
      v.scalePct = st->scalePct;
      v.aniso = st->aniso;
      v.modelLod = st->modelLod;
      v.povLodLocked = isSettingsPanelPovLodLocked();
      v.liveFrameMs = g_settingsLiveFrameMs.load(std::memory_order_relaxed);
      v.hoveredId = st->hoveredId;
      v.pressedId = st->pressedId;
      v.savedFlash = st->savedFlash;
      HBITMAP dib = nullptr;
      void* bits = nullptr;
      if (renderDisplayPanelToDib(dc, w, h, dpi, v, dib, bits)) {
        HDC memDc = CreateCompatibleDC(dc);
        HGDIOBJ oldBmp = SelectObject(memDc, dib);
        BitBlt(dc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
        SelectObject(memDc, oldBmp);
        DeleteDC(memDc);
        DeleteObject(dib);
      }
    }
    EndPaint(hwnd, &ps);
    return 0;
  }
  case WM_DESTROY:
    KillTimer(hwnd, kDispSavedTimerId);
    break;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

bool renderWorkspaceDisplayPanelPreviewBmp(const std::wstring& outputPath,
    const RenderSettings& render, int deathViewMode, bool stackDamageNumbers,
    bool extendedTaunts, bool tauntAutoThirdPerson,
    UiTheme theme, UiLanguage language, UINT dpi,
    bool povLodLocked, double liveFrameMs,
    int hoveredControlId, bool showSavedFlash) {
  const int pxW = MulDiv(static_cast<int>(kDispDipW), static_cast<int>(dpi), 96);
  const int pxH = MulDiv(static_cast<int>(kDispDipH), static_cast<int>(dpi), 96);
  DispRenderView v{};
  v.theme = theme;
  v.language = language;
  v.deathViewMode = deathViewMode;
  v.stackDamage = stackDamageNumbers;
  v.killsOnly = render.workspaceFollowOnlyKills;
  v.damageNum = render.showDamageNumbers;
  v.projTrails = render.projectileTrajectory;
  v.bulletTrails = render.bulletTracer;
  v.sightLines = render.playerSightLines;
  v.explosions = render.explosionEffects;
  v.stickyRadius = render.stickyBlastRadius;
  v.cosmetics = render.cosmetics;
  v.halloweenCosmetics = render.halloweenCosmetics;
  v.sky3d = render.worldSky3d;
  v.ragdolls = render.ragdolls;
  v.hudShowHealth = render.hudShowHealth;
  v.hudShowAmmo = render.hudShowAmmo;
  v.hudShowCenterName = render.hudShowCenterName;
  v.hudShowKillfeed = render.hudShowKillfeed;
  v.fsBroadcastHud = render.fullscreenBroadcastHud;
  v.extendedTaunts = extendedTaunts;
  v.tauntAuto3P = tauntAutoThirdPerson;
  v.vsync = render.vsync;
  v.trajHigh = render.trajectoryQuality == RenderSettings::TrajectoryQuality::High;
  v.preset = render.preset;
  v.aa = render.antiAliasingQuality;
  v.scalePct = static_cast<int>(render.renderScale * 100.0f + 0.5f);
  v.aniso = render.anisotropicLevel;
  v.modelLod = render.modelLod;
  v.povLodLocked = povLodLocked;
  v.liveFrameMs = liveFrameMs;
  v.hoveredId = hoveredControlId;
  v.savedFlash = showSavedFlash;

  HDC screenDc = GetDC(nullptr);
  HBITMAP dib = nullptr;
  void* bits = nullptr;
  const bool rendered = screenDc && renderDisplayPanelToDib(screenDc, pxW, pxH, dpi, v, dib, bits);
  if (screenDc) ReleaseDC(nullptr, screenDc);
  if (!rendered) return false;

  std::ofstream out(outputPath, std::ios::binary | std::ios::trunc);
  if (!out) {
    DeleteObject(dib);
    return false;
  }
  const std::uint32_t rowBytes = static_cast<std::uint32_t>(pxW) * 4u;
  const std::uint32_t pixelBytes = rowBytes * static_cast<std::uint32_t>(pxH);
  BITMAPFILEHEADER bfh{};
  bfh.bfType = 0x4D42u;
  bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
  bfh.bfSize = bfh.bfOffBits + pixelBytes;
  BITMAPINFOHEADER bih{};
  bih.biSize = sizeof(BITMAPINFOHEADER);
  bih.biWidth = pxW;
  bih.biHeight = pxH; // positive = bottom-up for universal BMP compatibility
  bih.biPlanes = 1;
  bih.biBitCount = 32;
  bih.biCompression = BI_RGB;
  bih.biSizeImage = pixelBytes;
  out.write(reinterpret_cast<const char*>(&bfh), sizeof(bfh));
  out.write(reinterpret_cast<const char*>(&bih), sizeof(bih));
  const auto* src = static_cast<const unsigned char*>(bits);
  for (int y = pxH - 1; y >= 0; --y) {
    out.write(reinterpret_cast<const char*>(src + static_cast<std::size_t>(y) * rowBytes), rowBytes);
  }
  DeleteObject(dib);
  return out.good();
}

bool openWorkspaceDisplayPanel(HWND owner, Renderer* renderer, int& deathViewMode, bool& stackDamageNumbers) {
  DisplayPanelState state{};
  state.renderer = renderer;
  state.deathViewMode = &deathViewMode;
  state.stackDamage = &stackDamageNumbers;
  const auto render = renderer ? renderer->settings() : RenderSettings{};
  const auto* context = boundSettingsPanelContext();
  syncStateFromRender(state, render, context ? context->persistent : nullptr);

  const HINSTANCE inst = GetModuleHandleW(nullptr);
  constexpr wchar_t cls[] = L"TF2DemoDisplayFloatingPanel";
  WNDCLASSW wc{};
  wc.lpfnWndProc = displayPanelProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
  wc.lpszClassName = cls;
  if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

  const UINT dpi = owner ? GetDpiForWindow(owner) : 96u;
  const int w = MulDiv(static_cast<int>(kDispDipW), static_cast<int>(dpi), 96);
  const int h = MulDiv(static_cast<int>(kDispDipH), static_cast<int>(dpi), 96);
  POINT pt{};
  GetCursorPos(&pt);
  HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
  MONITORINFO mi{sizeof(mi)};
  GetMonitorInfoW(mon, &mi);
  int x = pt.x - w / 2;
  int y = pt.y + MulDiv(10, dpi, 96);
  if (x + w > mi.rcWork.right - 8) x = mi.rcWork.right - w - 8;
  if (x < mi.rcWork.left + 8) x = mi.rcWork.left + 8;
  if (y + h > mi.rcWork.bottom - 8) y = pt.y - h - MulDiv(10, dpi, 96);
  if (y < mi.rcWork.top + 8) y = mi.rcWork.top + 8;

  HWND popup = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, cls, L"",
    WS_POPUP | WS_VISIBLE, x, y, w, h, owner, nullptr, inst, &state);
  if (!popup) return false;
  applyWindowThemeChrome(popup, uiTheme());
  if (const HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", nullptr,
        0x00000800u /* LOAD_LIBRARY_SEARCH_SYSTEM32 */)) {
    using DwmSetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    if (const auto fn = reinterpret_cast<DwmSetAttrFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"))) {
      const DWORD cornerPref = 2u; // DWMWCP_ROUND
      fn(popup, 33u /* DWMWA_WINDOW_CORNER_PREFERENCE */, &cornerPref, sizeof(cornerPref));
    }
    FreeLibrary(dwm);
  }
  SetForegroundWindow(popup);
  MSG msg{};
  while (IsWindow(popup)) {
    const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
    if (got <= 0) {
      if (IsWindow(popup)) DestroyWindow(popup);
      if (got == 0) PostQuitMessage(static_cast<int>(msg.wParam));
      break;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return true;
}

} // namespace tf2::native
