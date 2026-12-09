#include "settings_panel.h"
#include "keybinds.h"

#include <algorithm>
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
};

std::wstring shortcutLabel(const std::string& action) {
  if (action == "hud.broadcast") return L"转播 HUD";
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
  const auto refresh = [&]() {
    const LRESULT index = SendDlgItemMessageW(dialog, kShortcutActions, CB_GETCURSEL, 0, 0);
    if (index < 0 || static_cast<std::size_t>(index) >= editor->actions.size()) return;
    const auto& action = editor->actions[static_cast<std::size_t>(index)];
    const auto chord = formatChord(action.table->actionKey(action.id));
    SetDlgItemTextW(dialog, kShortcutChord, std::wstring(chord.begin(), chord.end()).c_str());
    SetDlgItemTextW(dialog, kShortcutStatus, L"例如 E、F8 或 Ctrl+Shift+H，留空可取消绑定");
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
    child(0, L"STATIC", L"操作", 0, 0, 16, 22, 66, 22);
    child(0, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
      kShortcutActions, 84, 18, 300, 260);
    child(0, L"STATIC", L"快捷键", 0, 0, 16, 64, 66, 22);
    child(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL,
      kShortcutChord, 84, 59, 300, 26);
    child(0, L"STATIC", L"", 0, kShortcutStatus, 16, 98, 366, 24);
    child(0, L"BUTTON", L"全屏左下角小地图", WS_TABSTOP | BS_AUTOCHECKBOX,
      kFullscreenMinimap, 16, 136, 194, 28);
    CheckDlgButton(dialog, kFullscreenMinimap, fullscreenMinimapPreference() ? BST_CHECKED : BST_UNCHECKED);
    child(0, L"BUTTON", L"保存", WS_TABSTOP | BS_PUSHBUTTON, kShortcutApply, 216, 136, 80, 28);
    child(0, L"BUTTON", L"关闭", WS_TABSTOP | BS_PUSHBUTTON, IDCANCEL, 304, 136, 80, 28);
    for (const auto& action : editor->actions) {
      SendDlgItemMessageW(dialog, kShortcutActions, CB_ADDSTRING, 0,
        reinterpret_cast<LPARAM>(action.label.c_str()));
    }
    SendDlgItemMessageW(dialog, kShortcutActions, CB_SETCURSEL, 0, 0);
    SendDlgItemMessageW(dialog, kShortcutChord, EM_SETLIMITTEXT, 40, 0);
    refresh();
    return 0;
  }
  case WM_COMMAND:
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

bool openShortcutSettings(HWND owner, KeyBindTable& display, KeyBindTable& camera) {
  ShortcutEditor editor;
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
  type.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
  type.lpszClassName = className;
  if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
  const UINT dpi = owner ? GetDpiForWindow(owner) : 96u;
  constexpr DWORD style = WS_CAPTION | WS_SYSMENU;
  RECT bounds{0, 0, MulDiv(400, dpi, 96), MulDiv(180, dpi, 96)};
  AdjustWindowRectExForDpi(&bounds, style, FALSE, WS_EX_DLGMODALFRAME, dpi);
  RECT parent{};
  GetWindowRect(owner, &parent);
  const int width = bounds.right - bounds.left;
  const int height = bounds.bottom - bounds.top;
  const HWND dialog = CreateWindowExW(WS_EX_DLGMODALFRAME, className, L"设置 · 显示与快捷键", style,
    parent.left + (parent.right - parent.left - width) / 2,
    parent.top + (parent.bottom - parent.top - height) / 2, width, height,
    owner, nullptr, instance, &editor);
  if (!dialog) return false;
  const bool ownerEnabled = owner && IsWindowEnabled(owner);
  if (ownerEnabled) EnableWindow(owner, FALSE);
  ShowWindow(dialog, SW_SHOW);
  SetFocus(GetDlgItem(dialog, kShortcutActions));
  MSG msg{};
  while (IsWindow(dialog)) {
    const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
    if (got <= 0) {
      DestroyWindow(dialog);
      if (got == 0) PostQuitMessage(static_cast<int>(msg.wParam));
      break;
    }
    if (msg.hwnd == dialog || IsChild(dialog, msg.hwnd)) {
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
