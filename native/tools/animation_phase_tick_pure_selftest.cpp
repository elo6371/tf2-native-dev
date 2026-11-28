#include "animation_phase_tick_pure.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

using namespace tf2::native;

static int g_checks = 0;
static int g_failed = 0;

static void check(const char* name, bool ok) {
  ++g_checks;
  if (!ok) { ++g_failed; std::printf("FAIL %s\n", name); }
}

static bool sameBits(float a, float b) {
  std::uint32_t ua = 0, ub = 0;
  std::memcpy(&ua, &a, sizeof ua);
  std::memcpy(&ub, &b, sizeof ub);
  return ua == ub;
}

int main() {
  // 1. wrapPhase01 -- rem_euclid and the [0,1) contract.
  check("wrap_neg", sameBits(wrapPhase01(-0.25), 0.75f));
  check("wrap_over", sameBits(wrapPhase01(1.25), 0.25f));
  check("wrap_exact", sameBits(wrapPhase01(1.0), 0.0f));
  check("wrap_nan", sameBits(wrapPhase01(std::nan("")), 0.0f));

  // 2. tickPhaseTime -- [DA] view.rs:1808-1825 semantics.
  check("idle_time", std::fabs(tickPhaseTime(TickPhaseDrive::Idle, 1.0e9,
          2.5, 240.0f) - 2.5) < 1.0e-12);
  check("run_time", std::fabs(tickPhaseTime(TickPhaseDrive::Moving, 480.0,
          0.0, 240.0f) - 2.0) < 1.0e-12);
  check("run_bad_speed", tickPhaseTime(TickPhaseDrive::Moving, 480.0, 0.0,
          0.0f) == 0.0);

  TickPhaseInput base;
  base.tick = 64161;
  base.firstTick = 60000;
  base.drive = TickPhaseDrive::Moving;
  base.travelled = 3570.0;
  base.secondsSinceFirst = static_cast<double>(64161 - 60000) / 66.6666667;
  base.clipLengthSeconds = 0.72f;
  base.runSpeed = 240.0f;
  base.looping = true;
  const TickPhaseResult r0 = tickPhaseAt(base);
  check("valid", r0.valid);

  // 3. PURITY -- 200 interleaved calls with other ticks; base must be
  //    bit-identical every time. This is the exact property D-84 lacked.
  bool pure = true;
  for (int i = 0; i < 200; ++i) {
    TickPhaseInput other = base;
    other.tick = 60000 + i;
    other.travelled = i * 3.0;
    other.secondsSinceFirst = i * 0.015;
    tickPhaseAt(other);
    const TickPhaseResult ri = tickPhaseAt(base);
    if (!sameBits(ri.cycle, r0.cycle) || !sameBits(ri.time, r0.time)) {
      pure = false;
      break;
    }
  }
  check("pure_interleaved", pure);

  // 4. SCRUB BACK (X1) -- T1, T2, T1; the two T1 readings must match bits.
  const TickPhaseResult a = tickPhaseAt(base);
  TickPhaseInput t2 = base;
  t2.tick = 64300;
  t2.travelled = 4200.0;
  tickPhaseAt(t2);
  const TickPhaseResult b = tickPhaseAt(base);
  check("scrub_back", sameBits(a.cycle, b.cycle) && sameBits(a.time, b.time));

  // 5. Linear before wrap -- non-looping phase grows with time.
  TickPhaseInput lin = base;
  lin.drive = TickPhaseDrive::Idle;
  lin.looping = false;
  lin.clipLengthSeconds = 10.0f;
  lin.secondsSinceFirst = 0.1;
  const TickPhaseResult l1 = tickPhaseAt(lin);
  lin.secondsSinceFirst = 0.2;
  const TickPhaseResult l2 = tickPhaseAt(lin);
  check("linear_time", l2.time > l1.time && l2.cycle > l1.cycle);

  // 6. [DA] seconds_between equivalence for idle input.
  const double tickInterval = 1.0 / 66.6666667;
  TickPhaseInput idle = base;
  idle.drive = TickPhaseDrive::Idle;
  idle.secondsSinceFirst = (64161.0 - 60000.0) * tickInterval;
  const TickPhaseResult ir = tickPhaseAt(idle);
  check("da_seconds", std::fabs(static_cast<double>(ir.time)
          - idle.secondsSinceFirst) < 1.0e-3);

  // 7. Invalid inputs -- rejected, no partial state.
  TickPhaseInput bad = base; bad.clipLengthSeconds = 0.0f;
  check("invalid_clip", !tickPhaseAt(bad).valid);
  bad = base; bad.tick = 59999;
  check("invalid_tick", !tickPhaseAt(bad).valid);
  bad = base; bad.travelled = std::nan("");
  check("invalid_nan", !tickPhaseAt(bad).valid);

  std::printf("SELFTEST=%s %d/%d passed\n",
              g_failed == 0 ? "PASS" : "FAIL",
              g_checks - g_failed, g_checks);
  return g_failed == 0 ? 0 : 1;
}
