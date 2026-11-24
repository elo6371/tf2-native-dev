#pragma once
// UI-01 (2026-11-24, docs/UI-SHELL-D2D-TASKS.md): the Direct2D half of the UI
// shell's device plumbing -- factory, device, context, and the bitmap target
// made from the swap chain's back buffer.
//
// WHY THIS IS SEPARATE FROM Renderer
//   Two facts decide whether the shell can be drawn at all, and both are
//   lifecycle rather than drawing:
//     1. Direct2D needs a device created from the D3D11 device, and a bitmap
//        target created from the CURRENT back buffer. A target made before a
//        resize refers to a buffer that no longer exists.
//     2. IDXGISwapChain::ResizeBuffers fails with DXGI_ERROR_INVALID_CALL
//        (0x887A0001) while anything still holds a reference to a back buffer,
//        and a D2D bitmap target is exactly such a reference. So the target
//        must be unbound and released BEFORE ResizeBuffers and rebuilt after.
//   Keeping those two rules in one object with one owner means the resize path
//   cannot half-apply them: Renderer::releaseTarget() releases the target and
//   Renderer::createTarget() builds it, both next to the D3D views they share the
//   buffer with, and Renderer::resize() runs them either side of ResizeBuffers.
//
// WHEN IT IS ACTIVE
//   The DEVICE is created on every product run (it is inert: no back-buffer
//   reference, nothing drawn) so the shipped binary's Direct2D path is exercised
//   by the ordinary gates. The TARGET is created only when --ui-shell is on, so a
//   shell-off run holds no reference on the back buffer at all and its frame path
//   is the pre-UI-01 one.
//
// WHAT THIS DOES NOT DO
//   Nothing is drawn here. UI-01 installs the machinery and the readings the
//   self-test asserts on; the layout (UI-02), the font and colour tokens
//   (UI-11), the components (UI-05) and the shell passes draw through
//   context(). Shell passes are allowed to assume the target exists whenever
//   targetReady() is true and to skip drawing otherwise.
//
// FAILURE POLICY
//   initialize() is best effort. A machine where D2D cannot be created still
//   runs the product: the world, the HUD and the existing gates are untouched,
//   deviceReady() stays false and the shell reports itself unavailable. This is
//   why initialize() records an HRESULT instead of throwing or crashing.
//
// THREADING
//   Single-threaded, like the renderer that owns it: the factory is created
//   D2D1_FACTORY_TYPE_SINGLE_THREADED and every call comes from the window
//   thread.

#include <Windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

#include <cstdint>

namespace tf2::native {

class UiShellD2D {
 public:
  // Factory + device + context from the renderer's D3D11 device. False on any
  // failure (lastError() carries the HRESULT); the object is then inert and all
  // drawing accessors stay null.
  bool initialize(ID3D11Device* device);
  // Releases the target and every D2D object. Safe to call at any point,
  // including twice and before initialize().
  void shutdown();

  // Buffer 0 of `swapChain` becomes the D2D target. Called at startup and after
  // every successful ResizeBuffers. False when there is no context yet, when
  // GetBuffer fails, or when CreateBitmapFromDxgiSurface fails (lastError()).
  bool createTarget(IDXGISwapChain* swapChain);
  // SetTarget(nullptr), then release the bitmap. MUST run before
  // IDXGISwapChain::ResizeBuffers: a live target is a reference on the back
  // buffer and DXGI refuses to resize while one exists (0x887A0001).
  void releaseTarget();

  // ---- readings -----------------------------------------------------------
  bool deviceReady() const { return context_ != nullptr; }
  bool targetReady() const { return target_ != nullptr; }
  HRESULT lastError() const { return lastError_; }
  // Lifetime counters, not state: targetCreates() == targetReleases() + 1
  // whenever a target is currently held. The resize self-test asserts they move
  // once per resize, which is how "the target was released before ResizeBuffers"
  // becomes measurable instead of implied.
  std::uint32_t targetCreates() const { return targetCreates_; }
  std::uint32_t targetReleases() const { return targetReleases_; }
  // Back-buffer size the current target was made from; 0x0 when no target.
  UINT targetWidth() const { return targetWidth_; }
  UINT targetHeight() const { return targetHeight_; }

  // The surface shell passes draw through. Null until initialize() succeeded.
  ID2D1DeviceContext* context() const { return context_.Get(); }
  ID2D1Factory1* factory() const { return factory_.Get(); }
  ID2D1Bitmap1* target() const { return target_.Get(); }

 private:
  Microsoft::WRL::ComPtr<ID2D1Factory1> factory_;
  Microsoft::WRL::ComPtr<ID2D1Device> device_;
  Microsoft::WRL::ComPtr<ID2D1DeviceContext> context_;
  Microsoft::WRL::ComPtr<ID2D1Bitmap1> target_;
  HRESULT lastError_ = S_OK;
  std::uint32_t targetCreates_ = 0;
  std::uint32_t targetReleases_ = 0;
  UINT targetWidth_ = 0;
  UINT targetHeight_ = 0;
};

}  // namespace tf2::native
