# Pixel pin re-baseline — 2026-12-07 (w10-pins, tree t117-merge @ 61f18954)

## Why

The renderer/model/scene-text work that landed on 12-05 and 12-06 changed the bytes of
frames whose sha256 values were pinned as `ALPHA_PIN` / `BETA_PIN` in three gates.
Attribution was established by the lead before this ticket; this directory records the
re-capture, the visual confirmation, the new values, and the triage of every other
pixel gate on the same tree.

| commit | date | what it changed |
|---|---|---|
| `0dd18cf8` | 2026-12-05 | "Integrate replay audio, workspace overlays and model fixes" — player model fixes (the old beta frame draws the player as a flat red silhouette; today's frame is textured) |
| `122b25db` | 2026-12-06 | "feat: review shot timing and pitch from demo evidence" — world-space name labels via `hudUpdateSceneText`, driven by the overlay toggle. **beta passes `--outline on`, alpha does not**, which is why both families moved but the beta bbox is ~9.5x larger |

Ruled out by the lead (byte-identical frames, do not re-run): bullet-tracer width
(`--bullet-tracer off`) and `showDamageNumbers`.

Product binary behind every frame: `native/build-nmake/tf2_demo_native.exe`,
sha256 `1878f413d9020c5c40672523b9f7d700ded982d1b99dee1b81bc9e049b72f246`
(built at merged HEAD; the only later commit 61f18954 touched `hud-live-check.sh` and
`evidence/§17.3-workspace-vitals/` only). Every gate below was run under
`bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh w10-pins -- <cmd>`; the exe still
hashed to 1878f413 after the a11/a12/bullet-tracer mutation restores, and a8 was re-run
one last time on that final binary (`a8/a8-final-rerun.log`, still `A8-MOVE-BLEND=PASS`).

Capture contract (identical in a8/a11/a12 `run_pin`): `--window-size 1280x720`
(client area 1264x681) `--quality standard`, `--hidden-window`, `--audio-disabled`,
fixture `--settings-file` / `--ui-settings-file` copies, demo
`bb841c6d…cp_snakewater_final1.dem`, `--playback-speed 8`, `--ui-shell off`,
`--player-weapon-attach off`. alpha adds `--animation-blend posegrid --player-animation off
--debug-camera 5363.8 -1102.1 5.9 4.1 0.0`; beta adds `--outline on
--debug-camera 3747 -860 73 16.7 0`.

## Verdict table

| gate | frame / tick | old sha256 | new sha256 | px diff | diff bbox | verdict | attribution |
|---|---|---|---|---|---|---|---|
| a8-move-blend-check.sh | alpha @ 64161 | `68fc0c59ea909d147c2392932018afdff0f4c711d62ce7bd2951e6a29801d82b` | `dcdd0ba75b16101cf568154a3c5f5fc4f548101282e0bd88284e4dd5121c3ad7` | 919 | (815,295)-(832,367) | RE-PINNED, gate PASS | `0dd18cf8` + `122b25db` (alpha wall/sign glyphs) |
| a8-move-blend-check.sh | beta @ 26866 | `4dc4f0517ed6b8f59019132d775d15604ed7e1952eaa546a31df56df243359c5` | `1ffb8958cb90afb3506dbf8a6d4b07c3757cb973c39f17f6010864ec138917ed` | 8737 | (378,153)-(783,338) | RE-PINNED, gate PASS | `0dd18cf8` (player model) + `122b25db` (name labels, `--outline on`) |
| a11-foot-orientation-check.sh | alpha @ 64161 / beta @ 26866 | same two pins | same new values | — | — | PASS as-is after the re-pin (no script change beyond the pins) | same frames as a8, re-captured by the gate itself |
| a12-gesture-layer-check.sh | alpha @ 64161 / beta @ 26866 / alpha `--gesture-layer off` @ 64161 | same two pins | same new values | — | — | PASS after a **gate argv fix** (no pin value touched) | `alpha_off` arm still used the pre-12-03 argv; see "a12" below |
| class-pixels-check.sh | soldier/medic/scout/demo, own ticks | none (count/relative asserts) | — | — | — | PASS as-is (rc=0, `CLASS-PIXELS=PASS`, targets expected=4 captured=4) | no sha pin in this gate |
| outline-check.sh | lease + world-model lease | none (structural asserts) | — | — | — | **FAIL — NOT re-pinned; product-side assertions reported to the lead** | 8 product assertions + 1 gate-side stale window constant (see "outline" below) |
| bullet-tracer-check.sh | tick 1920 (koth_bagel) | none (ribbon ink/width + red control) | — | — | — | PASS as-is (rc=0, `A15-BULLET-TRACER=PASS`) | ink=2731 px, thickness=8.642 px |

### How px diff / bbox were obtained

The old pin values are hashes only; the old BMPs were never committed (a8 writes to
`/d/tmp-a8-evidence`, outside the tree) and are overwritten on every run, so the old
frames cannot be re-rendered without rebuilding the product from a pre-12-05 tree.
The px-diff counts and bounding boxes in the table were measured on 2026-12-07 in the
lead's `native/build-nmake/pin-probe` run (old frame vs today's frame, thresholded
per-pixel difference) before that run's crops were cleaned up; they are reproduced here
as the recorded measurement, not as a claim this ticket re-derived. This ticket's own
evidence is the re-captured, hash-verified *new* frames in `a8/` and the gate logs.

## a8 — re-captured and re-pinned (PASS)

- Gate: `bash a8-move-blend-check.sh` under
  `bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh w10-pins -- <cmd>`
- Result: `A8-MOVE-BLEND=PASS`, rc=0 — `A8_GATE_RC=0` (full log `a8/a8-gate.log`);
  final re-run on the post-mutation binary: `a8/a8-final-rerun.log`, `A8_FINAL_RC=0`
- Lines that matter (a8/a8-gate.log):
  ```
  OK   D family alpha SAME (dcdd0ba75b16101cf568154a3c5f5fc4f548101282e0bd88284e4dd5121c3ad7)
  OK   D family beta SAME (1ffb8958cb90afb3506dbf8a6d4b07c3757cb973c39f17f6010864ec138917ed)
  A8-MOVE-BLEND=PASS
  ```
- Both arms were re-captured from scratch by the gate itself (`run_pin`) and hashed to
  exactly the values written into `ALPHA_PIN` / `BETA_PIN`.
- Visual confirmation (this ticket):
  - `a8/beta_bbox_zoom.png` (4x, bbox padded 40 px): the player is a correctly
    textured red soldier — 8278 distinct colours in the body box, 1006 distinct red
    shades — not the flat silhouette of the old pin; both world-space name labels are
    drawn (`落叶 睦`, `canis-canis familiaris / SpawnK`), which is `hudUpdateSceneText`
    under `--outline on`.
  - `a8/alpha_bbox_zoom.png` (4x): the strip that changed is a wall/sign edge whose
    emblem now renders as dark glyphs instead of a red cross; mean colour of the strip
    (83.3, 79.6, 79.0) is close to the frame mean (104.0, 94.4, 79.4), i.e. a local
    detail change, not a global lighting shift.
  - `a8/*_full.png` (full frames, downsampled), `a8/*_bbox_context.png` (bbox outlined
    on a half-size frame), `a8/hashes.txt`, `a8/analysis.json` (numeric statistics).
- Old values are kept in the gate sources as a comment line directly above the new
  pins, with date, reason and the commits above, so the history stays auditable
  in-place (the old hashes are also in this table).

## a11 — PASS as-is after the re-pin

`a11/a11-gate.log` (`A11_GATE_RC=0`, `A11-FOOT-ORIENTATION=PASS`) shows the gate's own
pin family re-captured and matching the new values, plus its OFF/ON pair and mutations:

```
OK   E family alpha SAME (dcdd0ba75b16101cf568154a3c5f5fc4f548101282e0bd88284e4dd5121c3ad7)
OK   E family beta SAME (1ffb8958cb90afb3506dbf8a6d4b07c3757cb973c39f17f6010864ec138917ed)
OK   E OFF pins SAME (108e9f875b536741a09a7cd4d6fbf5815acaaa481a13984ac121975616944fc0)
OK   E ON changes the picture (5ec33064… != 108e9f87…)
OK   F mutation clamp/rate/family went red; source restored byte-identically
A11-FOOT-ORIENTATION=PASS
```

## a12 — PASS after fixing the gate's own argv (no pin value touched)

First run: `A12_GATE_RC=1`, `A12-GESTURE-LAYER=FAIL`, one failing assertion:

```
FAIL D --gesture-layer off moved the alpha pin (rc=0 got=a76978911c27a8230a785ebbbcd5e3f831da93d3537d7a648af2de5a7b9c4b79 want=dcdd0ba75b16101cf568154a3c5f5fc4f548101282e0bd88284e4dd5121c3ad7)
```

The pin family itself passed. The failure was the **secondary `alpha_off` arm using a
stale argv**: `ab506ada` (2026-12-03) added `--ui-shell off` and `ccfb4a78` (2026-12-04)
added `--player-weapon-attach off` to the primary `alpha`/`beta` arms only, so
`alpha_off` kept capturing with the Win32 UI shell on — 1264x661 instead of the
1264x681 family pin (the shell costs a 20 px client bar, exactly what `ab506ada`
documents). Measured frame sizes in `/d/tmp-a12-evidence`: `alpha.bmp` 1264x681,
`alpha_off.bmp` 1264x661 (`on_plain/on_off/on_on` are 1264x661 for the same reason,
but they only compare among themselves, so they stay green).

Fix (this ticket): `a12-gesture-layer-check.sh` `alpha_off` arm now passes
`--ui-shell off --player-weapon-attach off` as well, with the measurement above in a
comment. This is the same bug class the arm's own comment already describes (an earlier
version of the arm omitted `--window-size`/`--quality`). Re-run: `A12_GATE_RC=0`:

```
OK   D family alpha SAME (dcdd0ba7…)
OK   D family beta SAME (1ffb8958…)
OK   D --gesture-layer off reproduces the alpha pin byte-identically (dcdd0ba7…)
A12-GESTURE-LAYER=PASS
```

This failure predates the 12-05/12-06 renderer work (it has been red since 12-03/12-04)
and says nothing about the product's gesture layer.

## class-pixels — PASS as-is

`class-pixels/class-pixels-gate.log`: `CLASSPIX_GATE_RC=0`, `CLASS-PIXELS=PASS`,
`targets: expected=4 captured=4`, product sha `1878f413…`, identity capture twice
byte-identical per class (e.g. soldier `54fb39cb…`, medic `f76c724e…`), body
pixel-share asserts green (soldier 93.68%, medic 65.70%). This gate has no sha256 pin
constants; it asserts counts and relative motion, so the 12-05/12-06 work did not
invalidate it.

## bullet-tracer — PASS as-is (plain mode)

`bullet-tracer/bullet-tracer-gate.log`: `BULLET_GATE_RC=0`, `A15-BULLET-TRACER=PASS`.
Key lines: builder contract 13 checks PASS, the four source mutations go red, the
on/off pixel pair differs, `tracer ink is a widened ribbon (ink=2731 px, thickness=8.642
px)`, the `halfWidth=0` red control fails the width assert, and the restore rebuilds to
the pinned green frame `a8fddeb5…`.

## outline — FAIL, NOT re-pinned (product-side assertions flagged to the lead)

`outline/outline-gate.log`: `OUTLINE_GATE_RC=1`, `OUTLINE-CHECK=FAIL`,
`assertions=171`. The first run had stopped in the gate's own stale-binary preflight
(headers newer than `.headers-stamp` after the a11/a12 mutation restores touched
`native/include/animation_foot_yaw.h` and `animation_gesture.h`); `bash build-target.sh
tf2_demo_native entity_overlay_probe` cleared that (`REBUILD_RC=0`, exe unchanged at
`1878f413…`) and the re-run is the one recorded here. This gate carries **no sha256 pin
constants**, so nothing here was re-pinned. Failing assertions, grouped:

1. **Gate-side stale window constant** (same 12-03 class as the a12 argv bug):
   `FAIL frame size: the captured frame is the size of the window it was created at =
   1264x661, expected 1264x681`. The gate's own lease captures do not pass
   `--ui-shell off`, while it derives the expected size from the 681-tall client area.
   Pre-existing since the shell default flipped on (12-03), independent of 12-05/12-06.
2. **Product-side, silhouettes** (candidate attribution `122b25db` "review shot timing
   and pitch"/overlay work, unproven):
   `FAIL silhouettes with no body behind them (overlay on) = 12, expected 0`
   (trace: `on.poseWorld=3 on.poseBind=12`).
3. **Product-side, world-model attach/supply ledger** (candidate attribution
   `824ea093` "perf(attach): split supplyAttachMesh CPU preparation from GPU commit",
   unproven):
   - `c_flamethrower's world mesh was supplied = 0, expected >= 1`
   - `c_shogun_warhorn's world mesh was supplied = 0, expected >= 1`
   - `no refusal line names any of the three = 2, expected 0`
   - `E_OUTOFMEMORY 0x8007000E never appears in the trace = 20, expected 0`
   - `the table refused nothing at the shipped bound = 20, expected 0`
   - `no resident mesh was evicted at the shipped bound = 12, expected 0`
   - `every attach request left through a named exit (coverage balances) = 235,
     expected 0` (ledger: `requested=0 resolvedFromWorld=0 uploaded=6 refused=8
     retrySkipped=0 unresolvedPath=0 balance-violations=235`)

Smallest repro: `bash outline-check.sh` (full gate, ~10 min under the delivery lock;
the world-model lease is the "upward multiply-held-weapons" run). These are reported as
REGRESSION-SUSPECT to the lead, not re-pinned: the assertions are structural and the
candidate commits are not in this ticket's 12-05/12-06 brief.
