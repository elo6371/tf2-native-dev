#include "ui_shell_d2d.h"

namespace tf2::native {
namespace {

using Microsoft::WRL::ComPtr;

// The swap chain is created DPI-unaware relative to D2D (the product has no
// per-monitor DPI handling), so the bitmap target is declared at 96 DPI and one
// DIP is one back-buffer pixel. UI-11/UI-02 can rely on that: a 32 px menu bar
// is 32 pixels.
constexpr float kTargetDpi = 96.0f;

// D2D1_BITMAP_OPTIONS_TARGET: this bitmap is the destination of drawing.
// D2D1_BITMAP_OPTIONS_CANNOT_DRAW: a DXGI-surface bitmap cannot be an input, so
// refuse to pretend otherwise (the documented pairing for a swap-chain target).
constexpr D2D1_BITMAP_OPTIONS kTargetOptions = static_cast<D2D1_BITMAP_OPTIONS>(
    D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW);

}  // namespace

bool UiShellD2D::initialize(ID3D11Device* device) {
  shutdown();
  lastError_ = S_OK;
  if (device == nullptr) {
    lastError_ = E_POINTER;
    return false;
  }

  // ID2D1Factory1, not ID2D1Factory: CreateBitmapFromDxgiSurface and
  // CreateDevice live on the 1.1 interface.
  D2D1_FACTORY_OPTIONS factoryOptions{};
#if defined(_DEBUG)
  factoryOptions.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;
#endif
  HRESULT result = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                     __uuidof(ID2D1Factory1), &factoryOptions,
                                     reinterpret_cast<void**>(factory_.GetAddressOf()));
  if (FAILED(result)) {
    lastError_ = result;
    factory_.Reset();
    return false;
  }

  ComPtr<IDXGIDevice> dxgiDevice;
  result = device->QueryInterface(__uuidof(IDXGIDevice),
                                  reinterpret_cast<void**>(dxgiDevice.GetAddressOf()));
  if (FAILED(result)) {
    lastError_ = result;
    factory_.Reset();
    return false;
  }

  result = factory_->CreateDevice(dxgiDevice.Get(), device_.GetAddressOf());
  if (FAILED(result)) {
    lastError_ = result;
    dxgiDevice.Reset();
    factory_.Reset();
    return false;
  }

  result = device_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
                                        context_.GetAddressOf());
  if (FAILED(result)) {
    lastError_ = result;
    device_.Reset();
    factory_.Reset();
    return false;
  }
  return true;
}

void UiShellD2D::shutdown() {
  releaseTarget();
  context_.Reset();
  device_.Reset();
  factory_.Reset();
}

bool UiShellD2D::createTarget(IDXGISwapChain* swapChain) {
  lastError_ = S_OK;
  // No device means D2D is unavailable on this machine and there is nothing to
  // build; the renderer's D3D target still works and the shell stays off.
  if (context_ == nullptr) return false;
  if (swapChain == nullptr) {
    lastError_ = E_POINTER;
    return false;
  }
  // Defensive: a target left over from a previous buffer would keep the old
  // back buffer alive and the next ResizeBuffers would fail.
  releaseTarget();

  ComPtr<IDXGISurface> surface;
  HRESULT result = swapChain->GetBuffer(0, IID_PPV_ARGS(surface.GetAddressOf()));
  if (FAILED(result)) {
    lastError_ = result;
    return false;
  }
  DXGI_SURFACE_DESC surfaceDesc{};
  result = surface->GetDesc(&surfaceDesc);
  if (FAILED(result)) {
    lastError_ = result;
    return false;
  }

  // DXGI_FORMAT_UNKNOWN asks D2D to use the surface's own format (the swap chain
  // is R8G8B8A8_UNORM); premultiplied alpha is what D2D composites with, and the
  // BGRA device flag makes the back buffer a format D2D can target.
  const D2D1_BITMAP_PROPERTIES1 properties = D2D1::BitmapProperties1(
      kTargetOptions,
      D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_PREMULTIPLIED),
      kTargetDpi, kTargetDpi);
  result = context_->CreateBitmapFromDxgiSurface(surface.Get(), &properties,
                                                 target_.GetAddressOf());
  if (FAILED(result)) {
    lastError_ = result;
    target_.Reset();
    return false;
  }
  context_->SetTarget(target_.Get());
  targetWidth_ = surfaceDesc.Width;
  targetHeight_ = surfaceDesc.Height;
  ++targetCreates_;
  return true;
}

void UiShellD2D::releaseTarget() {
  if (target_ == nullptr) return;
  if (context_ != nullptr) context_->SetTarget(nullptr);
  target_.Reset();
  targetWidth_ = 0;
  targetHeight_ = 0;
  ++targetReleases_;
}

}  // namespace tf2::native
