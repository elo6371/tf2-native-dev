# Source -> native animation map (P0-4)

Scope: the fourteen Calc*/Quaternion*/blend entry points named in the P0-4 brief, plus
ExtractAnimValue, which the decoder rows depend on. This is a map, not a port log: one row per
Source function, saying what it computes, where we compute the same thing, and where the two
answers part company.

## Method

Source is the TeamFortress2 source mirror at
`D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src/` (OthmanAba/TeamFortress2). All Source
line numbers below are in `public/bone_setup.cpp` and `public/studio.h` of that mirror.

The mirror carries declarations only for the `Quaternion*` helpers
(`public/mathlib/mathlib.h`: QuaternionSlerp at :595, QuaternionSlerpNoAlign at :596,
QuaternionScale at :601, QuaternionAlign at :602, QuaternionMult at :608). Rows 11-13 are
therefore documented from their call sites inside bone_setup.cpp rather than from their bodies;
they are marked *inferred*.

No Valve source is copied into this repository. Every row states the semantics in our own words.

Our side is `native/` as of commit b8fc6b70 on `task/anim-truth`.

Verdicts: **same** = same arithmetic, same answer. **near** = same intent, different arithmetic.
**split** = different mechanism, or not implemented.

## The map

| # | Source | Our code | Verdict |
|---|--------|----------|---------|
| 1 | `CalcAnimation` bone_setup.cpp:1036-1168 | `sampleAnimDescCore` native/src/animation_decoder.cpp:650-765; chain pass native/src/animation_binding.cpp:1301-1396 | split |
| 2 | `CalcBoneQuaternion` :374-495 | rotation half of `readBoneFrame` animation_decoder.cpp:292-330 | near |
| 3 | `CalcBonePosition` :498-552 | position half of `readBoneFrame` animation_decoder.cpp:330-349 | near |
| 3b | (no counterpart: CalcAnimation has no root case) | root rewrite animation_decoder.cpp:342-347 | split |
| 4 | `CalcPoseSingle` :1929-2130 | `samplePoseGrid` native/src/animation_binding.cpp:599-660, `poseGridCoordinates` :777-870 | split |
| 5 | `Calc3WayBlendIndices` :1847-1927 | not implemented; `poseGridCoordinates` :777 + `blendPoseLayers` :870 | split |
| 6 | `SlerpBones` :1379-1517 | `applyAnimationDelta` :677-710, `applyAnimationOverlay` :712-741, `blendLocalPoses` :513-570 | near |
| 7 | `AccumulatePose` :2403-2460 | `buildAnimationSkinMatrices` blend section :1071-1240, action section :1245-1290 | split |
| 8 | `AddSequenceLayers` / autolayers :2132-2213 | not implemented (no `mstudioautolayer_t` parsing) | split |
| 9 | `QuaternionSM` :1170-1183 | non-post branch of `applyAnimationDelta` :695-700 | near |
| 10 | `QuaternionMA` :1197-1210 | post branch of `applyAnimationDelta` :695-700 | near |
| 11 | `QuaternionScale` (inferred) | `quaternionSlerp(identity, delta, w)` animation_binding.cpp:71-101, used at :697 | split |
| 12 | `QuaternionMult` (+ `QuaternionAlign`) :608 / :602 (inferred) | `quaternionMultiply` animation_binding.cpp:61-69 | same |
| 13 | `QuaternionSlerp` :595 (inferred) | `quaternionSlerp` animation_binding.cpp:71-101 | same |
| 14 | `Studio_LocalPoseParameter` :1689-1780 | grid decode animation_decoder.cpp:519-622, `poseGridAxisRoleFromName` :572, `poseGridCoordinates` :777-870 | near |
| 15 | `ExtractAnimValue` :267-372 | `readAnimChannel` animation_decoder.cpp:181-225 | near |

## Differences, row by row

**1. CalcAnimation.** Source evaluates a *normalised cycle*: it multiplies the cycle by
(numframes-1), keeps the integer frame and the fraction, and interpolates between this frame and
the next. We convert an absolute tick to an integer frame (`selectFrame`
animation_decoder.cpp:227-240) and never interpolate, so our motion is quantised to the clip's
frame grid and a 60 Hz demo of a 30 fps clip steps. Source also skips bones whose blend weight is
zero or whose bone flags fall outside the caller's boneMask, leaving the caller's existing pose
untouched for those bones; we decode every bone in the chain and gate by weight later, per layer.
Source additionally resolves a section table and a zero-frame *stall* factor while locating the
frame and cross-fades through `CalcZeroframeData`; `locateFrame` (animation_decoder.cpp:242-290)
rejects non-zero blocks outright and ignores the stall factor. Source's local-hierarchy pass
(`CalcLocalHierarchyAnimation`, driven by `mstudiolocalhierarchy_t`) has no counterpart here.

**2. CalcBoneQuaternion.** The dispatch order matches: raw 48-bit rotation, then raw 64-bit
rotation, then an animated euler set, then a no-channel fallback. Both add the bind euler only
when the channel is not a delta, and both scale the euler channels by the bone's rotation scale.
Two deviations. (a) Our no-channel fallback returns identity when *either* the channel's
STUDIO_ANIM_DELTA bit or the containing animdesc's STUDIO_DELTA bit is set
(animation_decoder.cpp:320); Source keys on the channel bit alone. (b) We have no sub-frame
`QuaternionBlend` between the two frames and no `BONE_FIXED_ALIGNMENT` correction.

**3. CalcBonePosition.** Same channel split (raw Vector48 versus three animated channels times
the bone's position scale) and the same rule that the bind offset is added only for a non-delta
channel. Same two deviations as row 2: no sub-frame lerp, and the animdesc delta bit is OR-ed
into the fallback (animation_decoder.cpp:339).

**3b. Root bone.** `CalcAnimation` has no root special case at all: the root is animated like
any other bone, and root-motion extraction lives in engine/entity code that the mirror does not
contain. Our decoder zeroes the root bone's local X and Y after decoding and restores the bind
orientation, keeping the animated Z (animation_decoder.cpp:342-347). That is our own policy
("the entity origin owns horizontal root motion"), not a Source behaviour, and it is asserted on
every model and every clip that goes through the decoder.

**4. CalcPoseSingle.** Same intent: turn a shared pose parameter into a cell index and a
fraction, sample the corners, blend. Source special-cases the four corners so that a 2x2 lookup
usually degenerates to three corners or one, with explicit zero-pose and scale shortcuts; we
always take four bilinear corners. Source also honours STUDIO_REALTIME (cycle from a real-time
clock) and STUDIO_CYCLEPOSE (cycle from another pose parameter); we only loop or clamp
(`cycleToSampleTick` animation_binding.cpp:486).

**5. Calc3WayBlendIndices.** Source turns the 2x2 into a triangle: the parity of the two cell
indices picks a diagonal, the position relative to that diagonal picks which three corners share
the weight, and the weights are barycentric. We blend all four corners bilinearly, so every
interior aim cell carries a share of the corner Source would have dropped. The 12-cell aim grid
is exactly where this surface shows.

**6. SlerpBones.** Structurally close for delta layers: the weighted delta is composed on the
left of the base for a non-post sequence and on the right for a STUDIO_POST sequence, and the
position is added without renormalising the base. The differences: Source builds the weighted
delta with `QuaternionScale` (see row 11) while we slerp from identity; Source normalises the
product inside QuaternionSM/MA and we do not; our per-bone gate is "the clip has a channel for
this bone" where Source's is the caller's boneMask; and Source's non-delta branch has two more
modes we do not implement, STUDIO_WORLD (world-space slerp) and BONE_FIXED_ALIGNMENT
(unaligned slerp). Our non-delta path is `applyAnimationOverlay`, a straight lerp/slerp toward
the layer pose.

**7. AccumulatePose.** Source accumulates one layer at a time: sample the layer, run its local
layers, slerp the result into the accumulator with the layer weight, then run the layer's
autolayers. We sample every layer first, normalise the non-delta weights, blend them n-way at
once (`blendPoseLayers`), and then apply the delta layers additively in slot order. The answers
agree for the common single-non-delta-plus-nothing case and for a single delta layer; they can
differ as soon as two or more non-delta layers are present, because an n-way nlerp is not the
same as sequential pairwise slerps.

**8. AddSequenceLayers / autolayers.** Not implemented: we never read
`mstudioseqdesc_t::numautolayers`/`autolayerindex` (`mstudioautolayer_t` studio.h:744-840,
flags STUDIO_AL_POST/:2992, SPLINE/:2994, XFADE/:2995, NOBLEND/:2997, LOCAL/:3000, POSE/:3002).
The gesture layers that Source drives this way (a pose parameter selects the layer window, a
ramp shapes the weight, XFADE compensates for a second accumulating layer) are instead driven by
CTEPlayerAnimEvent in main.cpp:15740-15850 with an explicit cycle and a weight of 1.0. Same
intent for reload/attack gestures, different mechanism and different timing: our windows come
from network events, not from the animdesc table.

**9-10. QuaternionSM / QuaternionMA.** Same composition as ours: weighted delta times base
(non-post), base times weighted delta (post), then normalise. The weight is the only difference:
Source's `QuaternionScale` versus our exact slerp (row 11). Note that at the weights the product
now uses (1.0 for the aim layer, 1.0 for the action layer) the two agree exactly, so this row
matters only for partial-weight blends.

**11. QuaternionScale.** Inferred from the two call sites: scale the vector part by the weight,
re-derive w so the quaternion is unit length, normalise. That is a chord approximation, not a
constant-speed rotation. Our `quaternionSlerp(identity, delta, w)` is the exact geodesic. The two
agree at w=0 and w=1 and disagree in between: a 90-degree delta at w=0.5 is 45 degrees for us and
about 41.4 degrees for Source. The probe's expected value (model_pose_probe.cpp:402-407, 0.38268
on the z component) bakes in our answer, so the probe cannot detect this difference either way.

**12. QuaternionMult (and align).** Same Hamilton product on the same (x, y, z, w) layout with the
same operand order, so products compose identically. Source's `QuaternionAlign` (flip the second
operand when the dot product is negative) has no standalone counterpart because
`quaternionSlerp` sign-aligns internally (animation_binding.cpp:75-79).

**13. QuaternionSlerp.** Same algorithm: sign-align, fall back to a normalised linear blend when
the dot product is near one, otherwise interpolate by angle. Our threshold is 0.9995 plus an
explicit renormalise; Source's threshold and normalisation are inside the (unavailable) body.

**14. Studio_LocalPoseParameter.** Both remap the shared pose parameter into the sequence's own
[paramstart, paramend] window and split it into (index, fraction) with the "at most
groupsize-2 as the lower cell" rule. Three deviations: Source wraps the value when the pose
parameter loops and we only clamp; Source's pose-key path (a piecewise key table) is not
implemented; and we classify the two axes by pose-parameter *name*
(move_x/move_y/body_yaw/body_pitch, `poseGridAxisRoleFromName` animation_binding.cpp:572) where
Source only ever uses the seqdesc's paramindex. A model that names its parameters differently
lands in Unmapped, so axis roles become an asset-name dependency that Source does not have.

**15. ExtractAnimValue.** Same RLE walk over (total, valid) run headers, same "hold the last
valid sample" rule when the frame lands past the end of a run, same scaling by the bone's channel
scale. Differences: Source early-outs on the {total=1, valid=1} header and asserts on a zero
total; we treat zero total and a non-positive valid count as decode errors (sound, since a
corrupt file should not be silently posed). Source also returns the *next* frame's value in the
same walk, which is what makes row 1's sub-frame interpolation cheap; we return one sample, which
is why sub-frame interpolation is missing rather than merely unused.

## Structural gaps that are not one function

Ordered by the size of the visible difference they make:

1. **Sub-frame interpolation** (rows 1, 2, 3, 15). Motion is quantised to clip frames; a 30 fps
   clip drawn on a 60 Hz demo steps every other tick.
2. **3-way aim blend instead of bilinear** (row 5). Interior aim cells carry the fourth corner.
3. **Accumulation model** (row 7). Sequential accumulate versus n-way nlerp, plus deltas always
   applied after the base set.
4. **Autolayers** (row 8). Gesture layers come from network events, not from the animdesc table.
5. **boneMask / zero-weight skipping** (row 1). We decode bones the call would skip.
6. **Section stall and local hierarchy** (row 1). Not implemented.
7. **STUDIO_WORLD and BONE_FIXED_ALIGNMENT** (row 6). Not implemented.
8. **STUDIO_REALTIME and STUDIO_CYCLEPOSE** (row 4). Not implemented.
9. **Root policy** (row 3b). Our own, inside the decoder.

## Flag vocabulary

| Meaning | Source (studio.h) | Ours |
|---|---|---|
| seq/animdesc loop | STUDIO_LOOPING 0x0001 :2972 | decoder `kLoopingFlag` animation_decoder.cpp:28 |
| seq/animdesc delta | STUDIO_DELTA 0x0004 :2974 | `kStudioDeltaFlag` animation_decoder.h:46 |
| seq post (compose on the right) | STUDIO_POST 0x0010 :2976 | `kStudioPostFlag` animation_decoder.h:48 |
| channel raw position | STUDIO_ANIM_RAWPOS 0x01 :627 | `kRawPos` animation_decoder.cpp:29 |
| channel raw rotation (48-bit) | STUDIO_ANIM_RAWROT 0x02 :628 | `kRawRot` :30 |
| channel animated position | STUDIO_ANIM_ANIMPOS 0x04 :629 | `kAnimPos` :31 |
| channel animated rotation | STUDIO_ANIM_ANIMROT 0x08 :630 | `kAnimRot` :32 |
| channel delta | STUDIO_ANIM_DELTA 0x10 :631 | `kDelta` :33 |
| channel raw rotation (64-bit) | STUDIO_ANIM_RAWROT2 0x20 :632 | `kRawRot2` :34 |

## How to re-check a row

- Pose maths and flag reading: `model_pose_probe --posegrid-selftest` (pure unit checks, no
  asset needed) and `model_pose_probe --player-animation-test --tf-root <tf> --model
  models/player/<class>.mdl`, which prints `animtable`, `animactions`, `animaim`,
  `animgrid` and the per-bone weight lists.
- Product wiring: `player-animation-check.sh` (asset-level) and `player-animation-pixels.sh`
  (rendered frames); see animation-delta-audit-2026-11-24.md for what those two do and do not
  prove today.
