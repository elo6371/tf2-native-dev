// d2d_shell_probe -- Direct2D startup shell, step 2 (owner 2026-12-03).
//
//   d2d_shell_probe --self-test
//     Asserts the pure contract: layout at 96/144/192 DPI, palette mapping,
//     recent-list model, status/view text, hit testing and mode gating. No
//     device, no window, no files.
//
//   d2d_shell_probe --smoke
//     Creates a hidden window and a D3D11/DXGI swap chain, binds D2D through the
//     same runtime the product uses, draws one startup frame and Presents it.
//     Exit 0 only when one frame was composed and no draw error was recorded.
//
// Exit: 0 = every requested arm passed, 1 = a reading failed.

#include "ui_d2d.h"

#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

using tf2::native::StartupHitKind;
using tf2::native::StartupLayout;
using tf2::native::StartupView;
using tf2::native::UiPalette;
using tf2::native::UiRectF;

std::uint32_t g_checks = 0;
std::uint32_t g_failures = 0;

void check(bool ok, const char* what) {
  ++g_checks;
  if (!ok) {
    ++g_failures;
    std::cerr << "FAIL " << what << "\n";
  }
}

// Not named `near`: minwindef.h defines that as an empty legacy macro (the same
// trap main.cpp documents around pose_upright.h).
bool almostEqual(float left, float right, float epsilon = 0.01f) {
  return std::fabs(left - right) <= epsilon;
}

bool noOverlap(const UiRectF& left, const UiRectF& right) {
  return left.right() <= right.x + 0.01f || right.right() <= left.x + 0.01f
    || left.bottom() <= right.y + 0.01f || right.bottom() <= left.y + 0.01f;
}

std::filesystem::path executablePath() {
  wchar_t buffer[MAX_PATH]{};
  const DWORD length = GetModuleFileNameW(nullptr, buffer,
    static_cast<DWORD>(std::size(buffer)));
  if (length == 0u || length >= static_cast<DWORD>(std::size(buffer))) return {};
  return std::filesystem::path(buffer);
}

void checkPalette() {
  struct Entry { UiPalette token; std::uint32_t rgb; const char* name; };
  const Entry entries[] = {
    {UiPalette::Background, 0x2B2725u, "background #2B2725"},
    {UiPalette::Panel, 0x36302Cu, "panel #36302C"},
    {UiPalette::Highlight, 0x463E38u, "highlight #463E38"},
    {UiPalette::Text, 0xEBE2CAu, "text #EBE2CA"},
    {UiPalette::Red, 0xBD3B3Bu, "red #BD3B3B"},
    {UiPalette::Blu, 0x5B7A8Cu, "blu #5B7A8C"},
    {UiPalette::Accent, 0xCF6A32u, "accent #CF6A32"},
    {UiPalette::Bad, 0xFF4B3Eu, "bad #FF4B3E"},
  };
  for (const Entry& entry : entries) {
    check(tf2::native::uiPaletteRgb(entry.token) == entry.rgb, entry.name);
    const tf2::native::UiColor colour = tf2::native::uiPaletteColor(entry.token);
    check(colour.rgb() == entry.rgb, "palette colour round-trips to its hex");
    check(almostEqual(colour.a, 1.0f), "palette alpha is opaque");
  }
}

void checkLayout() {
  const unsigned dpis[] = {96u, 144u, 192u};
  for (const unsigned dpi : dpis) {
    const float scale = static_cast<float>(dpi) / 96.0f;
    const unsigned width = static_cast<unsigned>(std::ceil(940.0f * scale));
    const unsigned height = static_cast<unsigned>(std::ceil(640.0f * scale));
    const StartupLayout layout = tf2::native::computeStartupLayout(width, height,
      scale, 5u);
    check(layout.valid, "layout is valid for every DPI");
    check(almostEqual(layout.scale, scale), "layout uses the requested DPI scale");
    check(almostEqual(layout.background.w, static_cast<float>(width)),
      "background covers the client width");
    check(almostEqual(layout.background.h, static_cast<float>(height)),
      "background covers the client height");
    check(almostEqual(layout.leftColumn.w, 440.0f * scale), "left column is 440 logical");
    check(almostEqual(layout.rightColumn.w, 428.0f * scale), "right column is 428 logical");
    check(layout.recentRows.size() == 5u, "one list row per model row");

    check(layout.brand.inside(layout.background), "brand inside the client");
    check(layout.tagline.inside(layout.background), "tagline inside the client");
    check(layout.dropZone.inside(layout.leftColumn), "drop zone inside the left column");
    check(layout.openButton.inside(layout.dropZone), "open button inside the drop zone");
    check(layout.recentLabel.inside(layout.leftColumn), "recent label inside the left column");
    check(layout.recentList.inside(layout.leftColumn), "recent list inside the left column");
    check(layout.selectedTitle.inside(layout.rightColumn), "title inside the right column");
    check(layout.statusPanel.inside(layout.rightColumn), "status inside the right column");
    check(layout.progressBar.inside(layout.statusPanel), "progress inside the status panel");
    check(layout.anomalyPanel.inside(layout.rightColumn), "anomaly panel inside the right column");
    check(layout.footer.inside(layout.background), "footer inside the client");
    check(layout.leftColumn.right() <= layout.rightColumn.x,
      "left and right columns do not overlap");
    check(layout.brand.bottom() <= layout.leftColumn.y,
      "header does not overlap the content");

    for (std::size_t index = 0; index < layout.recentRows.size(); ++index) {
      check(layout.recentRows[index].inside(layout.recentList),
        "every recent row is inside the list");
      if (index > 0) {
        check(noOverlap(layout.recentRows[index - 1], layout.recentRows[index]),
          "recent rows do not overlap");
      }
    }
    check(noOverlap(layout.dropZone, layout.recentLabel),
      "drop zone and recent label do not overlap");
    check(noOverlap(layout.recentLabel, layout.recentList),
      "recent label and list do not overlap");
    check(noOverlap(layout.recentList, layout.footer),
      "recent list and footer do not overlap");
    check(noOverlap(layout.selectedTitle, layout.statusPanel),
      "title and status do not overlap");
    check(noOverlap(layout.statusPanel, layout.anomalyPanel),
      "status and anomaly panel do not overlap");
    check(noOverlap(layout.anomalyPanel, layout.footer),
      "anomaly panel and footer do not overlap");
  }
}

void checkRecentModel() {
  const std::filesystem::path exe = executablePath();
  check(!exe.empty(), "the probe can name its own executable");
  std::vector<std::filesystem::path> paths;
  paths.push_back(exe);
  for (int index = 1; index < 10; ++index) {
    paths.push_back(std::filesystem::path(L"D:/no/such/recent")
      / (L"recent" + std::to_wstring(index) + L".dem"));
  }
  const auto rows = tf2::native::buildStartupRecentRows(paths, 8u);
  check(rows.size() == 8u, "recent model is capped at eight rows");
  check(rows[0].name == exe.filename().wstring(), "row name is the file name");
  check(rows[0].exists, "an existing file is marked as existing");
  check(rows[0].status == L"未分析", "a file with no cache is marked not analysed");
  check(!rows[1].exists, "a missing file is marked missing");
  check(rows[1].status == L"文件缺失", "a missing file says so");
  check(!rows[1].detail.empty(), "a row carries its directory");

  const auto empty = tf2::native::buildStartupRecentRows({}, 8u);
  check(empty.empty(), "an empty recent list yields no rows");
}

void checkStatusAndView() {
  tf2::native::UiSnapshot opening;
  opening.screen = tf2::native::UiScreen::Opening;
  opening.importStatus = tf2::native::ImportStatus::Idle;
  const auto idle = tf2::native::buildStartupStatus(opening);
  check(!idle.phase.empty(), "idle status has a phase line");
  check(!idle.active, "idle status is not active");

  opening.importStatus = tf2::native::ImportStatus::Indexing;
  opening.importProgress = 50u;
  const auto running = tf2::native::buildStartupStatus(opening);
  check(running.active, "indexing status is active");
  check(almostEqual(running.progress, 0.5f), "indexing progress is the controller's percentage");
  check(running.phase == L"正在分析", "indexing phase is the analysis phase");

  tf2::native::UiSnapshot review;
  review.screen = tf2::native::UiScreen::ImportReview;
  review.mapName = "koth_bagel_rc13";
  review.recordingType = "SourceTV";
  review.ticks = 120000;
  review.durationSeconds = 1800.0f;
  review.demoPath = L"D:/demos/koth_bagel_rc13.dem";
  review.recentDemos = {L"D:/demos/koth_bagel_rc13.dem"};
  review.motionAnalysis.valid = true;
  review.motionAnalysis.stalls = 9;
  review.motionAnalysis.teleports = 5;
  review.motionAnalysis.sharpTurns = 6;
  const auto complete = tf2::native::buildStartupStatus(review);
  check(complete.complete, "import review status is complete");
  check(almostEqual(complete.progress, 1.0f), "complete progress is one");

  const StartupView view = tf2::native::buildStartupView(review, 7);
  check(view.recent.size() == 1u, "view copies the snapshot's recent list");
  check(view.recent[0].analyzed, "the open demo is marked analysed when a scan ran");
  check(view.selectedRecent == 0, "an out-of-range selection clamps to the last row");
  check(view.selectedTitle == L"koth_bagel_rc13", "the selected title is the map name");
  check(view.mapLine.find(L"koth_bagel_rc13") != std::wstring::npos,
    "the map line carries the map name");
  check(view.lengthLine.find(L"120000") != std::wstring::npos,
    "the length line carries the tick count");
  check(view.hasAnalysis, "view exposes the analysis reading");
  check(view.anomalySummary.find(L"卡顿 9") != std::wstring::npos,
    "the anomaly summary counts stalls");
  check(view.anomalySummary.find(L"瞬移 5") != std::wstring::npos,
    "the anomaly summary counts teleports");

  tf2::native::UiSnapshot failed;
  failed.screen = tf2::native::UiScreen::Error;
  failed.error = "cannot open demo";
  const auto error = tf2::native::buildStartupStatus(failed);
  check(!error.error.empty(), "an error screen carries its error text");
}

void checkHitTesting() {
  const StartupLayout layout = tf2::native::computeStartupLayout(940u, 640u, 1.0f,
    5u);
  check(layout.valid, "hit-test layout is valid");
  const auto centre = [](const UiRectF& rect) {
    return std::pair<float, float>(rect.x + rect.w * 0.5f, rect.y + rect.h * 0.5f);
  };
  {
    const auto point = centre(layout.openButton);
    const auto hit = tf2::native::hitTestStartup(layout, 5u, point.first, point.second);
    check(hit.kind == StartupHitKind::OpenButton, "open button hit");
  }
  {
    const auto point = centre(layout.recentRows[2]);
    const auto hit = tf2::native::hitTestStartup(layout, 5u, point.first, point.second);
    check(hit.kind == StartupHitKind::RecentRow && hit.index == 2, "recent row hit");
  }
  {
    const auto point = centre(layout.dropZone);
    const auto hit = tf2::native::hitTestStartup(layout, 5u, point.first, point.second);
    check(hit.kind == StartupHitKind::DropZone, "drop zone hit");
  }
  {
    const auto point = centre(layout.statusPanel);
    const auto hit = tf2::native::hitTestStartup(layout, 5u, point.first, point.second);
    check(hit.kind == StartupHitKind::StatusPanel, "status panel hit");
  }
  {
    const auto point = centre(layout.anomalyPanel);
    const auto hit = tf2::native::hitTestStartup(layout, 5u, point.first, point.second);
    check(hit.kind == StartupHitKind::AnomalyPanel, "anomaly panel hit");
  }
  {
    const auto hit = tf2::native::hitTestStartup(layout, 5u, -1.0f, -1.0f);
    check(hit.kind == StartupHitKind::None, "outside the client is no hit");
  }
}

void checkModeGating() {
  const auto defaultMode = tf2::native::resolveShellMode({});
  check(defaultMode.valid, "default mode is valid");
  check(defaultMode.mode == tf2::native::ShellMode::LegacyWin32,
    "default mode is the existing Win32 shell");
  check(std::string(defaultMode.reason) == "default", "default reason is named");

  const auto d2d = tf2::native::resolveShellMode({true, false, false, false});
  check(d2d.valid && d2d.mode == tf2::native::ShellMode::D2D, "--ui-shell-d2d on selects D2D");
  check(std::string(tf2::native::shellModeName(d2d.mode)) == "d2d", "mode name is d2d");

  const auto off = tf2::native::resolveShellMode({false, false, false, false});
  check(off.mode == tf2::native::ShellMode::LegacyWin32, "--ui-shell-d2d off leaves the default");

  const auto legacy = tf2::native::resolveShellMode({false, true, false, false});
  check(legacy.valid && legacy.mode == tf2::native::ShellMode::LegacyWin32,
    "--ui-shell-legacy selects the Win32 shell");
  check(std::string(legacy.reason) == "legacy", "legacy reason is named");

  const auto conflict = tf2::native::resolveShellMode({true, true, false, false});
  check(!conflict.valid, "d2d and legacy together are refused");

  const auto hidden = tf2::native::resolveShellMode({true, false, true, false});
  check(hidden.valid && hidden.mode == tf2::native::ShellMode::LegacyWin32,
    "--hidden-window keeps the scripted legacy path");
  check(std::string(hidden.reason) == "scripted", "scripted reason is named");

  const auto capture = tf2::native::resolveShellMode({true, false, false, true});
  check(capture.valid && capture.mode == tf2::native::ShellMode::LegacyWin32,
    "--capture-* keeps the scripted legacy path");
}

// ---------------------------------------------------------------------------
// Smoke: a hidden window, one frame, one Present.
// ---------------------------------------------------------------------------
tf2::native::UiSnapshot g_smokeSnapshot;

tf2::native::UiSnapshot smokeSnapshot(void*) {
  return g_smokeSnapshot;
}

void smokeOpenFile(void*) {}
void smokeOpenRecent(void*, std::size_t) {}
void smokeCancelImport(void*) {}
void smokeCloseWindow(void*) {}

LRESULT CALLBACK smokeWindowProc(HWND window, UINT message, WPARAM wParam,
    LPARAM lParam) {
  return DefWindowProcW(window, message, wParam, lParam);
}

bool runSmoke(const std::wstring& tfRoot) {
  const HINSTANCE instance = GetModuleHandleW(nullptr);
  const wchar_t* className = L"TF2D2DShellProbeWindow";
  WNDCLASSW windowClass{};
  windowClass.hInstance = instance;
  windowClass.lpfnWndProc = smokeWindowProc;
  windowClass.lpszClassName = className;
  windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  if (!RegisterClassW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
    std::cerr << "FAIL smoke: RegisterClassW\n";
    ++g_failures;
    return false;
  }
  HWND window = CreateWindowExW(0, className, L"d2d-shell-probe",
    WS_OVERLAPPEDWINDOW, 0, 0, 960, 680, nullptr, nullptr, instance, nullptr);
  if (!window) {
    std::cerr << "FAIL smoke: CreateWindowExW\n";
    ++g_failures;
    return false;
  }

  RECT client{};
  GetClientRect(window, &client);
  const unsigned width = static_cast<unsigned>(client.right > 0 ? client.right : 940);
  const unsigned height = static_cast<unsigned>(client.bottom > 0 ? client.bottom : 640);

  DXGI_SWAP_CHAIN_DESC desc{};
  desc.BufferCount = 2;
  desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.OutputWindow = window;
  desc.SampleDesc.Count = 1;
  desc.Windowed = TRUE;
  desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0};
  Microsoft::WRL::ComPtr<ID3D11Device> device;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
  Microsoft::WRL::ComPtr<IDXGISwapChain> swapChain;
  // Direct2D interop requires BGRA support on the shared device.
  const UINT deviceFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
  HRESULT result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE,
    nullptr, deviceFlags, levels, static_cast<UINT>(std::size(levels)),
    D3D11_SDK_VERSION, &desc, swapChain.GetAddressOf(), device.GetAddressOf(),
    nullptr, context.GetAddressOf());
  if (FAILED(result)) {
    result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP,
      nullptr, deviceFlags, levels, static_cast<UINT>(std::size(levels)),
      D3D11_SDK_VERSION, &desc, swapChain.GetAddressOf(), device.GetAddressOf(),
      nullptr, context.GetAddressOf());
  }
  if (FAILED(result) || !device || !context || !swapChain) {
    std::cerr << "FAIL smoke: D3D11CreateDeviceAndSwapChain\n";
    ++g_failures;
    DestroyWindow(window);
    return false;
  }

  g_smokeSnapshot = tf2::native::UiSnapshot{};
  g_smokeSnapshot.screen = tf2::native::UiScreen::Opening;
  g_smokeSnapshot.importStatus = tf2::native::ImportStatus::Idle;
  g_smokeSnapshot.tfRoot = tfRoot;
  g_smokeSnapshot.tfRootAvailable = !tfRoot.empty();
  g_smokeSnapshot.clientWidth = width;
  g_smokeSnapshot.clientHeight = height;
  g_smokeSnapshot.recentDemos = {L"D:/demos/one.dem", L"D:/demos/two.dem"};

  tf2::native::D2dRuntimeCallbacks callbacks;
  callbacks.user = nullptr;
  callbacks.snapshot = &smokeSnapshot;
  callbacks.openFile = &smokeOpenFile;
  callbacks.openRecent = &smokeOpenRecent;
  callbacks.cancelImport = &smokeCancelImport;
  callbacks.closeWindow = &smokeCloseWindow;

  tf2::native::D2dShellRuntime runtime;
  check(runtime.enable(callbacks, window), "runtime enables");
  runtime.render(device.Get(), context.Get(), swapChain.Get(), width, height);
  if (!runtime.lastError().empty()) {
    std::wcerr << L"smoke lastError=" << runtime.lastError() << L"\n";
  }
  check(runtime.frameCount() == 1u, "smoke composed exactly one frame");
  check(runtime.lastError().empty(), "smoke frame has no draw error");
  check(runtime.handleMessage(window, WM_MOUSEMOVE, 0,
      MAKELPARAM(20, 20)), "startup chrome consumes mouse move");
  const HRESULT present = swapChain->Present(0, 0);
  check(SUCCEEDED(present), "smoke frame presents");
  runtime.disable();
  DestroyWindow(window);
  return g_failures == 0u;
}

std::wstring defaultTfRoot() {
  const std::filesystem::path candidate =
    L"D:/SteamLibrary/steamapps/common/Team Fortress 2/tf";
  std::error_code error;
  return std::filesystem::exists(candidate, error)
    ? candidate.wstring() : std::wstring();
}

}  // namespace

int main(int argc, char** argv) {
  bool selfTest = true;
  bool smoke = false;
  std::wstring tfRoot;
  for (int index = 1; index < argc; ++index) {
    const std::string argument = argv[index];
    if (argument == "--self-test") {
      selfTest = true;
    } else if (argument == "--smoke") {
      smoke = true;
      selfTest = false;
    } else if (argument == "--tf-root" && index + 1 < argc) {
      const std::string narrow = argv[++index];
      const int length = MultiByteToWideChar(CP_UTF8, 0, narrow.c_str(), -1,
        nullptr, 0);
      if (length > 1) {
        std::wstring wide(static_cast<std::size_t>(length), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, narrow.c_str(), -1, wide.data(), length);
        wide.resize(static_cast<std::size_t>(length - 1));
        tfRoot = wide;
      }
    } else {
      std::cerr << "unknown argument: " << argument << "\n";
      return 2;
    }
  }
  if (tfRoot.empty()) tfRoot = defaultTfRoot();

  if (selfTest) {
    checkPalette();
    checkLayout();
    checkRecentModel();
    checkStatusAndView();
    checkHitTesting();
    checkModeGating();
    if (g_failures == 0u) {
      std::cout << "SELFTEST=PASS checks=" << g_checks << "\n";
    }
  }
  if (smoke) {
    runSmoke(tfRoot);
    if (g_failures == 0u) {
      std::cout << "SMOKE=PASS checks=" << g_checks << " frame=1\n";
    }
  }
  if (g_failures != 0u) {
    std::cout << "D2D-SHELL=FAIL failures=" << g_failures
      << " checks=" << g_checks << "\n";
    return 1;
  }
  return 0;
}
