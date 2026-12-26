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
  }
  if (remainingMs <= 0.0) return 0;
  const double delayMs = std::clamp(remainingMs, 0.0, 85.0);
  const auto roundedMs = static_cast<DWORD>(std::ceil(delayMs));
  if (timer_) {
    LARGE_INTEGER due{};
    due.QuadPart = -(std::max)(1LL, static_cast<LONGLONG>(delayMs * 10000.0));
    if (SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE)) {
      const DWORD wake = MsgWaitForMultipleObjectsEx(1, &timer_, INFINITE, QS_ALLINPUT,
        MWMO_INPUTAVAILABLE);
      if (wake == WAIT_OBJECT_0 + 1) CancelWaitableTimer(timer_);
      if (wake != WAIT_FAILED) return roundedMs;
    }
  }
  MsgWaitForMultipleObjectsEx(0, nullptr, roundedMs, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
  return roundedMs;
}

DWORD FrameWaiter::waitPrecisely(double remainingMs, LARGE_INTEGER sampledAt,
    LARGE_INTEGER frequency) {
  const double ticksPerMs = static_cast<double>(frequency.QuadPart) / 1000.0;
  const auto deadline = sampledAt.QuadPart + static_cast<LONGLONG>(std::ceil(remainingMs * ticksPerMs));
  return waitUntilDeadline(deadline, frequency);
}

DWORD FrameWaiter::waitUntilDeadline(LONGLONG deadlineQpc, LARGE_INTEGER frequency) {
  const double ticksPerMs = static_cast<double>(frequency.QuadPart) / 1000.0;
  LARGE_INTEGER now{};
  QueryPerformanceCounter(&now);
  if (now.QuadPart >= deadlineQpc) return 0;
  const double availableMs = static_cast<double>(deadlineQpc - now.QuadPart) / ticksPerMs;
  // Adaptive spin tail: keeps 240 Hz (4.17 ms) frame pacing tight without burning ~36% CPU.
  const double spinTailMs = std::clamp(availableMs * 0.06, 0.03, 0.18);
  const double sleepMs = availableMs - spinTailMs;
  if (sleepMs > 0.0) {
    LARGE_INTEGER due{};
    due.QuadPart = -(std::max)(1LL, static_cast<LONGLONG>(sleepMs * 10000.0));
    DWORD wake = WAIT_FAILED;
    if (timer_ && SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE)) {
      wake = MsgWaitForMultipleObjectsEx(1, &timer_, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
      if (wake == WAIT_OBJECT_0 + 1) {
        CancelWaitableTimer(timer_);
        return static_cast<DWORD>(std::ceil(availableMs));
      }
    }
    if (wake == WAIT_FAILED) {
      wake = MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(sleepMs),
        QS_ALLINPUT, MWMO_INPUTAVAILABLE);
      if (wake == WAIT_OBJECT_0) return static_cast<DWORD>(std::ceil(availableMs));
    }
  }
  do {
    if (HIWORD(GetQueueStatus(QS_ALLINPUT)) != 0) break;
    YieldProcessor();
    QueryPerformanceCounter(&now);
  } while (now.QuadPart < deadlineQpc);
  return static_cast<DWORD>(std::ceil(availableMs));
}

}  // namespace tf2::native::main_internal
