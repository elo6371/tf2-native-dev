# §17.3b — the vitals readout now names the entity the camera pose came from

Task: `task-19`. Scope: `native/src/main.cpp`, `docs/reports`, `evidence/hud-target`.
Tree: `D:/TF2_Native_Worktrees/t130-hud`, branch `task/hud-target`, base commit `90b1bb35`.
The captures were taken while the change was uncommitted; the fix, this directory and the
report are one commit on `task/hud-target` on top of `90b1bb35`.

## Symptom

On a demo recorded from a player's point of view (`autorecord_2026-06-16_21-42-44.dem`),
opened in the D2D workspace with `--pane-mode 0 third`, the camera was placed behind
**entity 9** while the crosshair readout printed **entity 13**'s health and ammo:

    scene: eye ... viewEntity=9                      <- the pose
    hud: target entity=13 spectateTarget=13 health=125 clip=0 reserve=25
    hud: workspace vitals=180,300,320,16 text="HP 125   AMMO 0 / 25"

`--chase-camera` on the same demo split the same way (chase line `viewEntity=9`,
readout `entity=13`).

## Cause

The identity join in `native/src/main.cpp` (pre-fix `:17675-17684`) answered
"which entity is the camera behind" on its own, and never asked the arm that placed
the camera:

    const std::int32_t hudTargetEntity = observedPlayer >= 0
      ? observedPlayer
      : (g_workspaceCameraEnabled
          ? g_spectateDirector.targetIndex()
          : (... focusValid ? targetIndex : demoNetworkSummary.lastViewEntity));

Three facts make that wrong in the reachable configurations:

1. the workspace ThirdPerson arm (pre-fix `:23526-23538`) took its pose from
   `g_scenePovEye` (entity 9) but handed `applyChaseCamera` the director's `target`
   (entity 13) as the stated view entity;
2. `observedPlayer` is gated on FirstPerson mode (`:17343-17353`), so in the
   workspace chase the first arm cannot fire and the join falls to
   `g_spectateDirector.targetIndex()`;
3. under `--chase-camera` the same gate excludes `observedPlayer` outright
   (`!chaseCameraActive()`), even though the chase arm is what places the camera.

That also contradicted `applyChaseCamera`'s own contract note (pre-fix `:17491-17493`):
the trace reports the pose that was applied, not the target that was requested.

## Fix

Five hunks, 43 insertions / 3 deletions, one idea: **the arm that places the camera
publishes which entity it placed it behind, and the join reads that answer.**

    :585     std::int32_t g_hudPoseEntity = -1;
    :17364   if (observedPlayer >= 0) g_hudPoseEntity = observedPlayer;      // first person
    :17611   g_hudPoseEntity = g_chaseCameraHasPose ? chaseViewEntity : -1;  // --chase-camera
    :23578   g_hudPoseEntity = g_chaseCameraHasPose ? viewEntity : -1;       // workspace chase (draw time)

and the workspace draw arm now hands `applyChaseCamera` the identity it actually used:

    :23560   std::int32_t viewEntity = -1;
    :23565   viewEntity = static_cast<std::int32_t>(g_scenePovEye.entityIndex);   // POV arm
    :23571   viewEntity = static_cast<std::int32_t>(target);                      // director arm
    :23575   applyChaseCamera(renderer, targetEye, resolved, 0.0f, angles[1],
               g_sceneResolvedServerTick, viewEntity, -1, "workspace");

The join (`:17692-17712`) takes the published answer while a pose-naming context is
active, and keeps its old order everywhere else:

    const bool workspaceChaseMode = primaryPaneChaseEnabled
      && g_cameraMode.mode() == tf2::native::CameraMode::ThirdPerson;
    const bool poseNamedEntity = chaseCameraActive() || workspaceChaseMode;
    const std::int32_t hudPoseEntity = workspaceChaseMode
      ? (g_cameraDemoViewUsable && g_scenePovEye.hasOrigin
          ? static_cast<std::int32_t>(g_scenePovEye.entityIndex)
          : g_spectateDirector.targetIndex())
      : (poseNamedEntity ? g_hudPoseEntity : -1);

The `workspaceChaseMode` arm reads the pose source directly instead of the published
member because the workspace chase publishes from the **draw** site, which runs after
this scene-tick join — see "the first frame of the mode" below.

## The first frame of the mode (why the first version was not enough)

The first version published only from the three camera arms. On the very first frame
of workspace third-person the join ran before the draw-site publication, so it read a
stale ` -1` and fell back to the director target. `captures/v2-interim/fs-third-pov.trace`
keeps that failure:

    :584   hud: target entity=9  spectateTarget=-1 ...
    :739   hud: target entity=13 spectateTarget=13 health=125 clip=0 reserve=25   <- wrong
    :786   chase: tick=959 ... viewEntity=9 classSrc=workspace                     <- pose on 9
    :1118  hud: target entity=9  ...

The line order is the proof: the join's line (`:739`) precedes the first chase apply
(`:786`). The final version closes it — every target line is 9 (see
`captures/v3-final/fs3-v3-pov.trace`, 8/8).

## Evidence

Everything below was produced with `native/build-nmake/tf2_demo_native.exe`
sha256 `4b99d16c6afd73a73f4b1a3a59ba4c407db6ee2d765887d64dea7feed1e69cd4`
(4,834,816 bytes; `build-identity.txt`), against the two demos in `captures/inputs.txt`
(POV sha256 `e040fcb9…e595`, STV `40875cd2…deb0`).

* `captures/unfixed/` — the defect on the unpatched build (`c1-unfixed`, `c2-unfixed`).
* `captures/v3-final/` — the shipped fix: `c1-v3`, `c2-v3`, `c2ws-v3`, `r1-v3`,
  `r2-v3`, `r3-v3`, `fs3-v3-pov`.
* `captures/v2-interim/` — the intermediate fix, kept because it is the only record of
  the draw-time ordering residue.
* `captures/stale-binary/` — a round of captures that *looked* fixed but ran the old
  binary: the edit had not reached the compiler, so `c1-fixed` reproduces the defect
  verbatim. Kept as the counter-example that exposed the build-timestamp pitfall.
* `captures/extracted.txt` — per-trace byte sizes, sha256s and the `hud: target`,
  `chase:` and `scene:` lines each trace carries.
* `captures/pose-identical.txt` — with the clock and the stated identity stripped, the
  unfixed and fixed traces are **identical** for c1, c2 and the fullscreen third-person
  run: the fix moved the stated identity, not the camera.
* `gates/` — `hud-live-check.sh` and `tools/l14-chase-verify.sh` on the **pre-v3**
  binary; `gates-v3/` — the same two gates on the shipped binary.
* `ARTIFACTS.sha256` — the sha256 of every captured artifact, including the 16 traces
  and 7 frames that `.gitignore` keeps out of the commit (`evidence/hud-target/**/*.trace`,
  `evidence/hud-target/**/*.bmp`, same rule as T14/T23/T26: frames and traces are
  machine output, the readings and the hashes are the evidence). Both rule and reason
  are written into `.gitignore` beside the pattern. The traces' contents are not needed
  to re-check the claims: `captures/extracted.txt` already carries the `hud: target`,
  `chase:` and `scene:` lines verbatim, and the six frame hashes re-appear in the
  tracked gate output below, so a regenerated artifact can be compared byte for byte.

Gate results on the shipped binary: `HUD-LIVE-CHECK=PASS` (136 `OK`, 0 `FAIL`, the
published readings identical to the pre-v3 run apart from `exe_sha256`) and
`L14-CHASE=PASS` (12 `OK`, all six `capture.bmp` hashes unchanged from the pre-v3
run: `368fa73f…`, `85f9f292…`, `7a64ecec…`, `6b91aa34…`, `7693df6b…`, `b28e1c31…`).

## Not covered

* The 16 traces and 7 frames stay on disk by the T14/T23/T26 rule; `ARTIFACTS.sha256`
  carries their sha256 and `captures/extracted.txt` carries the lines they attest.
* The fullscreen name readout (`text3` on the `hud: live tick=0` line) changed between
  the pre-fix and the fixed binary at tick 0 (`NAME cry  HP ?  ?  ?` ->
  `NAME cry  HP 200  SOLDIER  RED`). It is recorded, not explained — see the report.
* The STV fixture used here (`sunshine.dem`) lives in the lead's worktree and is cited
  read-only; no copy was made.
* `.scratch/hud-workspace-dec08/workspace.trace` (an STV third-person run) does enter
  the mode the bug lives in, but on that demo pose and identity coincide at entity 2, so
  it could never have exposed the split.
