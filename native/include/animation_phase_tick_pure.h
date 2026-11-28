#pragma once

// ============================================================================
// D84-3 / X1 -- TICK-PURE ANIMATION PHASE (lead draft; C review; F merge).
//
// WHY THIS FILE EXISTS
//   The old accumulator (animation_clock.cpp advanceAnimationClock, :90-149)
//   folds rate*dt into a mutable state.cycle on EVERY DRAW. dt is measured
//   from the previous DRAW tick, so two runs that drew different intermediate
//   ticks before landing on the same capture tick ended with different cycles
//   -- the D-84 two-state defect (owner ruling 2026-11-28 00:10, item D84-3).
//   A phase that is a PURE FUNCTION OF THE TICK has no such history: drawing
//   tick T twice, or reaching T via any path, yields bit-identical phase;
//   scrubbing backwards to T (X1) is continuous by construction.
//
// [DA] REFERENCE SEMANTICS (mirrored here, no invented rates):
//   [DA] source/src/player/recording.rs:1585-1600  travelled is accumulated by
//        TICK (respawn/teleport filtered by MAX_STRIDE), i.e. a tick-indexed
//        table, not a per-draw accumulator.
//   [DA] source/src/player/recording.rs:486-488   seconds_between(from,to) =
//        (to - from) * tick_interval -- a pure tick difference.
//   [DA] source/src/player/view.rs:1808-1825      time = walked/run_speed
//        (Run) or seconds_between(first_tick, tick) (Stand/Crouch/Air) + offset.
//   [DA] source/src/player/skeleton.rs:1495-1496  cycle =
//        (input.time / length).rem_euclid(1.0) (looping).
//
// PURITY CONTRACT
//   tickPhaseTime() and tickPhaseAt() read ONLY their arguments. No static
//   mutable state, no wall clock, no memory of prior calls. The caller
//   supplies travelled (tick-indexed) and seconds (tick difference); obtaining
//   those from the demo is the glue layer's job, not this module's.
// ============================================================================

#include <cstdint>

namespace tf2::native {

enum class TickPhaseDrive : std::uint8_t { Idle = 0, Moving = 1 };

const char* tickPhaseDriveName(TickPhaseDrive drive);

// rem_euclid(1.0) -> [0,1). Non-finite maps to 0 so a corrupted input cannot
// push NaN into a bone matrix. [DA] skeleton.rs:1495-1496.
float wrapPhase01(double value);

// [DA] view.rs:1808-1825. Running uses distance/runSpeed (feet don't slide);
// idle/air uses the elapsed seconds. Pure.
double tickPhaseTime(TickPhaseDrive drive, double travelled, double seconds,
                     float runSpeed);

struct TickPhaseInput {
  std::int32_t tick = 0;
  std::int32_t firstTick = 0;
  TickPhaseDrive drive = TickPhaseDrive::Idle;
  double travelled = 0.0;         // [DA] recording.players[].travelled at tick
  double secondsSinceFirst = 0.0; // [DA] seconds_between(firstTick, tick)
  float clipLengthSeconds = 0.0f; // selected clip seconds (0 => invalid)
  float runSpeed = 240.0f;        // [DA] view.rs:27 FULL_RUN_SPEED
  bool looping = true;
};

struct TickPhaseResult {
  bool valid = false;             // false for invalid input (state untouched)
  float cycle = 0.0f;             // [0,1), pure function of tick
  float time = 0.0f;              // seconds into the clip
  TickPhaseDrive drive = TickPhaseDrive::Idle;
};

// Pure phase at a tick. There is no accumulator: the same input always yields
// bit-identical output, regardless of which ticks were drawn before it.
TickPhaseResult tickPhaseAt(const TickPhaseInput& input);

} // namespace tf2::native
