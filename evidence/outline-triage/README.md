# outline-check triage — T52 team-coloured x-ray outlines

Lease: `outline-check.sh`. Branch `task/outline-triage` from `920c851d` (actual `task/merge-all` head).
Recorded red log: `evidence/pixel-repin/outline/outline-gate.log` (841 lines, committed at `313b46a0`) — `OUTLINE-CHECK=FAIL`.
Capture evidence used for the readings below: the 17:02 run left in `t117-merge/evidence/outline/` (every `.bmp` 2506566 B = 1264x661).

Verdict key: (i) real product regression, (ii) gate stale / over-strict, (iii) correct change that needs a re-baseline.

## Verdict table

| log line | reading | verdict | state |
|---|---|---|---|
| 217 | `frame size: captured frame is the size of the window it was created at = 1264x661, expected 1264x681` | (ii) gate stale | fixed in `29f4b6ca` |
| 203 | `every attach request left through a named exit (coverage balances) = 235, expected 0` | (ii) gate read four product counters nothing ever incremented | fixed in `29f4b6ca` |
| 226-228 | `viewModel took a pass slot = 0` / `pass order = 0` / `overlay ordinal before viewModel slot = 7, expected < 0` | (i) product — no ViewModel entity is ever named | open |
| 135 | `silhouettes with no body behind them (overlay on) = 12, expected 0` | (i) product — 12 of 15 sampled candidates have no world draw | open |
| 767 | `items whose region is the drawn extent = 9, expected 11` | (i) product — same bodyless population | open |
| 187-188 | `flamethrower supplied = 0` / `warhorn supplied = 0` (`>= 1`) | (i) product — both uploads refused with `0x8007000E` | open |
| 189 | `no refusal line names any of the three = 2, expected 0` | (i) product — warhorn + flamethrower refused | open |
| 190 | `E_OUTOFMEMORY 0x8007000E never appears = 20, expected 0` | (i) product — table full, no victim left | open |
| 199 | `table refused nothing at the shipped bound = 20, expected 0` | (i) product — same 20 capacity refusals | open |
| 200 | `no resident mesh was evicted = 12, expected 0` | (i) product — attach pressure evicts props | open |

## A. Frame size — (ii), fixed

The lease's `productArgs` never passed `--ui-shell`, so the Win32 shell took 20px of the client as a title bar: the window is created 1280x720, the client the frame is made at is 1264x661, while the trace's `window: created client` and the lease's expectation are 1264x681. This is exactly the a12 class of defect — `ab506ada` (12-03) and `ccfb4a78` (12-04) added `--ui-shell off --player-weapon-attach off` to the a8/a11/a12/lt-clean-matte pins for the same reason.

Fix (`29f4b6ca`): both flags are now in `productArgs` beside `--debug-camera`. An arm that wants the attach passes its own flag later in its own argv and the last one wins (`main.cpp:7269-7276`, `main_cli.h:768-778`).

## B. Attach coverage balance — (ii), fixed

`native/src/main.cpp` printed four counters that were declared, zeroed in `resetAttachMeshes`, and never incremented:

    attach: coverage requested=0 resolvedFromWorld=0 uploaded=6 refused=8 retrySkipped=0 unresolvedPath=0

The real ledger is `MeshSupplyBooks attachMeshBooks` (requests/resolvedFromWorld/retrySkipped/unresolvedPath/supplied/refused) — the same type the cosmetic population already prints correctly (`cosmetic: meshSource requested=8571 resolvedFromWorld=8554 uploaded=17 refused=0 ...`). The print now reads the books and the four dead mirrors are gone. This is a product-side reading bug, not a gate change.

## C. View model pass — (i), open

`vmOrdinal=0` on every arm; the capture tail says why:

    scene: vmAnim entity=-1 ... status=missing poseAvailable=0 ... reason=the drawn model was not resolved
      drawnModel=models/weapons/c_models/first_person_entity_model.mdl entityModelMatchesDrawn=0 ... missing=502
    scene: weaponBody entity=-1 ... refusal=noViewModelEntity observations=502 named=0 present=0 refusals=noViewModelEntity:502

Nothing in the view frame names the view entity (`m_hOwner` hole), so no view-model pass slot is taken and `on.bmp` and `vm.bmp` are byte identical (both `22b0a82330b85167...`). The flags do not touch this; the attach's `firstRefusal=ent=8:emptyWeaponHandle` / `refused=12` is the same family of unresolved entity properties.

## D. Silhouettes with no body — (i), open

At the capture tick: `scene: setInstances ... playerDraws=3 ... playerBudget=15` and `outline: draw ... submitted=15 poseWorld=3 poseBind=12 poseJoinMissed=12`. Fifteen player candidates exist, only three get a world draw (`hasMesh` false for the rest — `budget: instances` reports `rejected=missingMesh:0`, so they never even enter the instance buffer). The outline pass publishes all fifteen, so twelve silhouettes are drawn at bind pose with nothing behind them — the picture is floating name tags over empty street. The draw list's own comment claims to be a subset of what was drawn "by construction"; it is not.

Two candidate fixes, both needing a validated run: (A) intersect the sampled entity set with the drawn-body set before `buildOutlineDrawList` — but the team-colour claims are pixel based (`:2145-2148`, `:2313`) and currently pass *because* of the ghost silhouettes, so A alone may turn those red; (B) make the bodies draw (the `hasMesh` path). Not landed blind.

## E. World fixture mesh table — (i), open

`world.trace` (7.6 MB, T85 P0 fixture): 20 refusals, all `mesh result=refused stage=upload ... lastError=0x00000000 refusal=0x8007000E evictions=12`, among them the two models the gate needs supplied:

    32459.9 attach: ... c_tele_shotgun ... capacityRefusals=16
    32604.2 attach: ... c_shogun_warhorn ... capacityRefusals=17
    34375.4 attach: ... c_flamethrower ... capacityRefusals=18

while the table and the prepare budget read:

    budget: meshTable capacity=96 resident=96 evictions=12 capacityRefusals=20 resupply=12
      residentByPriority=player:38,weapon:49,overlay:9,prop:0,firstPersonOnly:0
    budget: prepare capacity=64 candidates=98 admitted=64 built=64 deferred=34 failed=0
      deferredByPriority=prop:25,firstPersonOnly:9

Mechanism: attach and cosmetic supplies upload outside the prepare admission, so they fill the 96-slot GPU table; once props are gone there is no lower-priority victim left and the upload is refused with `E_OUTOFMEMORY`. The lease wants flamethrower/warhorn supplied AND `capacityRefusals == 0` AND `evictions == 0`, which can only hold if attach demand is admitted (or reserved) inside that budget. That is a policy change in the mesh-supply architecture, not a flag; it needs its own run under the lease.

## Smallest repro

    # the whole lease (needs the delivery lock)
    bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh w11-outline -- \
      bash /d/TF2_Native_Worktrees/t126-outline/outline-check.sh

    # B, from any recorded capture
    grep -a "attach: coverage" on.trace | tail -1

    # C / D, from the on capture
    grep -a "scene: vmAnim" on.trace | tail -1
    grep -a "scene: setInstances" on.trace | tail -1
    grep -a "outline: draw" on.trace | tail -1

    # E, from the world fixture
    grep -ac "8007000E" world.trace; grep -a "budget: meshTable" world.trace | tail -1

## F. Item 5 attempt — the eviction ladder's floor (candidate diff, unvalidated)

Analysis first, because the fix only makes sense next to it:

* Prepare admits by priority — 9 player, 43 weapon, 0 overlay, 12 prop of its 64, with 25 prop and 9 first-person-only deferred. All 43 admitted weapons are the **demo's precache list**: `classifyEntityMeshPath` reads the path spelling, so every `models/weapons/**` entry ranks `HeldWeapon` whether or not a body holds it. The comment that introduces the budget (`native/src/main.cpp:9094-9113`) says the slots go to "the weapons nineteen bodies are holding"; the classification has no way to tell those apart.
* The table then fills: `residentByPriority=player:38,weapon:49,overlay:9` = 96 = capacity, `prop:0`.
* The *held* weapons arrive later, from the attach stage, and find no victim: the policy's candidate set is `rank >= WorldProp`, so bodies (0), held weapons (1) and the pinned overlay (2) are all unspendable. Protecting the overlay is right; protecting a stale precached weapon is not. Hence 20 refusals with `0x8007000E` and 12 prop evictions.

Change (`1e0408d3`, **not** the merge point; a first cut missed the admission path's call site and did not compile, which the rebuild before the lease window caught): `evictableEntityModelMeshKey(EntityMeshPriority incoming)` — the candidate set is now "a resident whose priority is no higher than the newcomer's", instead of a fixed WorldProp floor. The pinned overlay and anything the last instance update drew remain untouchable.

Expected after a lease run: flamethrower and warhorn supplied `>= 1`, no refusal line naming them, `0x8007000E` absent, `capacityRefusals = 0`. **Evictions will not be 0** — the table is genuinely oversubscribed (96 slots against 38 bodies + 49 weapons + 9 overlay, before the two held weapons arrive), so gate line 200 stays red.

Why `evictions == 0` needs a different fix: prepare has to stop spending 43 of its 64 slots on weapon models no body holds — either rank by the body's actual `m_iWorldModelIndex` (the resolution the attach already performs) or treat unheld precache weapons as props/deferred. That is a change to prepare classification, not to cache policy, and it is the follow-up that makes the two held weapons fit with no churn at all.

## State

Branch `task/outline-triage`, each commit rebuilt clean (`BUILD_EXIT=0`):

* `29f4b6ca` — **merge point**: the two capture flags and the attach ledger read from its books (items 1 and 2).
* `16d1d849` — this report.
* `1e0408d3` — the eviction ladder's floor (item 5), **unvalidated**, deliberately kept off the merge point.

Lease runs and their logs land in this directory when the delivery lock frees.

The binary parked as `.scratch-exe-29f4b6ca.exe` (sha256 `05f2e98fe600633c2e16ae81de93ee28d7c4e4c09690763948faccc86039575b`) is an **incremental rebuild of exactly 29f4b6ca's two renderer files** inside this worktree, not a clean full build: the two files were checked out from that commit, the existing objects were reused, and the tree was restored afterwards. Its purpose is only to let the corrected-argv capture cite a binary whose product code matches the merge point. The authoritative merged-head run is the lead's clean build in the integration tree.

## G. The stale proven snapshot, and the lockrun cwd trap

At 18:12 and 18:18 on 2026-12-07 two post-merge outline runs died in the harness
self-test with `FAIL the list read for entity_overlay_probe does not name
demo_header.cpp`. That sentence does not exist in the tree's gate: it is unique
to `D:/TF2_Native_Delivery/proven/outline-check.sh`, a 2026-11-24 00:51 snapshot
(196158 B) whose lines 1125-1128 assert that entity_overlay_probe's DependInfo
names `native/src/demo_header.cpp`. Three facts make that assertion false for
any tree since 2026-11-26: (1) `native/cmake/tf2-probes-core.cmake:23-24` makes
the probe from one source, `tools/entity_overlay_probe.cpp`; (2)
`native/cmake/tf2-libraries.cmake:32` compiles `src/demo_header.cpp` into
`tf2_core`, which the probe only links (`tf2-probes-core.cmake:26`) and whose
header it merely includes (`entity_overlay_probe.cpp:28`); (3) the configured
build agrees -- `CMakeFiles/entity_overlay_probe.dir/DependInfo.cmake` lists
exactly one dependency file, `native/tools/entity_overlay_probe.cpp`. The tree's
gate was already fixed for this on 2026-11-26 (commit 10cb4938) and asserts
`native/tools/entity_overlay_probe\.cpp$` instead; the snapshot predates that by
two days and cannot pass against any current build.

The same snapshot also lacks the `--ui-shell off --player-weapon-attach off`
argv that b613c759 gave the outline lease (grep finds only
`--player-weapon-attach on`), so even a passing run of it would capture with the
old invocation and could not validly re-measure items 3 and 4.

Mechanism, confirmed by the lead: `proven/tools/lockrun.sh` line 6 does
`cd "$(dirname "$0")/.."` before exec'ing the command it is handed, so
`lockrun <lock> -- bash ./outline-check.sh` resolves `./outline-check.sh` inside
`D:/TF2_Native_Delivery/proven`, i.e. to the snapshot copy, never to the tree's
gate. The two 18:12/18:18 results are therefore void, and the delivery rule is:
hand lockrun an ABSOLUTE tree path (`bash /d/TF2_Native_Worktrees/<tree>/outline-check.sh`)
or re-sync the proven snapshot first. A relative gate path silently measures the
snapshot. This worktree's own run (evidence/outline-triage/run-lead-head.log) was
launched with an absolute path and is the tree's gate.
