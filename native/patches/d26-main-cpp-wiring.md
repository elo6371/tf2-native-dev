# D-26 main.cpp wiring (`d26-main-cpp-wiring.patch`)

Apply to the branch base (`408bd446` or later on `task/d26wire`):

```bash
git apply --check native/patches/d26-main-cpp-wiring.patch
git apply         native/patches/d26-main-cpp-wiring.patch
```

## Follow-up patch: `d26-checkpoint-main-cpp.patch` (R-D26-SNAPSHOT-1)

Apply **after** the wiring patch above. It touches only `native/src/main.cpp`
(the B1 snapshot guard in `readPureInputs`):

```bash
git apply --check native/patches/d26-checkpoint-main-cpp.patch
git apply         native/patches/d26-checkpoint-main-cpp.patch
```

The owner ruling of 2026-12-02 relaxed the player snapshot gate to
`Available || Checkpoint`. The phase is a function of the tick and the sink's
position track, not of a decoded live pose, so a Checkpoint's
stale-by-construction duck/class properties are acceptable inputs; the phase is
queried at `resolvedSceneTick`, the tick the drawn scene came from, so the
staleness cannot move the phase off the body the frame shows. D84-3/B1's
exact-tick rule is superseded for the phase path by this ruling only.

Measured on the snakewater recording (`--tick-phase-pure`, capture tick 64161,
`--playback-speed 8`): player `tickpure` active updates **1/502 before,
494/502 after**; the non-player arm is unchanged (1586 `tickphase-np` valid
lines). `phase-seek-check.sh` now has a product arm (`--product-trace`) that
requires at least 100 active player updates; reverting the guard to
Available-only measures 1 and reds the named assertion.

The patch touches **only** `native/src/main.cpp`. The supporting runtime and
retention changes (D-26 items 4-5) are already committed on this branch:
`PhaseTickTrack::appendTravelled`, `skinnedEntityKindForClass()`, the
non-player retention mask, and the demoted `animation_clock` contract.

## What it wires

1. **Backward seek (item 1).** The per-player runtime clear stays on the OFF
   path only (`if (!tickPhasePure)`), so the legacy pins are byte-identical and
   the pure phase cannot be reset by a rewind. The phase track is read-only and
   lives in `demoNetworkSummary`.
2. **Load-time track (item 2).** After `g_playback.tickRate` is known, one
   `PhaseTickTrack` per entity slot is built from the scan's change-only
   `travelledSeries` rows. The player pure phase now calls
   `PhaseTickTrack::phaseAt` instead of constructing a per-frame
   `TickPhaseInput`.
3. **Non-player skinned entities (item 3).** A prop/vehicle/buildable with a
   server `m_nSequence` now submits the tick-pure cycle (kind from
   `skinnedEntityKindForClass`, stance from the same 8-tick sink window, clip
   length from the clip it is already playing). The server `m_flCycle` remains
   the OFF path.

## Left out on purpose (owner decisions)

7. **Prop/vehicle clip ground speed.** No clip-derived ground-speed field
   exists in the decoded model data. The patch passes `runSpeed = 0`, which is
   `phaseForTick`'s documented 300 u/s fallback, and records the reading in
   `tickphase-np:`. Choosing the real source (clip metadata vs. measured sink
   speed vs. keeping 300) is an owner decision and is not guessed here.
8. **Switch default.** `--tick-phase-pure` stays default **OFF**
   (**R-D26-SWITCH-1**, named in `animation_clock.h`). Flipping a default that
   moves every animation pixel requires the product-level three-path capture
   and the accepted re-pin of both families. This patch does not change the
   default.
9. **Gate registration (item 6).** `phase-seek-check.sh` is not added to
   `verify-all.sh`/`verify-release.sh` by this patch. Registration is a
   release-engineering decision; the runtime gate already exists and passes.

## Player pure phase and stale snapshots (resolved by R-D26-SNAPSHOT-1)

D84-3/B1 originally kept the player snapshot guard at exact `Available` (and
resolved to the drawn tick). A capture-stepped run resolves a `Checkpoint` on
most frames (measured: 501 of 502 updates at capture tick 64161), so the player
pure cycle was active only on exact-snapshot ticks — 1 of 502 updates. The
non-player path does **not** read the snapshot and was active across the
recording.

**R-D26-SNAPSHOT-1 (owner ruling, 2026-12-02) relaxes the player guard to
`Available || Checkpoint`.** A Checkpoint pose is acceptable for the phase
because the phase is derived from the tick and the sink position track, not from
a decoded live pose; the phase is queried at `resolvedSceneTick`, the tick the
drawn scene came from. This cannot move OFF-state pixels (the guard only runs
when `--tick-phase-pure` is armed). Applied by
`native/patches/d26-checkpoint-main-cpp.patch`; measured 494/502 active player
updates after the change.

## Verification this patch was built against

- `build-target.sh tf2_demo_native phase_seek_probe` rc=0.
- `phase-seek-check.sh` PASS (and `--mutation` caught).
- Product trace with `--tick-phase-pure` shows a nonzero `tickphase:` cycle at a
  moving tick, plus `tickphase-np:` for a non-player skinned entity.
- Both registered pin families (alpha, beta) are byte-identical with the switch
  OFF; no capture in this patch's verification used the switch ON for a pin.

## Verification of the follow-up patch (`d26-checkpoint-main-cpp.patch`)

- `build-target.sh tf2_demo_native phase_seek_probe
  animation_phase_tick_pure_probe` rc=0.
- `phase-seek-check.sh --no-build` PASS (36 assertions): three-path player and
  prop same-tick bit-exact, selftest PASS, product arm
  `activePlayerUpdates=494/502` against a floor of 100
  (`PHASE-SEEK-CHECK=PASS assertions=36`).
- Mutation control: the same product rebuilt with the guard reverted to
  `Available`-only measures `activePlayerUpdates=1/502` and reds the named
  assertion `player phase activates across the recording` (`PROBE_MUT_RC=1`).
- Both pin families SAME with `--tick-phase-pure` OFF: alpha
  `68fc0c59ea909d147c2392932018afdff0f4c711d62ce7bd2951e6a29801d82b`,
  beta `b4da48ee990baf893793a8bc52d11977ee479c52ce5e3dec2ae6cdd24e182f3b`.
