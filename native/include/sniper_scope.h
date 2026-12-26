#pragma once

#include <algorithm>
#include <cmath>
#include <functional>

namespace tf2::native {

enum class SniperChargeBarStyle : int {
  Compact = 0,
  ClassicArc = 1,
  Off = 2,
};

struct SniperScopeSettings {
  bool smoothTransition = true;
  bool amberFilter = true;
  SniperChargeBarStyle chargeBarStyle = SniperChargeBarStyle::Compact;
};

struct SniperScopeState {
  bool active = false;            // false 时立即隐藏滤镜与充能条
  bool hideViewModel = false;     // tIn >= 0.30 时隐藏 ViewModel
  float fovBlend = 0.0f;          // 0=正常 worldFov, 1=20° 满倍镜
  float lensOpacity = 0.0f;       // 镜面滤镜淡入度 (0..1)
  float apertureScale = 1.0f;     // 镜圈半径缩放 (1.28 -> 1.00)
  float chargeFraction = 0.0f;    // 0..1，按 (scopedSec - 0.30) / 3.00 计算
  bool headshotReady = false;     // scopedSec >= 0.20
  bool fullCharge = false;        // scopedSec >= 3.30
  float fullChargeFlash = 0.0f;   // 满充能瞬间 120ms 呼吸闪光 (0..1)
  bool amberFilter = true;
  SniperChargeBarStyle chargeBarStyle = SniperChargeBarStyle::Compact;
};

struct SniperScopeTracker {
  int lastEntity = -1;
  double lastDemoSec = -1.0;
  bool wasScoped = false;
  double zoomStartSec = -1.0;
  double unzoomStartSec = -1.0;
  float unzoomFromFovBlend = 0.0f;

  void reset() noexcept {
    lastEntity = -1;
    lastDemoSec = -1.0;
    wasScoped = false;
    zoomStartSec = -1.0;
    unzoomStartSec = -1.0;
    unzoomFromFovBlend = 0.0f;
  }

  SniperScopeState update(
      int spectatedEntity,
      bool isFirstPersonView,
      bool zoomedNow,
      double demoSec,
      bool isDeterministicCapture,
      const SniperScopeSettings& settings,
      const std::function<double(int, double)>& lookupZoomStartSec) {
    SniperScopeState out{};
    out.amberFilter = settings.amberFilter;
    out.chargeBarStyle = settings.chargeBarStyle;

    if (!isFirstPersonView || spectatedEntity <= 0 || !std::isfinite(demoSec)) {
      reset();
      return out;
    }

    const bool entityChanged = (spectatedEntity != lastEntity);
    const bool seeked = (lastDemoSec >= 0.0 && (demoSec < lastDemoSec || (demoSec - lastDemoSec) > 0.15));
    lastEntity = spectatedEntity;
    lastDemoSec = demoSec;

    if (entityChanged) {
      wasScoped = false;
      zoomStartSec = -1.0;
      unzoomStartSec = -1.0;
      unzoomFromFovBlend = 0.0f;
    }

    if (isDeterministicCapture) {
      out.active = zoomedNow;
      out.hideViewModel = zoomedNow;
      out.fovBlend = zoomedNow ? 1.0f : 0.0f;
      out.lensOpacity = zoomedNow ? 1.0f : 0.0f;
      out.apertureScale = 1.0f;
      return out;
    }

    if (zoomedNow) {
      if (!wasScoped || seeked || zoomStartSec < 0.0) {
        double resolved = demoSec;
        if ((seeked || entityChanged || !wasScoped) && lookupZoomStartSec) {
          const double lookedUp = lookupZoomStartSec(spectatedEntity, demoSec);
          if (std::isfinite(lookedUp) && lookedUp >= 0.0 && lookedUp <= demoSec) {
            resolved = lookedUp;
          }
        }
        zoomStartSec = resolved;
      }
      wasScoped = true;
      unzoomStartSec = -1.0;

      const double scopedSec = (std::max)(0.0, demoSec - zoomStartSec);
      const bool snapIn = !settings.smoothTransition
          || ((seeked || entityChanged) && scopedSec > 0.02);
      const float tIn = snapIn
          ? 1.0f
          : static_cast<float>(std::clamp(scopedSec / 0.11, 0.0, 1.0));
      const float inv = 1.0f - tIn;
      const float easeIn = 1.0f - inv * inv * inv;

      out.active = true;
      out.hideViewModel = (tIn >= 0.30f);
      out.fovBlend = easeIn;
      out.lensOpacity = std::clamp((tIn - 0.20f) / 0.55f, 0.0f, 1.0f);
      out.apertureScale = 1.28f - 0.28f * easeIn;
      out.headshotReady = (scopedSec + 1.0e-6 >= 0.20);
      out.chargeFraction = static_cast<float>(std::clamp((scopedSec - 0.30) / 3.00, 0.0, 1.0));
      out.fullCharge = (scopedSec + 1.0e-6 >= 3.30);
      if (out.fullCharge) {
        const double over = scopedSec - 3.30;
        out.fullChargeFlash = (over < 0.12) ? static_cast<float>(1.0 - over / 0.12) : 0.0f;
      }
      unzoomFromFovBlend = out.fovBlend;
      return out;
    }

    if (wasScoped) {
      wasScoped = false;
      zoomStartSec = -1.0;
      unzoomStartSec = demoSec;
    }
    if (settings.smoothTransition && unzoomStartSec >= 0.0 && !seeked) {
      const double elapsed = (std::max)(0.0, demoSec - unzoomStartSec);
      const float tOut = static_cast<float>(std::clamp(elapsed / 0.09, 0.0, 1.0));
      const float inv = 1.0f - tOut;
      const float easeOut = 1.0f - inv * inv;
      out.fovBlend = unzoomFromFovBlend * (1.0f - easeOut);
      if (tOut >= 1.0f) {
        unzoomStartSec = -1.0;
        out.fovBlend = 0.0f;
      }
    } else {
      unzoomStartSec = -1.0;
      out.fovBlend = 0.0f;
    }
    return out;
  }
};

}  // namespace tf2::native
