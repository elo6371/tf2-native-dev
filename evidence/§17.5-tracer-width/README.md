# §17.5 — bullet tracers widen from 1 px to a ribbon

Status: **PASS** — product gate `bullet-tracer-check.sh` prints `A15-BULLET-TRACER=PASS`, exit 0
(run under the shared verify lock; see `gate.log`).

## Problem

Bullet tracers were drawn as `D3D11_PRIMITIVE_TOPOLOGY_LINELIST`. D3D11 has no line-width
rasterizer state, so every tracer was exactly **1 physical pixel** at every resolution and
distance (measured below: ink 326 px, max row run 1, thickness 1.0 px).

## Fix — route (a): world-space 6-vertex ribbon + TRIANGLELIST

Reuses the existing gameplayFx camera-facing quad rule (`native/src/native_renderer_overlay.cpp:781-799`):
`side = normalize(cross(along, middle - eye))`, `half = side * 0.5 * width`, 6 vertices per segment.

* `native/include/native_renderer.h:429` — `BulletTracerSegment` gained `float halfWidth = 0.0f;`
  (0 = degenerate strip = the gate's red control).
* `native/include/native_renderer.h:2844` — validated segments are kept in `bulletTracerSegments_`.
* `native/src/native_renderer_overlay.cpp:897-931` — `setBulletTracerSegments` now only validates
  (finite checks + alpha clamps, unchanged) and stores segments; vertex count = segments * 6.
* `native/src/native_renderer_overlay.cpp:933-1053` — `drawBulletTracerPass` builds the quads at
  DRAW time and issues `TRIANGLELIST` (`:1040`). Build-at-draw is required: a camera-facing strip
  must use THIS pane's `frameEye_` in a split frame (same reason as `native_renderer_overlay.cpp:676-679`).
  The pass keeps its blend state, depth state and the `overlay.bullettracer.createbuffer` fault key.

Route (b) — pixel-space expansion in `overlayVertexSource` — was rejected: it needs `NORMAL0` in the
pass input layout plus shader edits and adds no evidence.

## Width constant is UNVERIFIED

`native/src/bullet_tracer.cpp:20-34` `kTracerHalfWidth = 0.5f` (map units), assigned at
`native/src/bullet_tracer.cpp:163`. There is **no [S] source** for the on-screen width of a TF2
tracer: retail tracer width is a client renderable/material quantity, absent from
`source-sdk-2013` and `_refs/TeamFortress2/tf2_src`; no retail footage was available offline to
calibrate against. The constant is world-space, so thickness naturally attenuates with distance.
`TODO(§17.5-followup)` in the source keeps calibration open.

## Before / after (gate camera, tick 1920, koth_bagel)

| build | ink px | max row run | bbox | thickness px | on.bmp sha256 |
|---|---|---|---|---|---|
| BEFORE 1 px LINELIST | 326 | 1 | 2x326 | 1.000 | `dec73b1f58297ea10674e3892427cbc95759796e325c13a8992fba05443354f7` |
| AFTER ribbon 0.5 | 2731 | 17 | 17x316 | 8.642 | `a8fddeb51c5c4987167dc9cbbd144d12f691561cf6a342c22eda7f22ef7216d4` |

`--bullet-tracer off` frame is byte-identical in both builds (`948f2f9b2441cb10ea46158196c475565bdf934251b9ac2a932322ab42d75103`),
so nothing outside the tracer path changed. Segment count and the alpha/colour contract are
unchanged: `tracer: tick=28588 segments=1 window=40 events=1 expired=0 missing=0 filter=0`.
Details: `before.txt`, `after.txt`.

## Gate additions (`bullet-tracer-check.sh`, 355 -> 529 lines)

* A: `segments_carry_uniform_positive_half_width` (13 checks total) — every built segment carries the
  same positive half width.
* C: real width assertion — `WIDTH_MIN_INK=900`, `WIDTH_MIN_THICKNESS=3.0` (`:367-368`) with a
  stdlib BMP probe (`:369`, written to `$OUT/tracer_width_probe.py`), measured on the `--bullet-tracer
  on` frame vs the `off` frame (`:445-452`). The 1 px baseline (326 px / 1.0 px) cannot pass.
* C red control (`:459-517`) — patch the builder to `halfWidth = 0.0f`, rebuild, re-capture, and
  require the width assertion to FAIL (measured 0 px / 0.000 px), then restore + rebuild + require
  the restored frame to be byte-identical to the pinned green frame. See `red-control.txt`.

## Residual risk (out of this task's write scope)

Ten other repo gates capture the same `koth_bagel` demo (`camera-ui-check.sh`,
`capture-sequence-check.sh`, `gameplay-fx-check.sh`, `map-material-matrix.sh`,
`map-overview-check.sh`, `p4-fx-aura-check.sh`, `pane-pip-check.sh`,
`playback-error-paths-check.sh`, `source-tv-coverage-check.sh`, `bullet-tracer-check.sh`).
`settings_.bulletTracer` defaults to on, so any of their capture ticks inside a 40-tick post-fire
window will now contain the widened ribbon and their pinned frame hashes may need re-pinning.

## Reproduce

```
bash /d/TF2_Native_Worktrees/_scratch/w4run.sh /tmp/gate.log -- \
  bash <worktree>/bullet-tracer-check.sh
```

`gate.log` in this directory is the complete console output of the run that produced the numbers above.
