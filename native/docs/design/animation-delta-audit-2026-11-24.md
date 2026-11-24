# Animation delta audit (P0-5) - commit b8fc6b70

Audit of the "wip: unverified animation delta work" commit on `task/anim-truth`, read against
`source-anim-map.md` in this directory (P0-4). Nothing here was observed at runtime: every
finding is either a Source comparison or a code-path argument, and each one names the run that
would turn it into an observation.

The commit's own message says "do not merge". This audit agrees with that and says what has to
change first, in the order it has to change.

## 1. Inventory (completes P0-1)

The 2026-11-24 report said eleven animation files and listed seven. `git show --stat b8fc6b70`
changes fourteen files: the eleven below plus three gates/scripts (`player-animation-check.sh`,
`player-animation-pixels.sh`, `t61-pixels.py`) that carry no animation logic.

| File | Changed lines | Carries | Why |
|---|---|---|---|
| `native/src/animation_decoder.cpp` | +59/-27 | animation logic | channel decode, animdesc delta prefill, weight-list retention |
| `native/src/animation_binding.cpp` | +271/-60 | animation logic | delta/overlay apply, delta-layer split, slot-correct weight write-out |
| `native/include/animation_sequence_match.h` | +54 | animation logic | action-clip selection and event constants |
| `native/src/viewmodel.cpp` | +8 | animation logic | viewmodel cycle reconstruction from sequence-start tick |
| `native/src/main.cpp` | +162/-19 | policy + wiring | aim-layer policy, action-event lookup, action request assembly, traces |
| `native/include/animation_binding.h` | +19 | contract only | `AnimationActionLayer`, two new function declarations, result fields |
| `native/include/animation_decoder.h` | +6 | contract only | `kStudioDeltaFlag`, `kStudioPostFlag` |
| `native/include/viewmodel.h` | +2 | contract only | `ViewModelAnimationInput::sequenceStartTick` |
| `native/src/entity_model.cpp` | +6 | wiring | copies `m_nSequence`/`m_nAnimationParity` write ticks into the request |
| `native/src/main_cli.h` | +8/-8 | wiring (config) | flips the `--aim-layer-heading` default to `view` |
| `native/tools/model_pose_probe.cpp` | +158 | test only | new selftests and `animactions`/`animaim`/`animgrid` output |

So: six files carry animation logic (five product, one probe), four are contract or wiring, one is
the CLI default. The report's "eleven" is correct as a file count; its enumeration was short by
`viewmodel.h`, `main_cli.h`, `animation_sequence_match.h` and `entity_model.cpp`.

## 2. Verdict

One blocker, nine majors, eleven minors. The decoder and blend additions are the strongest part
of the commit and mostly move toward Source; the aim/action policy in `main.cpp` is the weakest,
and three of the new assertions cannot fail.

## 3. Blockers

**B-1. The default configuration no longer drives the aim matrix at all.**
`native/src/main_cli.h:105` flips `g_cliAimHeadingView` to `true`. With it set,
`aimDegrees` is zero by construction (`native/src/main.cpp:15458-15462`), so in the legacy blend
mode `additiveAim` is false (`:15464-15465`), `aimWeight` is 0 (`:15466`), and `haveAimLayer`
is false (`:15470`): no aim layer is submitted. In posegrid mode the layer is forced to weight
1.0 (`:15466`) but the yaw coordinate is pinned to zero (`:15706-15708`, because
`aimAgainstView` is true), so only the grid's pitch axis ever moves. In no configuration does the
yaw offset between the drawn body and the view reach the grid any more.

This is invisible to the gates: `player-animation-pixels.sh:150-177` now passes
`--animation-blend posegrid` on every run, so the legacy aim path that regressed has no coverage,
and the one aim assertion left (`:256`) asserts exactly the constant this commit hard-codes.

Fix, in the order that makes the question answerable: (a) compute `pose.aimYaw`/`pose.aimPitch`
from the body/view offset regardless of which layer-weight policy is selected; (b) pick one
default (`velocity` keeps the old behaviour, `view` matches how the body is drawn - either is
defensible, but the choice must not silently disable the layer); (c) keep at least one gate run on
the legacy blend mode; (d) document the flag - it is not in `native/docs/cli-arguments.md` at
all, before or after this commit.

## 4. Majors

**M-1. The root-bone policy now lives inside the decoder and keeps the animated height.**
`native/src/animation_decoder.cpp:342-347` zeroes the root's local X/Y and restores the bind
orientation after the channels are decoded, keeping the animated Z. `CalcAnimation` has no root
special case (map row 3b); root motion belongs to the entity, not to the file. Because this sits
in `readBoneFrame`, every consumer inherits it: the product pose, the probe's pose grid, and the
delta aim cells. The old code returned the bind transform for the root; the new code returns bind
rotation with an animated height, so the Z of a non-delta clip (which includes the rig's authoring
offset, not just a crouch delta) is now added to the entity origin. The commit carries no evidence
that this does not float or bury the body.
Fix: move the policy up to the binding layer behind a named flag, keep the decoder reporting the
file's pose, and add one probe assertion (root local Z, standing clip versus crouch clip) so the
next change to it cannot be silent.

**M-2. The animdesc delta bit is OR-ed into a per-channel decision.**
`animation_decoder.cpp:320` and `:339` return identity/zero for a channel-less bone when the
containing animdesc is a delta, where `CalcBoneQuaternion`/`CalcBonePosition` key on the
*channel's* STUDIO_ANIM_DELTA alone (map rows 2 and 3). If real delta records always set 0x10 the
OR is dead code with a false story; if they do not, it is an undocumented deviation that changes
every delta pose. One probe run settles it (see section 6, item 1).

**M-3. The blend-weight contract no longer holds.**
`native/include/animation_binding.h:285-292` promises normalised weights that sum to one, with
`blendWeightSum` carrying the raw sum. After this change: `blendLayers` counts base plus delta
(`native/src/animation_binding.cpp:1181`), `blendWeightSum` is set to 1.0 from the base-only
normalisation (`:1187`), and each delta slot carries its raw weight (`:1226`). No consumer
asserts the sum today, which is exactly why this is a trap: the next gate that checks
"weights sum to one" will read a number that is deliberately not one.
Fix: either keep delta weights in a separate array/field, or restate the header comment and rename
the field to what it now is (base-layer sum).

**M-4. The action layer implements a base-sequence switch as a weight-1 overlay with no exit.**
Source plays attack/reload by switching the player's base sequence through the anim state machine,
then handing back with transition handling. We sample the clip and overlay it at weight 1.0
(`native/src/main.cpp:15760-15767`, applied by `applyAnimationOverlay`
`native/src/animation_binding.cpp:712-741`), which reproduces the full-body replacement - the
right shape for a TF2 attack clip - but has three visible consequences: (a) when the clip's
duration elapses the pose snaps back to locomotion in one frame (`main.cpp:15753-15755`); (b) a new
event mid-clip jumps the pose instead of transitioning; (c) reload start, loop and end are three
separately selected clips, so the joints jump at each stage boundary unless the clips were authored
to butt together, where Source's autolayer windows overlap them (map row 8).
Fix: either drive the action through the base sequence with an explicit exit condition, or
cross-fade in and out over a few ticks; either way the choice needs a rendered A/B.

**M-5. Four environment variables in the render path.**
`TF2_NATIVE_NO_AIM_MATRIX` (`main.cpp:15465`), `TF2_NATIVE_NEUTRAL_AIM` (`:15710`),
`TF2_NATIVE_ZERO_AIM_YAW` (`:15714`), `TF2_NATIVE_ZERO_AIM_PITCH` (`:15715`). Each silently
changes what a capture measures and none appears in the trace, so a gate result cannot be traced
back to the configuration that produced it. The repository already has `g_cli*` plumbing for
exactly this; convert them or delete them before merge.

**M-6. A selftest that cannot fail.** `model_pose_probe.cpp:419`:
`postFlagOk = kStudioPostFlag == 0x0010 && (0x0080 & kStudioPostFlag) == 0` compares the constant
with its own literal. It is reported in the pass line (`:428-435`) as if it verified the Source
flag. Delete it, or compare against the parsed value from an asset.

**M-7. The pre/post order selftest never inspects the result.**
`model_pose_probe.cpp:415-418` calls `applyAnimationDelta` twice and stores only the return
values, so swapping `false` and `true` between the two calls would still pass. Fix: compare each
result against the expected quaternion and require the two to differ.

**M-8. The new aim assertion asserts its own constant.** `player-animation-pixels.sh:256` requires
`aim=1.000000` on the moving blend line; `main.cpp:15466` hard-codes that value whenever posegrid
mode is on. The assertion can only fail if the branch is skipped, and says nothing about the aim
pose or the aim coordinates. Fix: assert the grid coordinates or the resulting pose error, not the
layer weight.

**M-9. The new heading assertion flakes on the demo.** `player-animation-pixels.sh:253-263` fails
unless at least one entity is in the `moving` state at that capture tick in that specific demo.
Pick the capture tick by scanning for a moving entity, or accept zero with a named skip.

## 5. Minors

- `native/include/animation_decoder.h:48`: the comment above `kStudioPostFlag = 0x0010` talks about
  `0x0080`/STUDIO_CYCLEPOSE, so the constant has no correct documentation.
- `native/src/animation_binding.cpp:695-700`: the delta product is not renormalised, where
  QuaternionSM/MA normalise (map rows 9-10). Cheap to fix; matters only for partial weights.
- `:671`: the bone gate is "the clip has a channel for this bone", not Source's boneMask. Sound for
  delta clips, but it is a different rule and should say so (map row 6).
- `:712-741`: no STUDIO_WORLD (world-space slerp) and no BONE_FIXED_ALIGNMENT (unaligned slerp)
  branch in the non-delta path (map row 6).
- `:1206-1226`: delta layers are applied after the base blend regardless of slot order, so layer
  order stops mattering (map row 7).
- `native/src/main.cpp:15298-15306`: `usableActionAt` runs `censusAnimationChannels` for every
  sequence of every model. It is memoised per model path, but it is O(sequences x chain) on the
  path that resolves the first entity; measure it before it becomes a frame-time cliff.
- `native/src/entity_model.cpp:409-416`: `sequenceStartTick` is the later of the
  `m_nSequence` and `m_nAnimationParity` write ticks, so a sequence change older than an unrelated
  parity write is treated as a restart at the parity tick. The dereference of `sequenceSlot` is
  safe - `readIntSlot` sets `found` only when `findProperty` returned non-null
  (`entity_model.cpp:169-175`) - so this is a semantics note, not a crash.
- `native/src/viewmodel.cpp:547-553`: the viewmodel tick is reconstructed from the sequence-start
  tick and the playback rate, with no clamp to the clip's own length (wrapping depends entirely on
  the sequence's looping flag) and no trace naming the source of the cycle. `hasCycle` stays
  false, so nothing downstream can tell a reconstructed tick from an inferred one.
- `t61-pixels.py:100-116`: the entity mask is now the union of the animation-on and animation-off
  identity frames. That widens the set of pixels treated as body and therefore dilutes the
  on-versus-off difference that F3/F4 bound. Keep one mask per comparison instead.
- `player-animation-check.sh:255`: asserts the *sequence's* animdesc delta but ignores the
  `deltaCells` the probe prints (`model_pose_probe.cpp:1753-1762`); the cell flags are what the
  aim path actually samples. Add `deltaCells == cells`.
- `native/include/animation_sequence_match.h:193-195`: the `else if (action != ReloadStart) score
  -= 30` branch is unreachable because `:193` already continues for that case. Dead code that
  implies a tolerance the selector does not have.

## 6. What one run would settle

1. `model_pose_probe --player-animation-test` on all nine classes: does every aim cell's *bone
   records* carry 0x10 inside a delta animdesc (M-2), what are the two axis parameter names
   (map row 14), and does `deltaCells` equal `cells`?
2. The same probe with the root assertion of M-1: root local Z for a standing clip and a crouch
   clip of the same class, before and after the change.
3. Three consecutive rendered frames around an attack event (M-4): entry pop, full-body hold, exit
   pop.
4. One posegrid capture with a strafing body: does the aim grid's yaw coordinate ever leave the
   neutral column (B-1)?

## 7. What is right, and should survive the fixes

- Delta animdescs now prefill identity/zero instead of the bind pose
  (`animation_decoder.cpp:664, 698-703`), which is what `CalcAnimation` does for a
  STUDIO_DELTA animation (map row 1c).
- Weight lists are read for every sequence, not only for blended ones
  (`animation_decoder.cpp:612-620`): the pointer is present regardless of blend count, and the
  arms-only masks are what make a reload layer usable at all.
- Delta layers are split out of the base blend and applied with an additive composition
  (`animation_binding.cpp:1141-1150, 1210-1226`), which is the shape of `SlerpBones`' two
  branches (map row 6).
- Blend weights are written back by slot instead of by iteration order
  (`animation_binding.cpp:1189-1194`), which fixes a real mismatch between the weight vector and
  the slot array.
- The `anim: pick` line names all four action picks uncapped (`main.cpp:15356-15366`), so a gate
  can name the clip the product would play.
- The event-to-entity mapping reuses the documented low-eleven-bits handle convention
  (`main.cpp:6445-6446` against `main.cpp:17055-17059`), so the two sides cannot disagree about
  what an entity index is.
- The channel flag constants match `studio.h` exactly (map, flag vocabulary).

## 8. Landing order

1. B-1: decide the aim policy, restore a gate on the legacy path, document the flag.
2. M-1 and M-2 with the probe evidence from section 6; move the root policy out of the decoder.
3. M-3: make the weight fields mean one thing.
4. M-4: the action layer's entry/exit, with a rendered A/B.
5. M-6 to M-9: delete or fix the assertions that cannot fail, and unflake the heading gate.
6. M-5 and the minors.
