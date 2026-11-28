#include "animation_phase_tick_pure.h"

#include <algorithm>
#include <cmath>

namespace tf2::native {

const char* tickPhaseDriveName(TickPhaseDrive drive) {
  switch (drive) {
    case TickPhaseDrive::Idle: return "idle";
    case TickPhaseDrive::Moving: return "moving";
  }
  return "unknown";
}

float wrapPhase01(double value) {
  if (!std::isfinite(value)) return 0.0f;
  double r = std::fmod(value, 1.0);
  if (r < 0.0) r += 1.0;
  float f = static_cast<float>(r);
  // A value just below 1 can round UP to 1.0f when narrowed; [0,1) is the
  // contract, so close that hole here (same guard as animation_clock.cpp).
  if (!(f >= 0.0f) || f >= 1.0f) f = 0.0f;
  return f;
}

double tickPhaseTime(TickPhaseDrive drive, double travelled, double seconds,
                     float runSpeed) {
  if (drive == TickPhaseDrive::Moving) {
    if (!std::isfinite(runSpeed) || runSpeed <= 0.0f) return 0.0;
    return travelled / static_cast<double>(runSpeed);
  }
  // [DA] view.rs:1812-1820 -- Stand/Crouch/Air use seconds_between.
  return seconds;
}

TickPhaseResult tickPhaseAt(const TickPhaseInput& in) {
  TickPhaseResult out;
  if (in.tick < in.firstTick
      || !std::isfinite(in.travelled) || !std::isfinite(in.secondsSinceFirst)
      || !std::isfinite(in.clipLengthSeconds) || in.clipLengthSeconds <= 0.0f) {
    return out; // valid = false; caller keeps its previous reading
  }
  const double time = tickPhaseTime(in.drive, in.travelled,
                                    in.secondsSinceFirst, in.runSpeed);
  if (!std::isfinite(time)) return out;
  const double cycles = time / static_cast<double>(in.clipLengthSeconds);
  out.cycle = in.looping
    ? wrapPhase01(cycles)
    : static_cast<float>(std::min(1.0, std::max(0.0, cycles)));
  out.time = static_cast<float>(time);
  out.drive = in.drive;
  out.valid = true;
  return out;
}

} // namespace tf2::native
