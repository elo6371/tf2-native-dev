# §17.3 follow-up: the workspace arm of the vitals rule cannot be captured

Task-9. The §17.3 gate proves the crosshair-centred health/ammo readout is the published
text for 25/25 advance samples, but those runs exercise the HUD target rule's spectate
arms only. This directory records the follow-up: (1) the rule's workspace arm is not
executed by any capture and cannot be, without input injection; (2) a durable section 9 in
hud-live-check.sh re-reads the prerequisites out of every trace and names the arms the
25/25 agreement actually covers; (3) one granted self-terminating visible-window capture
reaches the workspace shell and publishes the readout in a real window, but still takes the
first-person arm, which is the trace line that shows why the workspace term stays unproven
by execution.

## The rule and its arms

native/src/main.cpp:17661-17667:

    const std::int32_t hudTargetEntity = observedPlayer >= 0
      ? observedPlayer
      : (g_workspaceCameraEnabled
          ? g_spectateDirector.targetIndex()
          : (g_spectateDirector.focusValid() && g_spectateDirector.targetIndex() >= 1
              ? g_spectateDirector.targetIndex()
              : demoNetworkSummary.lastViewEntity));

Arms, in precedence order:

1. POV: observedPlayer >= 0.
2. workspace: g_workspaceCameraEnabled -> director target.
3. spectate fallback: focusValid() && targetIndex() >= 1 -> director target.
4. last: demoNetworkSummary.lastViewEntity.

observedPlayer is only filled when the camera is a first-person eye
(native/src/main.cpp:17329-17338: needs !g_debugCamera && !chaseCameraActive() &&
!g_workspaceDeathCamera.valid && g_cameraMode.mode() == CameraMode::FirstPerson, then
g_scenePovEye.entityIndex when the demo view is usable, or a relay target with a pose).
The classic capture launch is --debug-camera, which forces observedPlayer = -1, so the POV
arm is out too and the spectate arms are what the gate reads.

g_workspaceCameraEnabled needs an interactive launch (native/src/main.cpp:8259-8260):

    const bool interactivePlayback =
      cameraScriptPath.empty() && !hiddenWindow && captureTick < 0;
    g_workspaceCameraEnabled =
      interactivePlayback && g_d2dShellMode && !g_debugCamera && !g_chaseCamera;

## Why every capture launch has the workspace arm off

hud-live-check.sh runs six launches through run_capture (hud-live-check.sh:365-387) and
all of them are --hidden-window with an explicit --capture-tick (0, or 18000 for the
advancing run). Both halves of interactivePlayback are therefore false in all six, and the
workspace term cannot be selected. The host rule line at hud-live-check.sh:87-90 states the
same constraint from the other side: the harness may not leave a visible window open.

Section 9 reads this back out of the traces of the same run (gate-traces.txt):

    live/off/suppress/resized/live2: mode: ... window_visible=0 hidden=1 ...
                       capture: armed requested=0 frame_tick=0 frames=0
                       viewmodel: first-person hold suppressions=1 mode=0 debugCam=1 hidden=-1
    advance:            mode: ... window_visible=0 hidden=1 ...
                       capture: armed requested=18000 frame_tick=18000 frames=139

## What the 25/25 agreement covers

- tick-0 runs: spectateTarget=-1 focusValid=0 -> hudTargetEntity is the lastViewEntity arm
  (hud: target entity=1 ..., and the published vitals are HP 1 / AMMO ? / ?).
- advancing run: after the director has a target, entity=2 spectateTarget=2 focusValid=1
  -> the director-target arm (vitals HP 14 / AMMO 1 / 19, later HP 236 / AMMO 4 / 19).
- Not covered, before or after: the workspace arm (off, see above) and the POV arm
  (--debug-camera keeps observedPlayer = -1). §17.3's readout is proven for the two
  spectate arms only.

## The one granted visible-window capture

Lead granted exactly one self-terminating visible-window run. Command (other settings in an
isolated fixture dir; no --hidden-window, no --capture-tick):

    TF2_NATIVE_WINDOW_SIZE=1280x720 TF2_NATIVE_TRACE=<trace> timeout 60 \
      native/build-nmake/tf2_demo_native.exe --tf-root <tf> --audio-device 6 --audio-disabled \
      --settings-file <isolated.ini> --ui-settings-file <isolated ui.ini> --ui-shell-d2d on \
      --hud-live --playback-speed 8 --demo <cp_snakewater demo> --capture-frame <bmp>

Result: VISIBLE-PROBE-RC=0 WALL=30s BITMAP_BYTES=2506566. The trace has the window
lifecycle (workspace-firstdraw.trace, excerpt in probe-trace.txt):

    670: 28832.3 mode: window_created=1 window_visible=1 hidden=0 audio_mode=disabled
    672: 28889.2 ui: shell active=1 toolbar=1 statusbar=1 fullscreen=0 panel=1
    684: 28918.5 hud: target entity=1 spectateTarget=-1 focusValid=0 health=1 healthKnown=1
    1066: 29142.7 scene: camera mode=first-person target=1 follows=1 holds=1 freeze=0 ...
    1074: 29150.4 hud: live tick=8 ... text4=HP 1   AMMO ? / ?
    1077: 29150.5 capture: armed requested=-1 frame_tick=8 frames=0
    1277: 29293.1 capture: frame width=1264 height=661 dpi=96
    1316: 29293.3 camera: summary mode=first-person modeChanges=0 ...

The frame (workspace-firstdraw.png, 1264x661, sha256
f2ad3b13eacfad7c8bb3c49b3880f69e139bb946bc0447a9b70169a7b1a9e09b) is not a startup
screen: it is a first-person cp_snakewater demo view with the T97 HUD (TIME 10:00 PAUSED,
RED 0  BLU 0, NAME canis canis familiaris  HP 1 ? ?), the §17.3 vitals HP 1 / AMMO ? / ?
under the crosshair, and the R1-R5 timeline bar. So the run did reach the D2D workspace
shell with a real visible window, published the readout to it, and self-terminated (rc=0;
the window existed from 28832.3 ms to process exit, about 0.5 s; the first ~28 s were the
demo load with no window).

What it does NOT prove: the workspace term. The same frame says scene: camera
mode=first-person and spectateTarget=-1. If the workspace arm had been taken,
hudTargetEntity would have been -1 and the readout would have printed HP ? (readPlaybackHud
has no state for entity -1); it printed HP 1, so this run took the first-person arm (POV or
lastViewEntity -- both evaluate to 1 here), exactly as the rule predicts when
observedPlayer >= 0.

The workspace arm needs a FreeLook primary camera while interactivePlayback stays true.
g_cameraMode becomes FreeLook only through the camera.freeFly key action
(native/src/main.cpp:293-302; the run's own key list says f9=camera.freeFly) or through
applying a camera bookmark (native/src/main.cpp:2653-2665; bookmarks load from settings at
native/src/main.cpp:5395, but jumping needs an F1 key). --first-person off only drops the
view-model hold (native/src/main.cpp:1825), it does not change the camera mode;
--debug-camera and --camera-script set FreeLook but are precisely what disables the
workspace/interactive path (native/src/main.cpp:8260 / 8259). A workspace death camera
would also clear observedPlayer, but it needs a death while the interactive window is
playing. Conclusion: no unattended capture can execute the workspace arm without input
injection, so it stays unproven and section 9 now says so in the tree instead of leaving a
silent gap.

## Section 9 in hud-live-check.sh (durable value)

Added before the readings block: === 9 the workspace arm of the vitals rule is not executed
here ===. ws_audit() reads the three ingredients out of a trace and counts violations
(visible!=0 or hidden!=1, requested missing or < 0, debugCam != 1); a hand-written
visible-window first-draw trace is the negative control and must count 3 violations; the
six gate traces must count 0. It then names the arms: the tick-0 trace leaves the
lastViewEntity arm, and advance.trace takes the director-target arm (focusValid=1,
spectateTarget != -1, entity == spectateTarget).

Section 9 output in this run (hud-live-check.out:173-192), all OK:

    reading live: visible=0 hidden=1 requested=0 debugcam=1 bad=0
    reading off: visible=0 hidden=1 requested=0 debugcam=1 bad=0
    reading suppress: visible=0 hidden=1 requested=0 debugcam=1 bad=0
    reading resized: visible=0 hidden=1 requested=0 debugcam=1 bad=0
    reading live2: visible=0 hidden=1 requested=0 debugcam=1 bad=0
    reading advance: visible=0 hidden=1 requested=18000 debugcam=1 bad=0
    reading tick 0: focusValid=0 spectateTarget=-1
    reading advance: entity=6 spectateTarget=6 focusValid=1
    reading: workspace arm unreachable in 6 run(s) (hidden=1, tick pinned, debugCam=1)

The rest of the gate is unchanged: 192 lines, sections 1-9, HUD-LIVE-CHECK=PASS, and the
25/25 spectate assertion was not touched.

## Run header

    HEAD bfcbdd94 (task/hud-vitals; tree identical to merged d99ec2a6)
    exe_sha256     = 9a8ba00f4485e612dbdebe201971fbf8974489219b48184c326117ba55224fbf
    gate_sha256    = 1530612b428f8091a4b9f426cf7d2af06a23cf3a53931b1c9644da41d26d3feb
    demo_sha256    = 308cc1453672b26dfdcc106bcb62eac4a7eea97899adc8830f51711be834607f
    detected at 2026-12-07 15:58:16, driver PROBE_RC=0 GATE_RC=0

The driver ran under lockrun owner w3-hud; both the probe and the gate wrote only under
.scratch/t97-hudlive/, so tracked files were untouched during the lock run.

## Files

- readings.txt -- the gate's extracted readings for this run.
- hud-live-check.out -- full gate stdout (192 lines, sections 1-9).
- gate-traces.txt -- the six runs' window/capture/debugCam/hud-target lines.
- visible-probe.out -- the visible-window probe's summary.
- probe-trace.txt -- trace excerpt: lifecycle, camera mode, hud target/publish, capture.
- probe-process-check.txt -- corrected leftover-process listing after the probe.
- workspace-firstdraw.png -- the first-draw frame.

Limits: visible-probe.out's own tasklist line failed on MSYS argument rewriting; the
corrected check is in probe-process-check.txt. native/src/main.cpp is not modified by this
task.
