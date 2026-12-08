# S18.1 -- POV interpolation: a recycled slot is resolved by the scene tick

**Owner:** w12-interp
**Branch:** `task/interp-default`
**Worktree:** `D:/TF2_Native_Worktrees/t127-interp`
**Base:** `327427fc` (`Fix replay HUD crosshair and vitals in the D2D workspace`)
**Status:** fix implemented and green. Unit probe 148 assertions; ca02b PASS with re-pinned
series=4222 / dormant=1299; verify-fast PASS; the product path measured OFF/ON/mutation/restore
by `.scratch/s18-window.sh` (0 ambiguous on, 38,936 mutant, restore byte- and binary-identical).
a8-move-blend and a12-gesture-layer are independent of this change and are recorded as not run.

---

## 0. What the task said, and what was actually left to do

The task list framed §18.1 as "make the playback default real". **That default already
exists** and it came in with `f37ff5c6`:

- `native/src/main.cpp:8267` — `const bool interactivePlayback = cameraScriptPath.empty() && !hiddenWindow && captureTick < 0;`
- `native/src/main.cpp:8293-8294` — `const bool defaultPlayerInterp = interactivePlayback && !tf2::native::main_internal::g_cliEntityInterpSpecified;`
- `native/src/main.cpp:8300` — passes `defaultPlayerInterp || g_cliEntityInterp` as `entityInterp`, and `defaultPlayerInterp` as `entityInterpPlayersOnly`.

`native/src/main_cli.h:170` (`inline bool g_cliEntityInterp = false;`) is therefore only the
**non-interactive** default, not the player default. Committing a "flip" here would have been
a no-op commit claiming a fix, so the deliverable was re-framed (lead, `m00633`) as the real
defect below, or a documented finding.

## 1. The real defect: a recycled slot could never blend

`buildEntityInterpIndex` (`native/src/entity_interp_view.cpp`) keys series by
`(generation << 16) | entityIndex` and then copies, for every slot, **the whole lifetime
list** into `index.slotSeries[slot]` — literally `index.byEntity[slot]`.

The product caller never has a generation. `native/src/main_entity_snapshot.cpp:7-39`
walks slots and hands `*seriesIds` to `entityInterpBracketAtSeries`, which refused whenever
the list was not exactly one entry:

```cpp
if (seriesIds.size() != 1u) { bracket.reason = "ambiguous"; return bracket; }
```

So a slot that had ever been recycled could not blend **at all** — not on a stale tick, not
on a live one. On the gate demo that is 507 slots of 528.

## 2. The fix

`native/src/entity_interp_view.cpp` gained `lifetimeAtTick()` and the refusal was replaced
by a resolution:

- exactly one lifetime whose `[firstTick, lastTick]` **contains** the scene tick -> use it;
- zero -> `reason="no-lifetime"` (the tick predates every retained row; fail closed, do not guess);
- two or more -> `reason="ambiguous"` (a genuine overlap; still refuse).

Inclusive at both ends, because a hold *at* `lastTick` is legal. The reasoning is that
lifetimes of one slot are disjoint in tick — Source only recycles a slot after the old entity
is gone — and the list alone cannot say which lifetime a caller means, but the list is not all
the caller brings: it brings a clock. Picking the newest would still be a guess that a stale
scene tick exposes; picking by the tick is not a guess.

Untouched, deliberately: `interpolatedTransform` (the generation path), `resolveBracket`,
the hold/blend channel masks, `formatEntityInterpBracketTrace`, and the caller in
`main_entity_snapshot.cpp`. The fix lives in the view because the view is where the question
is asked.

## 3. Static proof that OFF cannot move (stated before measuring)

- **OFF never reaches the new code.** `--entity-interp off` leaves `g_cliEntityInterp` false
  and `g_cliEntityInterpSpecified` true, so `main.cpp:8300` passes `entityInterp=false`;
  `demo_session.cpp:136-183` never enables `entityTransformLimits`, never calls
  `buildEntityInterpIndex`, and never emits `interp: index rows=`; `main.cpp:17096` gates the
  interpolator on `g_entityInterpLimits.enabled`, so `interpolateSceneEntities` is not called.
  Section A of the window script therefore asserts **exactly zero** bracket lines and
  **exactly zero** index lines — a structural assertion, not a count that could drift.
- **The series-side pins cannot move.** ca02b's scan calls `interpolatedTransform(...)` with
  `series.generation`, so `findEntityInterpSeries` takes the `(generation<<16)|entityIndex`
  key and the new by-tick branch is unreachable (the list length is 1). The change only
  alters what happens when the list has more than one entry, which the series arm never
  produces. A capture coming back equal is therefore **confirmation, not proof** — it is
  written that way here on purpose.

## 4. The fixture has the defect, and the mutation moves it

Slot-side census added to `native/tools/demo_open_probe.cpp` (the product's own question:
`entityInterpBracketAtSeries` with the whole lifetime list and no generation, asked at each
slot's mid tick):

| reading | pre-fix (mutation m1) | fixed |
|---|---|---|
| `entity_interp_slot_brackets` | 528 | 528 |
| `entity_interp_slot_multi_lifetime` | 507 | 507 |
| `entity_interp_slot_resolved` | 21 | 53 |
| `entity_interp_slot_recycled_resolved` | **0** | **32** |
| `entity_interp_slot_no_lifetime` | 0 | 475 |
| `entity_interp_slot_ambiguous` | **507** | **0** |

The mutation (suite convention: reintroduce ONE defect, rebuild, require the reading to move
away, restore, prove the restore) restores exactly the pre-fix refusal. It moves the intended
counters and nothing else: `series=4222` and `dormant_brackets=1299` are identical in both
builds, and the gate's own `check=PASS` does not move. Restore was proven byte-exact
(`04bb4b32…`) and the rebuilt binaries returned to the same shas.

**507 of 528 slots carry more than one lifetime.** This is not a marginal count; it is the
majority case on this recording, and before the fix none of them could blend.

## 5. Re-baselined pins (and why the drift is not mine)

`ca02b-entity-interp-check.sh`:

- `PIN_ASSERTIONS 146 -> 148` — `entity_interp_view_probe.cpp` gained 2 assertions (a
  recycled slot resolved by scene tick; a genuine two-lifetime overlap still refusing). A
  fixture's own bookkeeping, not a moved pixel.
- `PIN_SERIES 4160 -> 4222`, `PIN_DORMANT_BRACKETS 1303 -> 1299` — measured, and **not**
  caused by S18.1. Proven by building `demo_open_probe` twice from the same tree, differing
  only in `native/src/entity_interp_view.cpp` (HEAD's copy vs the fixed copy): both read
  `series=4222 dormant=1299`, while the slot-side counters moved exactly as designed. The
  drift belongs to the commits that changed the sample readers since the 2026-12-01
  measurement: `4e756613` (perf(scan) Stage 1 fast bits, stream cursor, single-pass tracks,
  baseline cache), `660ef3a5` (A7 EntityFieldCache), `1f820f4c`, `7b9a2e61`, `c76948eb`.
  Evidence: `evidence/interp-default/probe-scan-prefix.txt`, `probe-scan-fixed.txt`.
- `PIN_PARENT_BRACKETS=0` unchanged — still a real reading on this recording (no live
  parented pair), still pinned so a recording change stays visible.

Emptying a pin would also have been silent-legal here (`pin_optional` prints
"TODO: pin after first locked run" and does not fail), which is exactly why re-pinning with
the measurement is better: an empty pin makes the next drift invisible.

## 6. A build trap worth recording

`ops_edit_file` preserves a file's mtime, so `build-target.sh`'s header-stamp guard
(`native/build-nmake/.headers-stamp`) sees nothing newer than the stamp and **skips the
recompile** — the first post-edit build linked stale objects and the probe reported the old
behaviour. Any scripted build of an edited source must `touch` it first. Both
`.scratch/s18-window.sh` and `.scratch/s18-prefix-baseline.sh` do.

The mirror-image failure is a restore that puts the source back but leaves the previous
mutant exe on disk (`outline-check.sh:556-574`, D-101). The window script therefore pins the
**product binary sha** before the mutation and requires the rebuilt restore to reproduce it,
not just the source sha.

---

## 7. The product path, measured

ca02b is probe-only: its scan walks brackets from the **series** side, always with a
generation, so it never asks the question the product asks. The proof that the fix works where
it matters therefore comes from the product's own trace, under the shared host lock, with
`.scratch/s18-window.sh` (four sections, exit 0 only if every reading holds).

```
S18-WINDOW=PASS ticks= 1200 3600 7200 brackets_on=3 lerp_on=3 ambiguous_on=0
  ambiguous_mutation=38936 moved_ticks=3
  product=2ce91a3afbf8d367a5e1a4f72c2842229a94d4b96d546797e1c0dcb2001b13e0
  off_bmp=74c80daed3d5e3702feb35baa2f2c257d79dfdfb2f40c0742184c5ca8bf94fd9
```

**A — OFF builds no bracket at all.** Structural, so it is asserted as an exact zero:

```
off tick=1200 rc=0 brackets=0 index_lines=0 ambiguous=0 bmp=74c80dae…
```

The only `interp` text in `off.trace` is the `perf:` line's `interpMs=0.00` field, ten
times: the interpolator was never entered. This is the shape of assertion a count can keep
honest — "no bracket exists" cannot drift into "a few brackets exist".

**B — ON blends, and never refuses.** Three ticks, 62,004 brackets:

```
on tick=1200 rc=0 index=1 brackets=6610  lerp=20  hold=6590  no_lifetime=3584  ambiguous=0
on tick=3600 rc=0 index=1 brackets=18967 lerp=51  hold=18916 no_lifetime=9988  ambiguous=0
on tick=7200 rc=0 index=1 brackets=37427 lerp=110 hold=37317 no_lifetime=19756 ambiguous=0
```

A resolved blend, verbatim:

```
interp-bracket: ent=11 src=lerp reason=ok tickA=11184 tickB=11186 frac=0.500
  origin=1 angles=1 prev=(193.79,-1912.03,269.26) curr=(194.09,-1912.03,269.26)
```

`no_lifetime` is the fail-closed branch doing its job: those slots are asked about at a tick
that precedes every row the recording retained for them, so there is nothing to blend and the
integer snapshot is left alone. It is reported, not hidden, and it is not a refusal.

**C — the mutation goes red on the product trace.** The pre-fix refusal restored, rebuilt, and
the same three ticks re-captured:

```
mut tick=1200 build_rc=0 rc=0 brackets=6610  lerp=20  ambiguous=4018  no_lifetime=0
mut tick=3600 build_rc=0 rc=0 brackets=18967 lerp=51  ambiguous=11687 no_lifetime=0
mut tick=7200 build_rc=0 rc=0 brackets=37427 lerp=110 ambiguous=23231 no_lifetime=0
```

**ambiguous 0 -> 38,936**, and the mutant line shows why that number is the defect rather than
a cosmetic difference:

```
interp-bracket: ent=40 src=hold reason=ambiguous tickA=-1 tickB=-1 frac=0.000 origin=0 angles=0
```

`tickA=-1` — the refusal returns before any tick is chosen, so the slot gets no blend at all.
The bracket counts (6610 / 18967 / 37427) are **byte-identical** between the fixed and mutant
runs: coverage does not move, only the verdict. That is the cleanest shape a mutation can take.

**D — the restore is proven twice.** Source and binary, because a restore that puts the source
back and leaves the mutant exe on disk is the failure this repo has already recorded
(`outline-check.sh:556-574`, D-101):

```
OK   D source restored byte-identically (04bb4b32ad2b2bb86a407f307ab3ca0e6046ad1eee06d984a5b0c970fdc0191a)
OK   D restored product is the pre-mutation binary (2ce91a3afbf8d367a5e1a4f72c2842229a94d4b96d546797e1c0dcb2001b13e0)
```

## 8. Gates

| gate | what it covers | reading |
|---|---|---|
| `ca02b-entity-interp-check.sh` | the interp view, probe-only, no lock | **PASS** series=4222 dormant=1299 parent=0 check=PASS |
| `verify-fast.sh` | tier-1 build + six self-tests + gate registry | **PASS** assertions_ok=43, gates=118 |
| `.scratch/s18-window.sh` | the product path, OFF/ON/mutation/restore | **PASS** 0 ambiguous on, 38,936 mutant |
| `a8-move-blend-check.sh` | move blend + two registered pin families | not run — independent of S18.1, scheduled separately |
| `a12-gesture-layer-check.sh` | TE gesture layer + pin families | not run — independent of S18.1, scheduled separately |

ca02b's arms, with the arm that used to be dead now alive:

```
OK   self-test OK (148 assertions)
OK   assertion count 148 matches PIN_ASSERTIONS
OK   red control caught the invalid parent (rc=1)
OK   scan rc=0 / check=PASS / series=4222 > 0 / dormant_brackets=1299 > 0 (coverage precondition)
     / dormant_violations=0 / parent_violations=0 / lerp_found=1
OK   series=4222 matches the pin / dormant_brackets=1299 matches the pin / parent_brackets=0 matches the pin
OK   check=FAIL / dormant_brackets=0 / rc=1
```

a8 and a12 are recorded as **not run**, not as passed. They are independent gates with their own
rebuild-and-mutate cycles, they capture with the product binary, and running them in the same
window as section C would have meant capturing with a mutant exe. Their omission is a
sequencing decision, not a coverage claim.

## 9. What this changes, and what it does not

- **Changed:** a slot whose tick falls inside exactly one of its lifetimes now resolves to that
  lifetime and blends. A slot with two lifetimes genuinely overlapping at the tick still
  refuses as `ambiguous`, and a slot whose tick precedes every retained row still fails closed
  as `no-lifetime`. On the pinned recording 507 of 528 slots carry more than one lifetime, and
  32 of them resolve that could not before.
- **Unchanged:** the generation path (`interpolatedTransform`), the series-side pins, the
  bracket format, the channel masks, the caller in `main_entity_snapshot.cpp`, and the
  non-interactive default in `main_cli.h:170`.
- **Not claimed:** that the default flip was this task. It was not — it landed in `f37ff5c6`
  and section 0 records where.

---
