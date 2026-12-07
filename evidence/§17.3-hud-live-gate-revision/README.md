# §17.3 hud-live gate — the red post-merge logs were a gate-revision mismatch

Status: **closed, not a product regression.** Written 2026-12-07 on `task/merge-all`
(worktree `D:/TF2_Native_Worktrees/t117-merge`, HEAD `61f18954`).

## Symptom

Three runs reported `HUD-LIVE-CHECK=FAIL` against the merged tree while the merged
product is correct:

| log | when | how the gate was launched |
|---|---|---|
| `native/build-nmake/final-verify/post-merge.log` | 15:47 | `./hud-live-check.sh` |
| `native/build-nmake/final-verify/hudlive-rerun.log` | 16:00 | `./hud-live-check.sh` |
| `native/build-nmake/final-verify/hudlive-direct.log` | 16:33 | `./hud-live-check.sh` |

All three print the same eight reds:

```
FAIL the published glyph count matches the published text = 85, expected 68
FAIL the readout publishes three text primitives = 4, expected 3
FAIL the hudtext glyph count matches the publish line = 85, expected 68
FAIL the pixel verifier exits clean = 1, expected 0
FAIL nothing is painted outside the published region = 996, expected 0
FAIL the pixel verifier's verdict = 0, expected 1
FAIL the disagreement stays inside the published region = 996, expected 0
FAIL the tally counts every frame the readout ran on = 71, expected >= 100
```

## Attribution — the executed gate was the pre-§17.3 revision

Every one of those eight assertion strings exists verbatim **only** in the
pre-§17.3 gate: blob `2e374388:hud-live-check.sh` = 73331 bytes, sha256
`06e3c7c3…`, which is byte-identical to the delivery copy
`/d/TF2_Native_Delivery/proven/hud-live-check.sh` (mtime 2026-11-24 00:51):

- `:748` `assert_eq "the published glyph count matches the published text"` with
  `EXPECT_GLYPHS = T1+T2+T3` (three lines, 68 glyphs),
- `:819` `assert_eq "the readout publishes three text primitives" "$T_QUADS" "3"`,
- `:821` `assert_eq "the hudtext glyph count matches the publish line"`,
- `:834`/`:835` pixel-verifier rc + `nothing is painted outside the published region`,
  with the verifier called for a **744x60** region (the three-row block),
- `:878` `the disagreement stays inside the published region`,
- `:955` `assert_ge "the tally counts every frame the readout ran on" "$A_CALLS" "100"`.

At HEAD the gate blob is `1530612b428f8091a4b9f426cf7d2af06a23cf3a53931b1c9644da41d26d3feb`
(90873 bytes) and contains **none** of them; it asserts `four text primitives`,
a vitals block inside the published region, and `EXPECT_GLYPHS = T1+T2+T3+T4`.

The red pattern is exactly "old gate reading a §17.3 product":

- product publishes four text primitives and `text4="HP 1   AMMO ? / ?"`, so
  `T_QUADS=4` vs the old `expected 3`;
- glyphs `85 = 17+12+39+17` vs the old `68 = T1+T2+T3`;
- the vitals rect `496,353,272,16` lies outside the old three-row region
  `24,24,744,60`, hence `outsideDiff=996` and `glyphCells=68`;
- 71 `hud:` live calls at the 2026-12-07 cadence (one per ~127 advanced ticks)
  vs the old `>= 100` expectation written for the earlier cadence.

A whole-block diff of the two outputs confirms it structurally: the direct-exec
log is missing the entire §17.3 vitals group (nine `vitals:`/`readout` lines) and
invokes the verifier with an 8-argument, three-line expectation. This is not one
stale constant — the executed file was an older gate.

## Green at HEAD (proof the product is fine)

Same tree, same exe (`1878f413d9020c5c40672523b9f7d700ded982d1b99dee1b81bc9e049b72f246`,
built 15:42, still valid because `61f18954` only added `hud-live-check.sh` +
`evidence/§17.3-workspace-vitals/`), launched with an explicit `bash`:

```
bash -x ./hud-live-check.sh   ->   HUD-LIVE-CHECK=PASS, 0 FAIL
  xtrace: + assert_eq 'the HUD pass publishes four text primitives' 4 4
  xtrace: + echo '  OK   the HUD pass publishes four text primitives = 4'
```

and the reading published on that run:

```
vitals: "HP 1   AMMO ? / ?" rect=496,353,272,16
OK   the readout is the source read published for that frame = 0
OK   every drawn primitive is a text primitive = 4
OK   the hudtext glyph count matches the publish line = 85
| region=24,24,744,345   outsideDiff=0   glyphCells=85   verifyOk=1
```

Independent cross-check: the w3-hud worktree ran the same gate revision
(`4abdb855`, §17.3 but before section 9) and reported
`HUD-LIVE-CHECK=PASS` with 0 FAIL.

## Operational rule (the actual deliverable of this note)

In this environment a **direct `./gate.sh` invocation did not evaluate the
checked-out gate**: four runs correlate perfectly — `bash <gate>` green with
§17.3 labels, `./<gate>` red with pre-§17.3 labels — even though
`sha256sum hud-live-check.sh` in the same shell reported the §17.3 blob.
The exec-path mechanism behind that was not identified; the practical hazard is
that a stale gate copy can silently red-line a green product, so:

1. always invoke gates as `bash <gate>` from the tree that owns them;
2. fingerprint the gate before trusting a red:

```
grep -c 'four text primitives' hud-live-check.sh   # must be 1
grep -c 'three text primitives' hud-live-check.sh  # must be 0 (0 => pre-§17.3 gate ran)
```

3. a `three text primitives` / `expected 68` / `outsideDiff=996` red means the
   pre-§17.3 gate is being executed; fix the invocation, do not chase the product.

## Reproduce green

```
cd /d/TF2_Native_Worktrees/t117-merge
grep -c 'four text primitives' hud-live-check.sh    # 1
bash ./hud-live-check.sh                            # HUD-LIVE-CHECK=PASS
```
