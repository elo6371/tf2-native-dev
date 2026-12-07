# §17.3 / §17.8 — the vitals reading now follows the camera's entity

Commit: the one that added `hudTargetEntity` (see `git log -- evidence/§17.3-hud-target`).

## Symptom

The readout under the crosshair published `HP 1  AMMO ? / ?` on demos recorded
from a spectator, while the name line beside it changed with every spectate
handover. §17.8 filed the same thing from the other end ("fullscreen health and
ammo are not tracking"), guessing the source was upstream and not refreshed.

## Cause

`native/src/main.cpp` built `hudState` from `demoNetworkSummary.lastViewEntity`.
On a demo recorded from a spectator that entity is the spectator itself and it
never moves: in the 18000-tick capture below the trace printed
`viewEntity=1` on all 141 frames. Entity 1 has health 1 and no active weapon,
which is exactly the `HP 1  AMMO ? / ?` string. The name line resolves its own
entity through the relay (`main_hud.cpp:2336-2338`,
`relayUsable ? relayEntity : summary.lastViewEntity`, where `relayEntity` is the
spectate director's target), so it kept changing while the readout could not.

## Fix

One predicate, computed before the read: `hudTargetEntity` is `observedPlayer`
when that resolved (the POV eye while the lens is inside a player, otherwise the
relay's director target — the same answer the first-person body-hiding path
already uses), and only otherwise falls back: the workspace keeps its old order
(`observedPlayer` then `targetIndex()`), playback takes the focused director
target and then `lastViewEntity`. A trace line publishes the result:

```
hud: target entity=%d spectateTarget=%d focusValid=%d health=%d healthKnown=%d
              clip=%d clipKnown=%d reserve=%d reserveKnown=%d
```

## Evidence

Commands (host lock held):

```
lockrun.sh lead-hpfix3 -- bash native/build-nmake/hud-target/hpfix3.sh
```

`hpfix3.sh` rebuilds `tf2_demo_native` (`BUILD_RC=0`) and runs two captures:

1. the fixture that showed the bug — `bb841c6d…cp_snakewater_final1.dem`,
   `--hud-live --capture-tick 18000 --playback-speed 8` plus the same
   `--debug-camera` pose the `hud-live-check.sh` gate uses (`CAPTURE_RC=0`);
2. the regression fixture — `autorecord_2026-06-16_21-42-44.dem`,
   `--capture-tick 3000 --playback-speed 8` (`CAPTURE_RC=0`).

Before (same fixture, pre-fix tree, trace `before.trace`):
`viewEntity=1` on all 141 frames; the name line over the same frames carried 17
distinct HP values (14/42/52/80/97/107/125/137/141/150/159/165/185/200/236/245/260
plus `HP 1`) — readout and name could not agree.

After (trace `after3.trace`, 141 `hud: target` lines):
`entity` equals `spectateTarget` on every line (2, 3, 4 and 6 as the director
hands over), `focusValid=1`, and the health values are the same set the name
line shows (see `after3-hud-distribution.txt`). The single line before the
director had a target reports `entity=1 focusValid=0 health=1 clipKnown=0`, which
is the honest "nothing to follow yet" answer, not a stale one.

POV regression (trace `pov3.trace`): `entity=9` with
`health=200 ×21 / 110 ×3 / ? ×1` — bit-for-bit the distribution the pre-fix tree
produced for that capture (see `pov3-regression.txt`), because in POV the
camera entity and `lastViewEntity` are the same player.

## Not covered by this commit

* The crosshair readout primitive itself (`text4`) lives on the §17.3 HUD branch
  that is not merged yet; this commit fixes the state it reads.
* In POV mode the name line still resolves through the spectate director's
  target, so it can name a player other than the one the lens is inside. That is
  pre-existing behaviour and is left as a §17.3 follow-up rather than folded
  into this data-source fix.
