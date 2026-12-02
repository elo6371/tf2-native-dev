#include "settings_panel.h"

#include <algorithm>
#include <cstring>

namespace tf2::native {
namespace {

constexpr wchar_t kSettingsDialogClass[] = L"TF2DemoPlayerSettingsDialog";
HWND g_activeSettingsDialog = nullptr;
SettingsPanelContext g_boundContext{};

struct SettingsDialogState {
  SettingsPanelContext* context = nullptr;
  HFONT font = nullptr;
  bool closed = false;
  HWND titleLabel = nullptr;
  HWND firstPersonCheck = nullptr;
  HWND switchAnimCheck = nullptr;
  HWND bulletTracerCheck = nullptr;
  HWND cosmeticsCheck = nullptr;
  HWND hintLabel = nullptr;
  HWND closeButton = nullptr;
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
    state.closeButton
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

LRESULT CALLBACK settingsDialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  SettingsDialogState* state = reinterpret_cast<SettingsDialogState*>(
    GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (message) {
  case WM_CREATE: {
    const CREATESTRUCTW* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
    state = create ? static_cast<SettingsDialogState*>(create->lpCreateParams) : nullptr;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    if (!state) return -1;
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
    state->hintLabel = make(L"STATIC", L"Changes apply immediately and save to settings.ini",
      SS_LEFT, kSettingsLabelHint, plan.hint);
    state->closeButton = make(L"BUTTON", L"Close",
      BS_DEFPUSHBUTTON | WS_TABSTOP, kSettingsButtonClose, plan.closeButton);
    state->font = createDialogFont(dpi);
    applyFontToControls(*state, state->font);
    syncCheckboxesFromState(*state);
    return 0;
  }
  case WM_COMMAND: {
    if (!state) break;
    const int id = LOWORD(wParam);
    const int notification = HIWORD(wParam);
    if (notification == BN_CLICKED) {
      if (id == kSettingsButtonClose || id == IDCANCEL) {
        state->closed = true;
        DestroyWindow(hwnd);
        return 0;
      }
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
    if (wParam == VK_ESCAPE) {
      if (state) state->closed = true;
      DestroyWindow(hwnd);
      return 0;
    }
    break;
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
    if (state) state->closed = true;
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
  plan.clientHeight = y + buttonHeight + margin;
  plan.valid = plan.clientWidth > 0 && plan.clientHeight > 0 && rowWidth > 0;
  return plan;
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

bool isSettingsPanelOpenHotkey(WPARAM wParam, LPARAM lParam) {
  if ((lParam & (1u << 30)) != 0u) return false;
  if (wParam != VK_OEM_COMMA) return false;
  const bool control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
  const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  return control && !alt && !shift;
}

} // namespace tf2::native
