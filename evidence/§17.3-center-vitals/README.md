# §17.3 crosshair-centred health/ammo readout -- evidence

Date: 2026-12-07. Branch: task/hud-vitals (rebased onto task/merge-all tip 3cb1ed09).

## What shipped

* main_hud.cpp: a fourth text primitive, `text4="HP <n>   AMMO <clip> / <reserve>"`, drawn one
  text cell under the crosshair, centred on the crosshair centre, and re-centred on resize.
  It is composed by the same helper (`hudVitalsLine`) the fullscreen overlay already used, so
  wording/order/separator have one home; only the unknown-value token differs ('?' on the
  readout, '-' on the overlay, as before).
* hud-live-check.sh: the gate for it (geometry, glyph coverage, negative controls, tally,
  resize re-centre) plus a source-agreement assertion: every published text4 must equal the
  reading on the `hud: target` line of that frame, field for field, each field gated by its
  *Known flag. No absolute HP is pinned, so a corrected HP source does not red the gate -- a
  readout that stops following the source does.

## Commits

* cd054a88 `fix(gate): repair crosshair-check's stale window pin` (crosshair-check.sh only).
  Pre-existing failure, not caused by §17.3 -- see base-control.md.
* feature commit on the branch tip: `feat(hud): §17.3 crosshair-centered health/ammo readout`
  (native/src/main_hud.cpp, hud-live-check.sh, this evidence directory).

## Run (all under tools/lockrun.sh w3-hud, one lock for the whole sequence)

    rm -f native/build-nmake/.headers-stamp        # a8/a11/a12 mutation tests touch headers
    bash build-target.sh tf2_demo_native tf2_core demo_open_probe
    HUD_LIVE_CHECK_SCRATCH=.scratch/t97-hudlive/final4 \
    HUD_LIVE_CHECK_OUT=.scratch/t97-hudlive/final4-out bash hud-live-check.sh
    CROSSHAIR_CHECK_SCRATCH=.scratch/t97-hudlive/cross7 bash crosshair-check.sh
    CROSSHAIR_CHECK_SCRATCH=.scratch/t97-hudlive/cross8 bash crosshair-check.sh --mutation

| step | exit | last line | counts |
| --- | --- | --- | --- |
| build | 0 | exe sha256 9a8ba00f4485e612dbdebe201971fbf8974489219b48184c326117ba55224fbf | - |
| hud-live-check | 0 | HUD-LIVE-CHECK=PASS | 129 OK / 0 FAIL |
| crosshair-check | 0 | CROSSHAIR-CHECK=PASS | 29 OK / 0 FAIL |
| crosshair-check --mutation | 0 | CROSSHAIR-CHECK=PASS after RESTORE-OK | 30 OK / 0 FAIL, incl. "OK mutation caught by gate (dot drop went red)" |

Pinned inputs in readings.txt: exe_sha256 9a8ba00f..., gate_sha256 4abdb855...
(hud-live-check.sh), demo_sha256 308cc1453672b26dfdcc106bcb62eac4a7eea97899adc8830f51711be834607f,
tick=0 advance_tick=18000.

## Gate readings from the final run

* live (tick 0): vitals rect 496,353,272,16; text4 "HP 1   AMMO ? / ?"; glyphs 85;
  region 24,24,744,60; the readout is 272 px wide (17 cells x 16), one cell tall, centred on
  the crosshair (delta 0 <= 1), below its centre (353 >= 331), on screen (369 <= 661).
* four text primitives, all drawn, all text: `every drawn primitive is a text primitive = 4`,
  `every published codepoint has a glyph = 0`.
* verifier: frame=1264x661, line=496,353,272,16 present exactly once, outsideDiff=0,
  insideDiff=6084; negative control NEG3: the hud-off frame is rejected as a text frame
  (glyphBad=6084, outsideDiff=0).
* advance (tick 18000): 25 publishes / 116 skips (invariant: every drawn primitive is a text
  primitive, every publish carries text4); source agreement 25/25 (no disagreement), HP agrees
  with the name line on every publish; updates=25.
* resize 1264x661 -> 784x541: re-centre delta 0 (<= 1); the readout does not move vertically.
* tally: the readout ran on 141 frames of the advance capture (>= 100 floor).

## Why the old gate equalities had to be re-pinned

1. `the readout publishes three text primitives = 4, expected 3`: "primitives" counts every
   text primitive of the pass, and §17.3 adds the fourth. Re-pinned to 4; the invariant that
   matters (`every drawn primitive is a text primitive`: primitives == textQuads) is kept,
   NOT weakened.
2. `the frame carries one more text quad ... = 4, expected 5`: same cause, textQuads 3 -> 4.
   The old "textQuads == primitives + 1" note was wrong even for the old frame; the kept
   relation is textQuads == primitives == 4.
3. verifier: verify_live_pixels() now takes (x y text) triples instead of one rect + one text,
   because there are two text lines to judge; NEG3 judges the hud-off frame as a text frame
   and requires rejection.
4. advance fixture tick 9000 -> 18000: the NMake build of this worktree renders ~127 demo
   ticks per live capture (tick 18000 -> 141 calls, tick 36000 -> 282), so tick 9000 gave 71
   calls and could not reach the tally's >= 100 floor. Capture advances by demo ticks, not
   wall clock: halving --playback-speed to 4 changed nothing (still 71), so speed stayed at 8.

## A defect this gate caught while being written

The first run of the source-agreement assertion reported 11/25 agreement at tick 18000. The
readout was right: the traces are CRLF, and awk's last field on a `hud: target` line is
`reserveKnown=N`, so `rk` was "1\r" and the expected reserve always came out '?'. 14 "known
reserve" publishes were flagged although every one matched. Fixed by stripping \r from each
parsed value (hud-live-check.sh, comment says why); the re-run is 25/25.

## Files

* readings.txt -- gate's own pinned-inputs record for this run.
* hud-live-check.out -- full gate log, 129 OK / 0 FAIL, HUD-LIVE-CHECK=PASS.
* crosshair-check.out -- normal arm, 29 OK / 0 FAIL, CROSSHAIR-CHECK=PASS.
* crosshair-check-mutation.out -- red arm: dot removed, gate goes red, restore, PASS.
* base-crosshair-check.out -- base-commit control for the crosshair pin repair.
* trace-excerpt.txt -- text4 vs the source read, real HP values, plus the CRLF note.
* base-control.md -- why crosshair-check's window pin was repaired in its own commit.