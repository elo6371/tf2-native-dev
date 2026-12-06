#include "main_frame_wait.h"

#include <algorithm>
#include <cmath>

namespace tf2::native::main_internal {

FrameWaiter::FrameWaiter(bool highResolution) {
  if (highResolution) {
    timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
      TIMER_MODIFY_STATE | SYNCHRONIZE);
  }
}

FrameWaiter::~FrameWaiter() {
  if (timer_) CloseHandle(timer_);
}

DWORD FrameWaiter::wait(double remainingMs, LARGE_INTEGER sampledAt, LARGE_INTEGER frequency) {
  if (timer_) {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    remainingMs -= 1000.0 * static_cast<double>(now.QuadPart - sampledAt.QuadPart)
      / static_cast<double>(frequency.QuadPart);
    if (remainingMs <= 0.0) return 0;
  }
  const double delayMs = std::clamp(remainingMs, 1.0, 16.0);
  const auto roundedMs = static_cast<DWORD>(std::ceil(delayMs));
  if (timer_) {
    LARGE_INTEGER due{};
    due.QuadPart = -static_cast<LONGLONG>(std::ceil(delayMs * 10000.0));
    if (SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE)
        && MsgWaitForMultipleObjectsEx(1, &timer_, INFINITE, QS_ALLINPUT,
             MWMO_INPUTAVAILABLE) != WAIT_FAILED) return roundedMs;
  }
  MsgWaitForMultipleObjectsEx(0, nullptr, roundedMs, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
  return roundedMs;
}

}  // namespace tf2::native::main_internal
