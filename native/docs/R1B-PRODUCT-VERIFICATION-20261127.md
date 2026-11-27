# R1-b / R-3 product verification and HLTV unit tests (2026-11-27)

## 1. Scope and guardrails

- Worktree: `D:/TF2_Native_Worktrees/t108-anim`, branch `anim` (HEAD `6d6a6f43`).
- W1 froze `native/src/main.cpp`: this delivery adds new modules/tools only and does **not**
  edit main.cpp. The collision package is not wired into CMake yet; this run used a
  standalone MSVC compile of the new sources against the existing `native/build-nmake/tf2_core.lib`.
- `native/include/bsp_map.h` / `native/src/bsp_map.cpp` are the only pre-existing tracked
  files touched; they add `BspParser::decodeLumpBytes(...)` only (same +4/+32 lines as the
  package manifest).
- The "product-side" trace is a test-only harness (`product_harness.cpp`) over the public
  `collision_world` API, because no product hook could be added to frozen main.cpp. It is not
  a replacement for the eventual `tf2_demo_native` integration.
- **This is not a final gate PASS.** The harness is a `.scratch` test binary; it has no
  tick/target/eye state. CMake/product wiring and the hostlock rerun remain F's work; this
  report proves only the standalone collision/HLTV units.
- **Two-tier DA gate:** snakewater `startsolid=0` 905/905 strict and `startsolid=1`
  95/95 flags exact (the 5 over-tolerance rows are **not** strict PASS); sunshine is strict
  PASS (1000/1000).

## 2. Deliverable files

| File | Role | Lines |
|---|---|---:|
| `native/include/collision_world.h` | Public collision world / ray / trace API | 168 |
| `native/src/collision_world.cpp` | BSP collision lumps + Source CM_BoxTrace port | 948 |
| `native/tools/collision_world_probe.cpp` | self-test + ray-sweep CLI | 831 |
| `native/include/hltv_camera.h` | HLTV camera state/input/output and formatters | 153 |
| `native/src/hltv_camera.cpp` | pure HLTV chase camera state machine | 425 |
| `native/tools/hltv_camera_test.cpp` | standalone HLTV unit test | 530 |
| `native/include/bsp_map.h` / `native/src/bsp_map.cpp` | +decodeLumpBytes only (existing tracked files) | +4 / +32 |

Test-only helpers/evidence live in `.scratch/a1d/r1b-product/`:
`product_harness.cpp`, `compare_rows.py`, `r1b_parity.py`, `parity_split.py`, build/run
batch files, ray control file, and all outputs.

## 3. Build commands (actual)

MSVC 14.44.35207, Release, `/W4 /permissive- /utf-8 /EHsc /WX`, no warnings:

```bat
cl /nologo /std:c++17 /W4 /permissive- /utf-8 /EHsc /WX ^
  /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS ^
  /DTF2_PACKAGE_VERSION=\"0.1.0\" /DTF2_PACKAGE_VERSION_CODE=100 ^
  /I native\include /I native\third_party\lzma ^
  native\src\collision_world.cpp native\src\bsp_map.cpp ^
  native\tools\collision_world_probe.cpp ^
  /Fe:.scratch\a1d\r1b-product\collision_world_probe.exe /Fo:.scratch\a1d\r1b-product\ ^
  native\build-nmake\tf2_core.lib winmm.lib msacm32.lib
```

The HLTV test and product harness use the same source set with their own tool file.
Scripts: `.scratch/a1d/r1b-product/build-collision.bat`, `build-hltv.bat`,
`build-product-harness.bat`, `run-final.sh`.

## 4. Collision result

### 4.1 Self-test

```
SELFTEST=PASS 104/104 passed
```

Exit 0. Covers lump-bounds validation, `planenum=32769`, `MASK_SOLID`, box/general/slope
traces, start-inside, per-trace brush dedup, synthetic LZMA `LUMP_BRUSHES` decode,
fail-closed malformed VBSP, and the synthetic bevel mutation.

### 4.2 Product vs probe: 1000 rays each, exact

Fixed corpus: `D:/TF2_Native_Worktrees/t117-merge/.scratch/a1d/r1b/rays-hull.txt`
(1000 rays, sha256 `7fa14840fbe0a52a85ceeafa0d3fb6a71098947581d693708d8c590e6d2a8590`).

| map | rows | exact rows | mismatch | max_df | max normal component | startsolid mismatch |
|---|---:|---:|---:|---:|---:|---:|
| snakewater | 1000 | 1000 | 0 | 0.000000000 | 0.000000000 | 0 |
| sunshine (compressed) | 1000 | 1000 | 0 | 0.000000000 | 0.000000000 | 0 |

The product-side harness uses `loadCollisionWorldFromBspBytes` +
`traceCollisionWorldHull`; the probe uses its own CLI loop over the same public API. Both
produce the same 1000 records. The comparison log files are
`product-harness-parity-snakewater.txt` / `product-harness-parity-sunshine.txt`; the
per-row 1000-row tables are `product-vs-probe-snakewater.tsv` / `product-vs-probe-sunshine.tsv`
(the `product-vs-probe-*` name applies only to the `.tsv` tables).

The new product probe also matches the prior R1-b draft probe exactly on both maps:
1000/1000 exact rows, max_df 0, mismatch 0
(`product-parity-snakewater.txt`, `product-parity-sunshine.txt`, and the
`parity-*.tsv` tables).

### 4.3 Compressed vs decompressed sunshine

The native LZMA decode path (`cp_sunshine.bsp`) and the decompressed cross-check file
(`cp_sunshine-decompressed.bsp`, sha256
`f0434c231ed881c6f969611bea1c5e93ae203d54914034511baadaa49b22a4c8`) produce identical
1000-ray records: exact_rows=1000, mismatch=0, max_df=0. Evidence:
`compressed-vs-decompressed-sunshine.txt`.

### 4.4 DA comparison (two-tier gate)

`[DA]` dump: `/d/tmp-analyser/bsp-trace-harness/target/release/bsp_hull_dump.exe`
sha256 `0aa32e467832e424e64549d553f328c233882d642d0c93d66518b6163d0d72e8`.

| map | tier | rows | max_df | over_tol | startsolid mismatch | class mismatch | verdict |
|---|---|---:|---:|---:|---:|---:|---|
| sunshine | all | 1000 | 0.000000060 | 0 | 0 | 0 | PASS |
| snakewater | startsolid=0 | 905 | 0.000000119 | 0 | 0 | 0 | PASS |
| snakewater | startsolid=1 | 95 | 0.231135159 | 5 | 0 | 0 | flags PASS |
| snakewater | strict/all | 1000 | 0.231135159 | 5 | 0 | 0 | FAIL (known) |

The snakewater strict failure is the previously documented R1-b residual: all 5
over-tolerance rows are `startsolid=1`, and `[S]` recursive leaf traversal intentionally
does not match DA's leaf-stack fraction in those rows. Tier-2 flags are exact:
snakewater ss1 startsolid mismatch=0 / allsolid mismatch=0; sunshine ss1 18 rows both 0.
Evidence: `da-parity-snakewater.txt`, `da-parity-sunshine.txt`,
`da-split-snakewater.txt`, `da-split-sunshine.txt`, `tier2_check.py`.
Worst strict row: `ray=556` product `fraction=0.609218597 normal=0,0,1 startsolid=1`;
DA `fraction=0.378083438 normal=0.411586761,0,0.911370635 startsolid=1`.

## 5. Bevel-off negative control

### 5.1 Synthetic self-test

`ignoreBevelPlanes=true` flips the T7 box hit to `allSolid=1, fraction=0.0`; this is
already asserted inside the 104-check self-test.

### 5.2 1000-ray mutation (snakewater: must go red)

`collision_world_probe.exe cp_snakewater_final1.bsp --rays rays-hull.txt --half-extent 6 --mask 0x0200400B --ignore-bevels`
exits 0 (mutation mode), then `r1b_parity.py` against baseline reports:

```
rows ours=1000 da=1000 common=1000 max_dfraction=0.316320003 worst_ray=536 max_dnormal=1.570796327
startsolid_mismatch=0 class_mismatch=0 over_tol=15 tol=0.001 verdict=FAIL
```

Exit code of the detector: **1**. Exact trace pair:

```
baseline ray=536 fraction=0.971064568 normal=0.000000000,0.000000000,1.000000000 startsolid=0 allsolid=0
mutated  ray=536 fraction=0.654744565 normal=0.278058052,0.000000000,0.960564196 startsolid=0 allsolid=0
```

### 5.3 Sunshine: corpus limitation and dedicated control

The fixed 1000-ray corpus has **no ray whose result changes when bevel planes are ignored**
on sunshine (`bevel-parity-sunshine.txt` = PASS, max_df=0). This is a corpus property, not
a pass of the mutation: sunshine has 14,880 bevel sides but the 1000 rays do not hit a
bevel-sensitive face.

A dedicated single ray was derived from brush 757 / bevel side 4
(`rays-bevel-sunshine.txt`):

```
start=-2532.0,8376.0,105.0 end=-2532.0,8376.0,134.0
```

Baseline vs mutated:

```
baseline ray=0 fraction=0.033405174 normal=0.000000000,0.000000000,-1.000000000 startsolid=0 allsolid=0
mutated  ray=0 fraction=0.030172290 normal=0.000000000,0.015623092,-0.999877870 startsolid=0 allsolid=0
```

Detector output (exit **1**):

```
rows ours=1 da=1 common=1 max_dfraction=0.003232884 worst_ray=0 max_dnormal=0.015623729
startsolid_mismatch=0 class_mismatch=0 over_tol=1 tol=0.001 verdict=FAIL
```

Thus bevel-off is proven red on both maps, but sunshine needs the explicit control ray
because the shared 1000-ray corpus is bevel-insensitive there. This is the one deviation
from the package's assumption that the 1000-ray corpus alone suffices on every map.

## 6. HLTV camera unit tests

```
SELFTEST=PASS 1065/1065 passed
```

Exit 0. Seven groups: constants/math; clean sky; wall then recovery; target switch reset;
dead pitch 15 / height 14; zero dt and invalid tick rate; aux/fail-closed (no world,
start-solid, target 0, Hold, Refused). The test needs no collision world and no main.cpp.
Evidence: `.scratch/a1d/r1b-product/hltv-test.out`.

## 7. Known gaps / handoff notes

1. **No CMake/product link yet.** The package manifest's §3 CMake edits are still pending;
   this run is a standalone compile against `tf2_core.lib`. Do not claim a clean product
   CMake build or default-off BMP pins from this evidence.
2. **No `tf2_demo_native` hook.** The product-side harness is a test-only binary over the
   same API; main.cpp remains frozen.
3. **Snakewater DA strict residual.** 5/1000 rows are startsolid=1 and intentionally differ
   from DA's leaf-stack fraction; tier-2 flags match. Carried forward from the 2026-11-26
   R1-b report; fixing it would be an R1-b2 runtime change, not part of this unit-test task.
4. **Sunshine 1000-ray bevel mutation is a no-op.** Use the dedicated ray control above for
   the negative-control gate.
5. `bsp_map.h/.cpp` must be rebased with W1/DB-2; the package manifest records zero hunk
   overlap.

## 8. One-line result

**Standalone R1-b result (not final gate PASS): product/probe parity = 0 mismatches on 2×1000 rays; bevel-off red on snakewater
(15/1000) and sunshine (dedicated ray, 1/1); HLTV 1065/1065; DA sunshine strict PASS,
snakewater tier-2 PASS with 5 known startsolid=1 strict rows.**

## 9. File hashes (sha256)

| File | sha256 |
|---|---|
| `native/include/collision_world.h` | `d77c73d2e474bced16603c1ae0688e340c5d985b87864d37678a276d97d338ce` |
| `native/src/collision_world.cpp` | `bd95483354d93335d844bfff8b1068f9634981b3fff29bd596fcc31b1a73f999` |
| `native/tools/collision_world_probe.cpp` | `bb41396a9af69923d144e819bf96bdb4be5a372a0cb1d1bc6a37481581d5f5e3` |
| `native/include/hltv_camera.h` | `b3a8a4d825096726f31fd453201b66d156368f251294ae33be7d07cc61238e6f` |
| `native/src/hltv_camera.cpp` | `7ad654570993c6b1b118270cc1327dd137650bfd9d63a9b2e52d868a8e4ba042` |
| `native/tools/hltv_camera_test.cpp` | `00ef7c55635fd997206bc989d28799ccd139c25e486e39bf5a2c8ce1c4f0556c` |
| `native/include/bsp_map.h` | `c0bfcea6e63f715f8e3e4c63971046664d3eb67abd4648b7a6b54ee37d3d23e5` |
| `native/src/bsp_map.cpp` | `acb253f787e2bdb2c40baecbc13fc34b6ac9899cf99f38c159791c6aaaab9b5f` |
| `native/docs/R1B-COLLISION-PACKAGE.md` | `c434e91dde232579f3525eb21fee5a710d556e75bc086d13d88fe8a7f05959ca` |
| `native/docs/R1B-HLTV-PACKAGE.md` | `702aa6a6132585b722d41a2910bfcd4f6df094cf1d586dc2f1afcf679aa91d92` |
| `native/docs/R1B-PRODUCT-VERIFICATION-20261127.md` | (this file) |
| `.scratch/a1d/r1b-product/R1B-PRODUCT-20261127.patch` | `c12063c2a147276455a7b8ee090f8375ceab211e09d3d5ce0dc7434b593c8273` |

Patch contains: the two `bsp_map` tracked-file hunks plus the six new source/test files and
the two package docs (this verification report is intentionally not in the patch). It applies cleanly with `git apply --check --cached` against the t108
index (RC=0). It does **not** include the unrelated pre-existing tracked edits
(`evidence/outline/inputs/*`, `native/tools/model_pose_probe.cpp`).

## 10. Key evidence hashes (sha256)

| Evidence | sha256 |
|---|---|
| `.scratch/a1d/r1b-product/collision-selftest.out` | `4f359f060ff5b44b4fa70aca097a72d9b0c1024f12f3d73cf2e3c10405206132` |
| `.scratch/a1d/r1b-product/hltv-test.out` | `45368eae1b1d63fda9fd97ff2c8cbd42e49cd0f529b235b7ded289a61a555c18` |
| `.scratch/a1d/r1b-product/probe-snakewater.txt` | `8ff631357217ee96b618af30a79f9a564de4fe9b21c0fb69eac75957312fb21c` |
| `.scratch/a1d/r1b-product/probe-sunshine.txt` | `84426dd42fede3d660e1def667e35038774c1e14a85d456f3ad370d6813f0c0d` |
| `.scratch/a1d/r1b-product/product-snakewater.txt` | `acf7fa49b3559e2f3e719d6f8d21467d9f05d6e09947c0a893ff800530bff965` |
| `.scratch/a1d/r1b-product/product-sunshine.txt` | `ff0390d2ff32373afe95a183f51c07cf4a832881615ca72b7d9861fa267177aa` |
| `.scratch/a1d/r1b-product/product-parity-snakewater.txt` | `537045cc6528467601a90a9a3ac7b3fe1e5516ad9877468a70d77382ffac6b40` |
| `.scratch/a1d/r1b-product/product-parity-sunshine.txt` | `f13711976a1e6cd5685c3b15ce34efdea5f1449674218f96a5936ff837bf2549` |
| `.scratch/a1d/r1b-product/da-parity-snakewater.txt` | `86b8f9fb484a5741d85defdba4905d38d6c368d8819f42af11da881faf7aeac7` |
| `.scratch/a1d/r1b-product/da-parity-sunshine.txt` | `0266afbc9893837b25605400e37b11b713bfdafe0df584a7c7fbfab38dd66038` |
| `.scratch/a1d/r1b-product/bevel-parity-snakewater.txt` | `708e427212171c6101be11dedb7475f9b9b6df073a72350743a61a7fbf4880b3` |
| `.scratch/a1d/r1b-product/bevel-parity-sunshine.txt` | `93561f80da053c84aae7a73e9da5abe9c51787cc87ead42e45288f9e13351c82` |
| `.scratch/a1d/r1b-product/bevel-parity-control-sunshine.txt` | `b0151f5ea934e601e2ff882ce3f98904afc62b96962738556cecd72817c8dc79` |
| `.scratch/a1d/r1b-product/da-snakewater.txt` | `fd5a396784d30f84c3a1401870d7dbb4d488eb3e815d374f53771189c8b7a3a3` |
| `.scratch/a1d/r1b-product/da-sunshine.txt` | `ad18a9499f1136e89d5e74848b9cce8154854305949e2ba248bc1aa9de60555e` |

The 1000-row comparison tables are `parity-snakewater.tsv`,
`parity-sunshine.tsv`, `product-vs-probe-snakewater.tsv`, and
`product-vs-probe-sunshine.tsv` (121 KB each).

## 11. Branch reproducibility (`task/r1bc`)

For clean-checkout reproducibility without `.scratch/` dependencies, `native/tools/r1b_parity_verify.py`
regenerates the deterministic 1000-ray corpus (`sha256 7fa14840fbe0a52a85ceeafa0d3fb6a71098947581d693708d8c590e6d2a8590`),
generates the dedicated `cp_sunshine` bevel control ray, decompresses `cp_sunshine.bsp` in temp storage if
needed for `[DA]`, and executes:

1. `python native/tools/r1b_parity_verify.py --selftest` (`R1B_VERIFY_SELFTEST=PASS`, `rc=0`)
2. `python native/tools/r1b_parity_verify.py --probe <collision_world_probe.exe> [--product <product_harness.exe>] [--da <bsp_hull_dump.exe>]`
   - Asserts `collision_world_probe --self-test` (`SELFTEST=PASS 104/104 passed`)
   - Asserts `cp_sunshine.bsp` compressed vs decompressed (`1000/1000` exact)
   - Asserts product vs probe parity (`1000/1000` exact on both `cp_snakewater_final1.bsp` and `cp_sunshine.bsp`)
   - Asserts `[DA]` two-tier parity (`sunshine` `1000/1000` strict PASS; `snakewater` tier-1 `ss=0` `905/905` strict PASS + tier-2 `ss=1` `95/95` flags PASS)
   - Asserts `--ignore-bevels` detector returns `verdict=FAIL` (`rc=1`) on snakewater 1000 rays (`over_tol=15`) and sunshine bevel control ray (`over_tol=1`) -> `R1B_FULL_VERIFICATION=PASS` (`rc=0`).
3. Direct standalone detector mode: `python native/tools/r1b_parity_verify.py --detect <baseline.txt> <mutated.txt>` exits `1` (`verdict=FAIL`) on mutated outputs.
