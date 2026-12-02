# D-26 main.cpp wiring (`d26-main-cpp-wiring.patch`)

Apply to the branch base (`408bd446` or later on `task/d26wire`):

```bash
git apply --check native/patches/d26-main-cpp-wiring.patch
git apply         native/patches/d26-main-cpp-wiring.patch
```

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

## Measured limitation: player pure phase and stale snapshots

The player path keeps D84-3/B1's guard: the entity snapshot must be
`Available` **and** resolve to the drawn tick. A capture-stepped run resolves a
`Checkpoint` on most frames (measured: 501 of 502 updates at capture tick
64161), so the player pure cycle is active only on exact-snapshot ticks (the
captured tick `74481` measured `tickpure: valid=1 invalid=0`; neighbouring
updates measured `valid=0`). The non-player path does **not** read the snapshot
and is active across the recording.

Relaxing the player guard to accept a `Checkpoint` (querying the phase at
`resolvedSceneTick`, the tick the whole scene is actually drawn from) is a
semantic decision under D84-3/B1 — **R-D26-SNAPSHOT-1** — and is deliberately
left to the owner. It cannot move OFF-state pixels (the guard only runs when
`--tick-phase-pure` is armed), but it changes which ticks the player phase
covers.

## Verification this patch was built against

- `build-target.sh tf2_demo_native phase_seek_probe` rc=0.
- `phase-seek-check.sh` PASS (and `--mutation` caught).
- Product trace with `--tick-phase-pure` shows a nonzero `tickphase:` cycle at a
  moving tick, plus `tickphase-np:` for a non-player skinned entity.
- Both registered pin families (alpha, beta) are byte-identical with the switch
  OFF; no capture in this patch's verification used the switch ON for a pin.
