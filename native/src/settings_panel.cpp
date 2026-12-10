#include "settings_panel.h"
#include "keybinds.h"
#include "native_ui.h"

#include <commctrl.h>
#include <algorithm>
#include <cwchar>
#include <cstring>

namespace tf2::native {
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
  kSettingsCheckCosmetics, kSettingsButtonReset, kSettingsButtonApply,
  kSettingsButtonClose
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
    state.bulletTracerCheck, state.cosmeticsCheck, state.hintLabel,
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
    persistent.cosmeticsGiven = true;
    if (bindings.cosmetics) *bindings.cosmetics = checked;
    if (bindings.onCosmeticsChanged) bindings.onCosmeticsChanged(checked);
    keyName = "cosmetics";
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
      state->cosmeticsCheck, state->resetButton, state->applyButton,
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
    {kSettingsCheckCosmetics, state->cosmeticsCheck, features.cosmetics}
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
constexpr int kWorkspaceKills = 4514;
constexpr int kWorkspaceDamage = 4515;
constexpr int kWorkspaceTrails = 4516;
constexpr int kWorkspaceBullets = 4517;
constexpr int kWorkspaceVolume = 4518;
constexpr int kWorkspaceReset = 4519;
constexpr int kWorkspaceQualityLabel = 4520;
constexpr int kWorkspaceScaleLabel = 4521;
constexpr int kWorkspaceVolumeLabel = 4522;
constexpr int kWorkspaceShortcutLabel = 4523;
constexpr int kWorkspaceChordLabel = 4524;
constexpr int kWorkspacePath = 4525;
constexpr int kWorkspaceDetection = 4526;
constexpr const wchar_t* kPageNames[] = {L"画面", L"播放", L"显示", L"声音",
  L"快捷键", L"异常检测", L"路径与缓存"};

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
  int page = 0;
};

std::wstring shortcutLabel(const std::string& action) {
  if (action == "hud.broadcast") return L"转播 HUD";
  if (action == "playback.slower") return L"降低播放倍速";
  if (action == "playback.resetSpeed") return L"恢复 1× 播放";
  if (action == "playback.faster") return L"提高播放倍速";
  if (action == "hud.outline") return L"透视";
  if (action == "hud.overview") return L"小地图";
  if (action == "hud.toggle") return L"显示 HUD";
  if (action == "hud.preview") return L"HUD 预览";
  if (action == "hud.reset") return L"重置 HUD";
  if (action == "ui.matchStats") return L"对局数据";
  return std::wstring(action.begin(), action.end());
}

LRESULT CALLBACK shortcutEditorProc(HWND dialog, UINT message, WPARAM wp, LPARAM lp) {
  if (message == WM_NCCREATE) {
    const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lp);
    SetWindowLongPtrW(dialog, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
  }
  auto* editor = reinterpret_cast<ShortcutEditor*>(GetWindowLongPtrW(dialog, GWLP_USERDATA));
  if (!editor) return DefWindowProcW(dialog, message, wp, lp);
  const auto showPage = [&]() {
    const int page = editor->page;
    for (int i = 0; i < static_cast<int>(std::size(kPageNames)); ++i) {
      InvalidateRect(GetDlgItem(dialog, kWorkspacePage + i), nullptr, TRUE);
    }
    const int ids[][8] = {
      {kWorkspaceQualityLabel, kWorkspaceQuality, kWorkspaceScaleLabel, kWorkspaceScale, kWorkspaceVsync, kWorkspaceReset},
      {kWorkspaceKills},
      {kWorkspaceDamage, kWorkspaceTrails, kWorkspaceBullets, kFullscreenMinimap},
      {kWorkspaceVolumeLabel, kWorkspaceVolume},
      {kWorkspaceShortcutLabel, kShortcutActions, kWorkspaceChordLabel, kShortcutChord, kShortcutApply},
      {kWorkspaceDetection},
      {kWorkspacePath},
    };
    for (int i = 0; i < static_cast<int>(std::size(ids)); ++i) {
      for (const int id : ids[i]) {
        if (id != 0) ShowWindow(GetDlgItem(dialog, id), page == i ? SW_SHOW : SW_HIDE);
      }
    }
  };
  const auto refresh = [&]() {
    const LRESULT index = SendDlgItemMessageW(dialog, kShortcutActions, CB_GETCURSEL, 0, 0);
    if (index < 0 || static_cast<std::size_t>(index) >= editor->actions.size()) return;
    const auto& action = editor->actions[static_cast<std::size_t>(index)];
    const auto chord = formatChord(action.table->actionKey(action.id));
    SetDlgItemTextW(dialog, kShortcutChord, std::wstring(chord.begin(), chord.end()).c_str());
    SetDlgItemTextW(dialog, kShortcutStatus, L"按新快捷键，Esc 取消，Backspace 清空");
  };
  switch (message) {
  case WM_CREATE: {
    const UINT dpi = GetDpiForWindow(dialog);
    const auto px = [dpi](int dip) { return MulDiv(dip, dpi, 96); };
    const auto child = [&](DWORD ex, const wchar_t* type, const wchar_t* label, DWORD style,
                           int id, int x, int y, int w, int h) {
      const HWND control = CreateWindowExW(ex, type, label, WS_CHILD | WS_VISIBLE | style,
        px(x), px(y), px(w), px(h), dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
      if (control) SendMessageW(control, WM_SETFONT,
        reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
      return control;
    };
    for (int i = 0; i < static_cast<int>(std::size(kPageNames)); ++i) {
      child(0, L"BUTTON", kPageNames[i], WS_TABSTOP | BS_OWNERDRAW,
        kWorkspacePage + i, 0, 49 + i * 39, 150, 39);
    }
    const HWND search = child(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL,
      kWorkspaceSearch, 535, 9, 230, 28);
    SendMessageW(search, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"搜索设置…"));
    child(0, L"STATIC", L"设置", 0, 0, 16, 15, 150, 24);
    child(0, L"BUTTON", L"×", WS_TABSTOP | BS_OWNERDRAW, IDCANCEL, 777, 8, 34, 30);
    child(0, L"STATIC", L"画质", 0, kWorkspaceQualityLabel, 170, 70, 280, 26);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, kWorkspaceQuality, 584, 64, 216, 116);
    SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"默认画质"));
    SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"低配"));
    const auto* context = boundSettingsPanelContext();
    const auto render = editor->renderer ? editor->renderer->settings()
      : context ? context->persistent->render : RenderSettings{};
    SendDlgItemMessageW(dialog, kWorkspaceQuality, CB_SETCURSEL, render.preset == QualityPreset::LowMemory, 0);
    child(0, L"STATIC", L"渲染缩放 (%)", 0, kWorkspaceScaleLabel, 170, 125, 300, 26);
    child(WS_EX_CLIENTEDGE, L"EDIT", std::to_wstring(static_cast<int>(render.renderScale * 100.0f + 0.5f)).c_str(),
      WS_TABSTOP | ES_NUMBER, kWorkspaceScale, 584, 120, 100, 28);
    child(0, L"BUTTON", L"设置", WS_TABSTOP | BS_OWNERDRAW, kWorkspaceReset, 700, 120, 100, 28);
    child(0, L"BUTTON", L"垂直同步", WS_TABSTOP | BS_AUTOCHECKBOX, kWorkspaceVsync, 170, 177, 290, 30);
    child(0, L"BUTTON", L"时间轴只显示关注玩家的击杀", WS_TABSTOP | BS_AUTOCHECKBOX, kWorkspaceKills, 170, 65, 410, 30);
    child(0, L"BUTTON", L"伤害数字", WS_TABSTOP | BS_AUTOCHECKBOX, kWorkspaceDamage, 170, 65, 240, 30);
    child(0, L"BUTTON", L"飞行物轨迹", WS_TABSTOP | BS_AUTOCHECKBOX, kWorkspaceTrails, 170, 110, 240, 30);
    child(0, L"BUTTON", L"子弹轨迹", WS_TABSTOP | BS_AUTOCHECKBOX, kWorkspaceBullets, 170, 155, 240, 30);
    CheckDlgButton(dialog, kWorkspaceVsync, render.vsync ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dialog, kWorkspaceKills, render.workspaceFollowOnlyKills ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dialog, kWorkspaceDamage, render.showDamageNumbers ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dialog, kWorkspaceTrails, render.projectileTrajectory ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(dialog, kWorkspaceBullets, render.bulletTracer ? BST_CHECKED : BST_UNCHECKED);
    child(0, L"STATIC", L"音量 (0–100)", 0, kWorkspaceVolumeLabel, 170, 70, 275, 25);
    child(WS_EX_CLIENTEDGE, L"EDIT", std::to_wstring(editor->ui ? static_cast<int>(editor->ui->volume() * 100.0f + 0.5f) : 100).c_str(),
      WS_TABSTOP | ES_NUMBER, kWorkspaceVolume, 584, 64, 100, 28);
    child(0, L"STATIC", L"通过播放器的「分析结果」查看并逐条复查自动检测候选。",
      0, kWorkspaceDetection, 170, 68, 620, 52);
    const auto path = context ? context->persistent->tfRoot.wstring() : std::wstring{};
    child(0, L"STATIC", (L"TF2 目录\n" + path + L"\n\n配置文件\n" + settingsPath().wstring()).c_str(),
      0, kWorkspacePath, 170, 68, 620, 190);
    child(0, L"STATIC", L"操作", 0, kWorkspaceShortcutLabel, 170, 70, 120, 22);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
      kShortcutActions, 455, 64, 345, 285);
    child(0, L"STATIC", L"快捷键", 0, kWorkspaceChordLabel, 170, 126, 125, 22);
    child(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL,
      kShortcutChord, 455, 120, 345, 28);
    child(0, L"STATIC", L"", 0, kShortcutStatus, 16, 529, 650, 26);
    child(0, L"BUTTON", L"全屏左下角小地图", WS_TABSTOP | BS_AUTOCHECKBOX,
      kFullscreenMinimap, 170, 200, 400, 28);
    CheckDlgButton(dialog, kFullscreenMinimap, fullscreenMinimapPreference() ? BST_CHECKED : BST_UNCHECKED);
    child(0, L"BUTTON", L"保存", WS_TABSTOP | BS_OWNERDRAW, kShortcutApply, 700, 165, 100, 28);
    for (const auto& action : editor->actions) {
      SendDlgItemMessageW(dialog, kShortcutActions, CB_ADDSTRING, 0,
        reinterpret_cast<LPARAM>(action.label.c_str()));
    }
    SendDlgItemMessageW(dialog, kShortcutActions, CB_SETCURSEL, 0, 0);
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
    const UINT dpi = GetDpiForWindow(dialog);
    const auto px = [dpi](int dip) { return MulDiv(dip, dpi, 96); };
    const auto fill = [&](RECT rect, COLORREF color) {
      const HBRUSH brush = CreateSolidBrush(color);
      FillRect(dc, &rect, brush);
      DeleteObject(brush);
    };
    fill(client, RGB(39, 35, 32));
    fill(RECT{0, 0, client.right, px(44)}, RGB(50, 45, 41));
    fill(RECT{0, px(45), px(150), px(520)}, RGB(50, 45, 41));
    fill(RECT{0, px(44), client.right, px(45)}, RGB(79, 68, 60));
    fill(RECT{px(150), px(44), px(151), px(520)}, RGB(79, 68, 60));
    fill(RECT{0, px(520), client.right, px(521)}, RGB(79, 68, 60));
    EndPaint(dialog, &paint);
    return 0;
  }
  case WM_CTLCOLORSTATIC:
  case WM_CTLCOLORBTN:
  case WM_CTLCOLOREDIT:
  case WM_CTLCOLORLISTBOX: {
    const auto dc = reinterpret_cast<HDC>(wp);
    static const HBRUSH background = CreateSolidBrush(RGB(39, 35, 32));
    SetTextColor(dc, RGB(242, 229, 208));
    SetBkColor(dc, RGB(39, 35, 32));
    if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN) SetBkMode(dc, TRANSPARENT);
    return reinterpret_cast<LRESULT>(background);
  }
  case WM_DRAWITEM: {
    const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
    if (item.CtlType != ODT_BUTTON) break;
    const bool pageButton = item.CtlID >= kWorkspacePage && item.CtlID < kWorkspacePage + std::size(kPageNames);
    const bool active = pageButton && static_cast<int>(item.CtlID) == kWorkspacePage + editor->page;
    const HBRUSH background = CreateSolidBrush(active ? RGB(39, 35, 32) : RGB(61, 52, 46));
    FillRect(item.hDC, &item.rcItem, background);
    DeleteObject(background);
    if (active) {
      RECT accent = item.rcItem;
      accent.right = accent.left + MulDiv(3, GetDpiForWindow(dialog), 96);
      const HBRUSH orange = CreateSolidBrush(RGB(201, 109, 56));
      FillRect(item.hDC, &accent, orange);
      DeleteObject(orange);
    }
    RECT textRect = item.rcItem;
    textRect.left += pageButton ? MulDiv(16, GetDpiForWindow(dialog), 96) : 0;
    wchar_t caption[96]{};
    GetWindowTextW(item.hwndItem, caption, static_cast<int>(std::size(caption)));
    SetBkMode(item.hDC, TRANSPARENT);
    SetTextColor(item.hDC, RGB(242, 229, 208));
    DrawTextW(item.hDC, caption, -1, &textRect, DT_SINGLELINE | DT_VCENTER | (pageButton ? DT_LEFT : DT_CENTER));
    if (item.itemState & ODS_FOCUS) DrawFocusRect(item.hDC, &item.rcItem);
    return TRUE;
  }
  case WM_COMMAND:
    if (LOWORD(wp) >= kWorkspacePage && LOWORD(wp) < kWorkspacePage + std::size(kPageNames)) {
      editor->page = LOWORD(wp) - kWorkspacePage;
      showPage();
      return 0;
    }
    if (LOWORD(wp) == kWorkspaceSearch && HIWORD(wp) == EN_CHANGE) {
      wchar_t query[80]{};
      GetDlgItemTextW(dialog, kWorkspaceSearch, query, static_cast<int>(std::size(query)));
      if (query[0] == 0) return 0;
      constexpr const wchar_t* terms[] = {L"画面 画质 分辨率 缩放 垂直同步", L"播放 倍速 跟随 击杀",
        L"显示 伤害 子弹 轨迹 飞行物 小地图", L"声音 音量", L"快捷键 按键 A S D",
        L"异常 检测", L"路径 缓存 目录"};
      for (int i = 0; i < static_cast<int>(std::size(terms)); ++i) {
        if (std::wcsstr(terms[i], query)) { editor->page = i; showPage(); break; }
      }
      return 0;
    }
    if (LOWORD(wp) == kWorkspaceVolume && HIWORD(wp) == EN_KILLFOCUS && editor->ui) {
      BOOL valid = FALSE;
      const UINT volume = GetDlgItemInt(dialog, kWorkspaceVolume, &valid, FALSE);
      if (valid) editor->ui->setVolume((std::min)(volume, 100u) / 100.0f);
      SetDlgItemInt(dialog, kWorkspaceVolume,
        static_cast<UINT>(editor->ui->volume() * 100.0f + 0.5f), FALSE);
      return 0;
    }
    if (const int id = LOWORD(wp);
        (id == kWorkspaceQuality && HIWORD(wp) == CBN_SELCHANGE)
        || (id == kWorkspaceReset && HIWORD(wp) == BN_CLICKED)
        || ((id == kWorkspaceVsync || id == kWorkspaceKills || id == kWorkspaceDamage
          || id == kWorkspaceTrails || id == kWorkspaceBullets) && HIWORD(wp) == BN_CLICKED)) {
      if (auto* context = boundSettingsPanelContext()) {
        auto updated = *context->persistent;
        auto render = editor->renderer ? editor->renderer->settings() : updated.render;
        const bool checked = IsDlgButtonChecked(dialog, id) == BST_CHECKED;
        if (id == kWorkspaceQuality) {
          const bool low = SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0) == 1;
          render.preset = low ? QualityPreset::LowMemory : QualityPreset::Performance;
          render.renderScale = low ? 0.75f : 1.0f;
          render.textureAtlasMax = low ? 128 : 512;
          render.textureMipBias = low ? 3 : 2;
          updated.textureMipBiasGiven = true;
          updated.textureAtlasMaxGiven = true;
          SetDlgItemInt(dialog, kWorkspaceScale, low ? 75 : 100, FALSE);
        }
        if (id == kWorkspaceReset) {
          BOOL valid = FALSE;
          const UINT scale = GetDlgItemInt(dialog, kWorkspaceScale, &valid, FALSE);
          if (valid) render.renderScale = std::clamp(scale, 50u, 100u) / 100.0f;
          SetDlgItemInt(dialog, kWorkspaceScale, static_cast<UINT>(render.renderScale * 100.0f + 0.5f), FALSE);
        }
        if (id == kWorkspaceVsync) render.vsync = checked;
        if (id == kWorkspaceKills) render.workspaceFollowOnlyKills = checked;
        if (id == kWorkspaceDamage) render.showDamageNumbers = checked;
        if (id == kWorkspaceTrails) render.projectileTrajectory = checked;
        if (id == kWorkspaceBullets) {
          render.bulletTracer = checked;
          updated.features.bulletTracer = checked;
          updated.bulletTracerGiven = true;
        }
        updated.render = render;
        if (saveSettings(updated)) {
          *context->persistent = std::move(updated);
          if (editor->renderer) editor->renderer->setSettings(render);
          if (id == kWorkspaceBullets && context->bindings.bulletTracer) *context->bindings.bulletTracer = checked;
          SetDlgItemTextW(dialog, kShortcutStatus, L"已保存");
        } else {
          SetDlgItemTextW(dialog, kShortcutStatus, L"无法保存设置");
        }
      }
      return 0;
    }
    if (LOWORD(wp) == IDCANCEL) { DestroyWindow(dialog); return 0; }
    if (LOWORD(wp) == kFullscreenMinimap && HIWORD(wp) == BN_CLICKED) {
      const bool enabled = IsDlgButtonChecked(dialog, kFullscreenMinimap) == BST_CHECKED;
      const auto path = settingsPath();
      if (WritePrivateProfileStringW(L"display", L"fullscreenMinimap", enabled ? L"1" : L"0",
          path.c_str())) {
        fullscreenMinimapPreference() = enabled;
      } else {
        CheckDlgButton(dialog, kFullscreenMinimap,
          fullscreenMinimapPreference() ? BST_CHECKED : BST_UNCHECKED);
        SetDlgItemTextW(dialog, kShortcutStatus, L"无法写入小地图设置");
      }
      return 0;
    }
    if (LOWORD(wp) == kShortcutActions && HIWORD(wp) == CBN_SELCHANGE) {
      refresh();
      return 0;
    }
    if (LOWORD(wp) == kShortcutApply) {
      const LRESULT index = SendDlgItemMessageW(dialog, kShortcutActions, CB_GETCURSEL, 0, 0);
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
        SetDlgItemTextW(dialog, kShortcutStatus, L"无法识别这个快捷键");
        return 0;
      }
      const bool unchanged = action.table->actionKey(action.id) == chord;
      if (chord.bound() && !unchanged) {
        const bool hardReserved = chord.vk == VK_ESCAPE || chord.vk == VK_F11
          || chord.vk == VK_F12 || (chord.alt && chord.vk == VK_RETURN)
          || (chord.ctrl && !chord.alt && !chord.shift
            && (chord.vk == VK_OEM_COMMA || chord.vk == 'O'));
        if (hardReserved) {
          SetDlgItemTextW(dialog, kShortcutStatus, L"这是软件保留的快捷键");
          return 0;
        }
        for (const auto& other : editor->actions) {
          if (&other != &action && other.table->actionKey(other.id) == chord) {
            SetDlgItemTextW(dialog, kShortcutStatus, (L"快捷键已用于 " + other.label).c_str());
            return 0;
          }
        }
      }
      auto updated = *action.table;
      if (!unchanged && !updated.set(action.id, chord)) {
        SetDlgItemTextW(dialog, kShortcutStatus, L"快捷键已占用");
        return 0;
      }
      if (!updated.saveToSettings(settingsPath())) {
        SetDlgItemTextW(dialog, kShortcutStatus, L"无法写入快捷键设置");
        return 0;
      }
      *action.table = std::move(updated);
      refresh();
      SetDlgItemTextW(dialog, kShortcutStatus, L"快捷键已保存");
      return 0;
    }
    break;
  case WM_CLOSE:
    DestroyWindow(dialog);
    return 0;
  default:
    break;
  }
  return DefWindowProcW(dialog, message, wp, lp);
}
} // namespace

bool fullscreenMinimapEnabled() { return fullscreenMinimapPreference(); }

bool openShortcutSettings(HWND owner, KeyBindTable& display, KeyBindTable& camera,
                          Renderer* renderer, NativeUiController* ui) {
  ShortcutEditor editor;
  editor.renderer = renderer;
  editor.ui = ui;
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
  RECT bounds{0, 0, MulDiv(820, dpi, 96), MulDiv(560, dpi, 96)};
  AdjustWindowRectExForDpi(&bounds, style, FALSE, WS_EX_DLGMODALFRAME, dpi);
  RECT parent{};
  GetWindowRect(owner, &parent);
  const int width = bounds.right - bounds.left;
  const int height = bounds.bottom - bounds.top;
  const HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME, className, L"设置", style,
    parent.left + (parent.right - parent.left - width) / 2,
    parent.top + (parent.bottom - parent.top - height) / 2, width, height,
    owner, nullptr, instance, &editor);
  if (!dialog) return false;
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
          SendMessageW(dialog, WM_COMMAND, MAKEWPARAM(kShortcutActions, CBN_SELCHANGE), 0);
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
        DestroyWindow(dialog);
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

} // namespace tf2::native
