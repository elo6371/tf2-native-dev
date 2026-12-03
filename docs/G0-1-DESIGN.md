# G0-1 — `main.cpp` split: measured inventory, module boundaries, and migration order

Status: **design only — no product code in this change.**
Base: `42192c7f` (`task/g0`, worktree `D:/TF2_Native_Worktrees/t65-g0`).
Scope source: `docs/reports/MASTER-TASKLIST.md:154` (§5 item 10: split `main.cpp` —
option table / `wWinMain` / camera hook sites / interpolation insertion point, to reduce
parallel merge conflicts) and `docs/reports/REMAINING-TASKS-CODE-AND-RUNBOOK.md:431`
(write this document first, then split mechanically and run the two-family pins after
each stage).

Hard rules for every later stage:

1. **No behaviour change.** Trace text, trace line order, BMP bytes, exit codes, saved
   settings and command-line spelling are the observable contract; they do not move.
2. **Mechanical only.** A stage is a cut-and-paste plus linkage/declaration edits. If a
   stage needs a local→struct rewrite at many read sites, it is not a G0 stage; it gets
   its own design and ruling.
3. **Two-family pins SAME after every stage** (see §3.1). A pin that moves is a repin,
   and a repin during G0 is a failed stage, not a result.
4. **Build green at `/W4 /WX`.** `tf2_demo_native` is in `TF2_WX_DEFAULT_TARGETS`
   (`native/CMakeLists.txt:110-118`) and carries `/W4` from
   `native/cmake/tf2-package.cmake:88`. A new translation unit inherits both, so any
   warning in moved or re-typed code is a build failure.
5. **A gate that still runs but can no longer see the code is a regression.** Every
   source-text consumer of `main.cpp` is listed in §4.6; moving its anchor or its file
   without updating it is forbidden.

---

## 1. Measured inventory

### 1.1 File-level shape

`native/src/main.cpp` is **20,618 lines** (`wc -l`, base `42192c7f`).

Citation convention: a bare `:N` inside a table of `main.cpp` regions means
`native/src/main.cpp:N`. A citation to any other file always names that file.

| region | lines | n | contents |
|---|---:|---:|---|
| includes / `using namespace` / forward declarations | 1–158 | 158 | `using namespace tf2::native::main_internal;` at `main.cpp:120` |
| `tf2::native::main_internal` definitions (UI/key glue) | 159–331 | 173 | `g_renderer` `:160`, key tables `:164/:227`, `g_nativeUi` `:170`, `handleCameraAction` `:240`, `dispatchHotkey` `:297` |
| anonymous namespace #1 (helpers and camera/spectate/follow state) | 333–2,702 | 2,370 | `traceWorldTileFill` `:426`, `choosePlayerAnimationSequence` `:513`, camera state `:546-1,221`, spectate/relay `:1,255-1,557`, follow `:1,587-2,461`, `ProductReviewPorts` `:2,507`, `beginReviewSession` `:2,589`, `chooseDemoFile` `:2,688` |
| `main_internal` (review ports, keybinds, lifecycle glue) | 2,704–2,809 | 106 | `registerKeybinds` `:2,713`, `requestPlayerSwitch` `:2,783` |
| `main_internal` (fullscreen / pane layout) | 2,833–2,872 | 40 | `toggleProductFullscreen` `:2,835`, `setPaneLayoutNamed` `:2,852` |
| anonymous namespace #2 (Win32 shell) | 2,874–3,671 | 798 | `isTextFieldFocused` `:2,881`, mouse click `:2,902-2,920`, `windowProc` `:2,922-3,667` |
| capture-switch parsers (file-scope `static`) | 3,673–3,762 | 90 | `parseCaptureRangeDepthSwitch` `:3,678`, `parseCaptureSequenceSwitch` `:3,715`, `parseCaptureTickSwitch` `:3,736` |
| **`wWinMain`** | **3,763–20,618** | **16,856** | the whole application: startup, scan, loop, teardown |

`wWinMain` opens at `main.cpp:3763` and its closing brace is the last line of the file,
`main.cpp:20618` (`awk 'NR>3763 && /^}$/'` returns exactly 20618). There is **no
top-level function definition between 3763 and 20618**: everything in §1.2 is a region
inside that single function. This is the core fact that constrains every split.

Existing split TUs around it (line counts, `wc -l`):

| file | lines | what it already owns |
|---|---:|---|
| `native/src/main_hud.cpp` | 2,437 | T51 HUD state, layout, hotkey lookup, `hudApply*`, trace |
| `native/src/main_ui.cpp` | 621 | Win32 controls, layout, per-frame sync |
| `native/src/camera_script.cpp` | 665 | `--camera-script` driver |
| `native/src/main_helpers.cpp` | 198 | `readFile`, `sha256File`, `narrowAscii`, cache paths |
| `native/src/main_selftest.cpp` | 213 | `--renderer-resize-selftest` |
| `native/src/main_trace.cpp` | 142 | trace channel |
| `native/src/main_camera.cpp` | 139 | T50 camera pose/bookmarks |
| `native/src/main_shutdown.cpp` | 120 | exit-path persistence tail |
| `native/src/main_lifecycle.cpp` | 116 | installer lifecycle |
| `native/src/main_renderer_hud.cpp` | 110 | renderer + HUD startup |
| `native/src/main_cli.h` | 875 | header-only flag tables + `CliParseEnv` |
| `native/src/main_internal.h` | 280 | shared declarations for the split |
| `native/src/playback_state.cpp/.h` | 33 / 42 | `g_playback`, `applyPlaybackRequest` |

The product source list is `native/cmake/tf2-product.cmake:16-57`; the split modules are
already named there at `:21, :25, :30, :35-36, :40, :43, :45, :49, :54, :57`.

### 1.2 `wWinMain` regions (line ranges are inclusive; sizes are `end-start+1`)

| # | region | lines | n | what it contains | exits |
|---|---|---:|---|---|---|
| H1 | process plumbing, window class, window creation, renderer object, argv | 3,763–3,900 | 138 | `openTrace` `:3,764`; `RegisterClassW` `:3,771`; `CreateWindowExW` `:3,872`; `Renderer renderer;` `:3,893`; `CommandLineToArgvW` `:3,900` | 10 (class) |
| H2 | lifecycle early exit, settings pre-scan, settings load, selftest, UI host | 3,901–3,960 | 60 | `parseLifecycleRequest` `:3,907`; `--settings-file` pre-scan `:3,913`; `runRendererSelftest` `:3,954`; `loadSettings` `:3,960`; `NativeUiController nativeUi` `:3,967` | 13 / 0/14/15 |
| H3 | option-variable declarations | 3,961–4,752 | 792 | ~200 locals, one per accepted switch; `CliParseEnv` construction `:4,673-4,714`; `parseFeatureArgument` lambda `:4,716` | — |
| H4 | argument loop (the option table) | 4,753–6,046 | 1,294 | `for (int i = 1; ...)` `:4,753`; 201 `wcscmp(arguments[i], ...)` arms; `unrecognizedArguments` `:4,737`; value-less flags `:4,760+` | 2 (strict args) |
| H5 | post-parse validation / refusals | 6,047–6,220 | 174 | unknown-switch refusal `:6,051-6,063`; per-feature invalid-value refusals `:6,112-6,220` | 13 |
| H6 | apply CLI to settings / renderer | 6,221–6,527 | 307 | `logsPanelAttach` `:6,228`; outline/model/lighting application `:6,270-6,475`; `renderer.setSettings` `:6,474` | — |
| H7 | demo open, asset root, item schema, demo scan | 6,528–6,810 | 283 | `nativeUi.openDemo` `:6,537`; `AssetRoot::findInstalled` `:6,556`; `parseDemoHeaderFile` `:6,647`; `indexDemoFile` `:6,648`; `scanKnownDemoMessages` `:6,656`; interp index `:6,659`; workspace bind `:6,811-6,818` | 2 |
| H8 | startup resource build (models, VMT/VTF, world materials, caches) | 6,811–10,093 | 3,283 | item schema `:6,588`; animation caches `:6,822-6,830`; attach mesh supply `:7,870-8,067`; world material chain `:8,260-9,600` | 12/13/15 |
| H9 | title lambda, capture device, renderer+HUD init, `reloadGpuResources` lambda | 10,094–12,536 | 2,443 | `refreshWindowTitle` `:10,094`; `captureDeviceRequested` `:10,269`; `initializeRendererAndHud` `:10,285`; `reloadGpuResources` lambda `:10,875-12,536` | 12 |
| H10 | initial GPU upload, world scaling, PVS, projection, face trace, clip-space capture | 12,537–14,162 | 1,626 | `if (!reloadGpuResources())` `:12,537` (exit 14); world PVS `:12,553`; map→screen projection `:13,082`; per-face chain `:13,135`; empty-pixel trace `:13,769`; clip-space control `:13,786` | 14 |
| H11 | window show, loop setup, metrics, camera-script load, minimap pose | 14,163–14,722 | 560 | `ShowWindow` `:14,163`; `mainLoopIterations` `:14,222`; camera-script load `:14,692`; minimap pose locals `:14,699-14,721` | 12/13/15 |
| **H12** | **playback loop** | **14,723–20,346** | **5,624** | `while (running)` `:14,723`; see §1.3 | 3/4/16/17 |
| H13 | exit summaries (before teardown) | 20,347–20,568 | 222 | `mode: summary` `:20,366`; audio `:20,403`; camera `:20,422`; spectate `:20,435`; follow `:20,447`; director `:20,475`; capture `:20,486`; bookmarks `:20,488`; keys `:20,536` | — |
| H14 | shutdown call, eye summary, renderer release, return | 20,569–20,618 | 50 | `runShutdownPersistence` `:20,578`; `camera: eye summary` `:20,587-20,611`; `g_renderer = nullptr` `:20,613`; return `:20,616-20,618` | — |

Two blocks dominate: **H8 + H9 + H10 (startup, 6,811–14,162 = 7,352 lines)** and
**H12 (the loop, 5,624 lines)**. H12 itself is dominated by one scene block.

### 1.3 Playback loop sub-regions (`while (running)` at `main.cpp:14723`)

| # | sub-region | lines | n | contents |
|---|---|---:|---|---|
| L1 | pump, timing, timeline review | 14,723–14,797 | 75 | `PeekMessageW` `:14,726`; `elapsed = clamp(..., 0.25)` `:14,745`; review machine `:14,752-14,764` |
| L2 | playback advance and audio | 14,798–14,965 | 168 | `if (g_playback.enabled && !g_playback.paused)` **`:14,799`**; T70 ledger `:14,805-14,842`; capture-tick hold `:14,872-14,878`; audio reset/advance `:14,891-14,944` |
| L3 | camera director and scene-request bookkeeping | 14,966–15,042 | 77 | `setPaused/noteDemoTick` `:14,966-14,967`; `noteSceneUnavailable` `:15,037` |
| L4 | **scene tick block** | **15,043–19,397** | **14,355** | guarded by `if (g_renderer && g_playback.enabled && g_playback.tick != lastSceneTick)` **`:15,043`**; see below |
| L5 | spectate / follow / pane updates | 19,402–19,686 | 285 | relay handover `:19,402`; follow consume `:19,436-19,472`; spectate focus `:19,536`; pane split `:19,600` |
| L6 | camera trace, native UI sync, title | 19,687–19,764 | 78 | camera trace `:19,687`; `setPlaybackState` `:19,721`; `updateNativeUiControls` `:19,733`; results click `:19,738`; title `:19,749` |
| L7 | panels, minimap, results | 19,766–19,866 | 101 | minimap frame `:19,766`; timeline follow `:19,799`; broadcast `:19,810`; results activation `:19,820`; `hudApplyLive` `:19,857`; `writeMetrics` `:19,863` |
| L8 | HUD live, capture arming, draw | 19,867–20,318 | 1,452 | camera-script step `:19,867`; `draw: begin` `:19,871`; capture arming `:19,884-19,930`; clip/debug/cull `:19,996-20,009`; `renderer.draw/drawSplit` `:20,050-20,051`; draw readings `:20,222-20,290`; capture exit `:20,258-20,271` |
| L9 | device-error policy | 20,319–20,346 | 28 | `lastError()` `:20,319`; reinit `:20,338`; `PostQuitMessage(3)` `:20,342` |

Scene block (L4) internal sub-regions:

| sub-region | lines | n | contents |
|---|---|---:|---|
| clock + server-tick map | 15,043–15,160 | 118 | `scene: begin` `:15,075`; `scene: clock` `:15,078`; snapshot query `:15,094`; `scene: snapshot status` `:15,109` |
| entity pose / POV eye | 15,160–15,580 | 421 | `resolvePovEye` `:15,208`; camera hold/reset `:15,545`; `setObserverDemoViewWorld` `:15,369`, `:15,557`; `clearObserverDemoView` `:15,350`; `applyDiagnosticView` `:15,574` |
| interpolated pose (CA-02c) | 15,133–15,164 | 32 | `if (g_entityInterpLimits.enabled && sceneTickResolved && sceneTickKnown)` **`:15,133`**; per-entity bracket `:15,138-15,150` |
| instance build and filters | 15,580–16,160 | 581 | `buildInstances` `:15,584`; `scene: cameraFilter/corpseFilter` `:15,981-15,991` |
| attach / cosmetic pre-pass | 16,160–16,690 | 531 | held-weapon attach `:16,156-16,330`; cosmetic ownership `:16,329-16,382` |
| animation pick and per-entity pose | 16,690–18,050 | 1,361 | `anim: pick` `:16,769`; per-entity state `:17,236`; pose/blend/grid checks `:17,487-17,515`; frame trace `:17,852` |
| entity trace and draw list | 18,050–18,850 | 801 | `entity:` lines `:18,186-18,224`; static props `:18,285-18,347`; `setInstances` `:18,405`; attach/cosmetic coverage `:18,423-18,496`; ranges/animation witnesses `:18,685-18,715` |
| viewmodel | 18,850–19,320 | 471 | `uploadViewModelBones` `:19,186`; companion `:18,931`; weapon body `:19,057-19,112`; vmAnim `:19,298-19,310` |
| projectiles / fx / trajectory | 19,320–19,397 | 78 | `setProjectileTimeline` `:19,325`; gameplay FX `:19,327-19,366`; trajectory `:19,390`; `scene: done` `:19,396` |

### 1.4 Shared state that makes the split risky

**File-scope globals.** The file declares roughly 90 file-scope objects across the two
anonymous namespaces and the `main_internal` blocks (214 distinct `g_*` identifiers are
referenced). Only 24 are already declared in headers (`main_internal.h:134-168`,
`main_hud.h:45-59`, `main_camera.h:34-38`). The clusters:

| cluster | examples (definition lines) |
|---|---|
| renderer / UI glue | `g_renderer` `:160`, `g_nativeUi` `:170`, UI handles `:199-215`, `g_reviewSession` `:236` |
| keys / hotkeys | `g_keybinds` `:164`, `g_keyBinds` `:227`, `g_lastDispatchedAction` `:231`, `g_hotkeySuppressedByFocus` `:232` |
| camera / panes | `g_debugCamera` `:560`, `g_debugCameraEye/Pitch/Yaw` `:635-637`, `g_chaseCamera*` `:641-654`, `g_frameAppliedCameraMode` `:718`, `g_paneSplit` `:724`, pane-1 state `:730-754` |
| spectate / relay | `g_cameraDemoViewUsable` `:795`, `g_spectateCamera*` `:816-832`, `g_spectateDirector` `:1563`, `g_spectateManualTarget` `:1564`, pause state `:2461-2463` |
| follow | `g_followTarget/State/Reason` `:1587-1589`, queue `:1606-1608`, counters `:1647-1697`, sticky `:1706-1709` |
| overlay / trace accounting | `g_overlayBindMeshes` `:580`, painted counters `:586-590`, `g_tracedRowsHashes` `:603`, `g_overlayFramesWithList` `:604` |
| window | `g_windowSizePinned` `:2819`, `g_productWindow` `:2831` |
| mouse | `g_mouseClick` `:2895` |

A moved symbol keeps its identity only if it is defined once and declared `extern` in a
header. Copying a definition into a new TU creates a second object and the two copies
diverge silently (the reason `main_internal.h:242-250` and `main_hud.h:11-15` exist).

**Function-local `static`s inside `wWinMain`** (cross-frame state; must keep identity):

| line | symbol | why it matters |
|---:|---|---|
| 5,964 | `envViewModelPath` (`static const std::wstring`) | one-time environment lookup |
| 13,204 | `kPoints` (`static constexpr`) | harmless |
| 15,978 | `lastCameraKey` | suppresses repeat `scene: cameraFilter` lines across frames |
| 15,988 | `lastCorpseSignature` | suppresses repeat `scene: corpseFilter` lines |
| 16,046 | `poseCheckTrace` (`TF2_NATIVE_POSECHECK`) | diagnostic gate |
| 16,569 | `bodyMutationEnv` (`TF2_NATIVE_BODY_MUTATION`) | diagnostic gate |
| 17,219 | `lastTracedDriveState` | suppresses repeat `anim: state` lines |
| 17,452 | `lastActionTrace` | suppresses repeat `anim: action` lines |
| 17,586 | `poseCheckBones` | diagnostic gate |
| 17,651 | `uprightTrace` | diagnostic gate |
| 18,385 | `tickPhaseSinkReported` | one-shot trace |

If any of these becomes a per-frame struct member, the trace gains duplicate lines and
the pinned readings go red for a reason that looks unrelated to the move.

**By-reference lambdas.** `grep -c '\[&\]\|\[&,'` = **60**. The ones that matter to a
split are those that capture loop/startup locals and are called later:

| line | lambda | captured state / call site |
|---:|---|---|
| 4,716 | `parseFeatureArgument` | `cliEnv`, `arguments`; called in the argument loop |
| 8,067 | `resetAttachMeshes` | attach caches; called on device recovery |
| 9,581 | `paintRead` | `assetChain` |
| 9,649 | `paintModels` | paint counters and caches |
| 10,094 | `refreshWindowTitle` | title locals; called every frame (`:19,749`) |
| 10,875 | `reloadGpuResources` | renderer + upload locals; called at `:12,537` and on recovery `:20,338` |
| 12,578 | `applyWorldVisClip` | clip locals; called `:19,996` |
| 14,583 | `writeMetrics` | metrics file/state; called `:19,863` |

The function-local statics at `main.cpp:15978` and `:15988` (`lastCameraKey`,
`lastCorpseSignature`) are not lambdas but are the same class of hidden state: they
suppress repeat trace lines across frames and must keep their identity (see §4.2).

A lambda handed to a function that outlives the frame compiles and then dangles. Any
lambda that crosses a TU boundary must become a function whose state is an explicit
struct field, with all call sites moved with it.

**`g_playback.tick` has three writers.** The ledger advance (`:14,808-14,833`), the
`--capture-tick` backward hold (`:14,872-14,878`), and pause/seek resets
(`:14,899-14,905`). The scene guard, the capture arming, the capture exit decision and
~12 trace lines read it. A phase that changes when the tick is written changes every
subsequent frame; the tick stays owned by the loop shell and travels by reference.

---

## 2. Proposed module decomposition

Convention follows the existing T76/T51 split: body in
`namespace tf2::native::main_internal`, declarations in a private header, the unit added
to `native/cmake/tf2-product.cmake:16`, and **no call-site rename** — `main.cpp` includes
the header and keeps its `using namespace` (`main.cpp:120`; rationale in
`main_internal.h:18-22`). None of these headers is public, exported, or included by
another target.

| module | what moves (anchors) | public surface | dependencies | stage |
|---|---|---|---|---|
| **`main_cli.cpp`** (already `main_cli.h`, 875 lines) | flag declarations H3 (`:3,961-4,752`), argument loop H4 (`:4,753-6,046`), validation H5 (`:6,047-6,220`) | `struct CommandLine` (flags by value) + `int parseCommandLine(int, wchar_t**, CommandLine*)` | `main_cli.h`, `settings_store.h`, `narrowAscii`, `traceFmt` | deferred G0-5 |
| **`demo_session.cpp`** | demo open / asset root / item schema / header / index / scan / interp index / workspace bind (`:6,528-6,818`) | `struct DemoSession { path, header, index, networkSummary, assets, interpIndex, interpLimits, sha256 }`; `bool openDemoSession(DemoSession&, ...)` | `native_ui`, `demo_header`, `asset_root`, `item_schema`, `motion_detect`, `review_session`, `entity_interp` | **G0-4** |
| **`playback_loop.cpp`** | pump/timing (L1), advance+audio (L2), director/ledger prelude (L3) (`:14,723-15,042`) | `struct PlaybackFrameInputs`; `void advancePlaybackFrame(PlaybackFrameInputs&)` | `playback_state.h`, `audio_timeline`, `audio_player`, `camera_director`, `native_ui` | deferred G0-5 |
| **`scene_frame.cpp`** (+ sub-units `scene_pose.cpp`, `scene_instances.cpp`, `scene_anim.cpp`, `scene_viewmodel.cpp`) | L4 (`:15,043-19,397`), including the CA-02c block at `:15,133` and the camera hook sites at `:15,350/:15,369/:15,557/:15,574` | `struct SceneFrameInputs` / `SceneFrameOutputs`; `void runSceneFrame(...)` | nearly all product modules; owns/borrows ~20 globals and 9 statics | deferred G0-6 |
| **`capture_export.cpp`** | capture arming (`:19,884-19,930`), capture readings (`:20,222-20,290`), capture exit decision (`:20,258-20,271`) | `struct CapturePlan`; `void armCapture(...)`, `void reportCapture(...)`, `int captureExitCode(...)` | `Renderer`, `g_playback.tick`, `traceFmt` | **G0-2** |
| **`hud_shell.cpp`** | camera trace/UI/title (L6), panels/minimap/results (L7), `hudApplyLive` (`:19,687-19,866`) | `struct FramePanels`; `void pushFramePanels(FramePanels&)` | `main_hud`, `minimap`, `timeline_hud`, `native_ui`, `review_workspace` | **G0-3** |
| **`diagnostics.cpp`** | exit summaries H13 (`:20,347-20,568`) plus the eye counters (`:20,587-20,611`), excluding `runShutdownPersistence` (`:20,578`) and the `g_renderer=nullptr/return` tail | `struct ExitSummaryInputs`; `void printExitSummaries(ExitSummaryInputs&)`; `void printCameraEyeSummary(...)` | `audio_player`, `keybinds`, `camera_bookmarks`, `main_trace` | **G0-2** |

Why the structural modules are deferred:

- **`main_cli.cpp`** cannot move until the ~200 locals become fields of one struct and
  every read site in the remaining 16k lines is rewritten. That is a rewrite, not
  motion; the existing `main_cli.h` already holds the 875-line flag table, which is the
  part that causes the most merge conflicts.
- **`playback_loop.cpp`** requires `g_playback.tick` ownership to be stated explicitly.
  That is a product decision (three writers, §1.4), not a cut.
- **`scene_frame.cpp`** is 14,355 lines inside one guarded block, reading dozens of
  locals declared in H8/H11 and ~20 globals. It is the terminal split and needs its own
  design; cutting it first would be the failure mode this document exists to prevent.

---

## 3. Migration order

### 3.1 The pin gate (run after every stage)

The pins are declared in `tools/lt-clean-matte-gate.sh:33-34`:
alpha `ea5ac37e5d11f12991368ff1f82cdf1c0bbb85563afe84424cbe5202facc30b3` (tick 64161),
beta `605c78ea8d891aefbcd7331dda16c27cd46239d5d0af26150003cad828a57251` (tick 26866).

Run, under the delivery lock wrapper (`tools/lockrun.sh`, `--unlocked` per
`tools/lt-clean-matte-gate.sh:96-99`):

```sh
bash tools/lt-clean-matte-gate.sh --unlocked --mode all \
  --exe <abs-exe> --demo <abs-snakewater.dem> --tick 64161 --out <abs-out-alpha>
bash tools/lt-clean-matte-gate.sh --unlocked --mode all \
  --exe <abs-exe> --demo <abs-beta.dem> --tick 26866 --out <abs-out-beta>
```

The gate asserts OFF repeat equality and ON≠OFF but **does not compare `OFF1_SHA` to
`PIN_ALPHA_SHA`/`PIN_BETA_SHA`** — the constants are declared and unused
(`tools/lt-clean-matte-gate.sh:33-34`, no other reference). The `repin-two-families.sh`
driver named in `docs/reports/archive/CURRENT-BLOCKERS-2026-11-29.md:36` is not present in this
worktree. Therefore the stage driver must compare the two OFF sha256 values to the pins
itself and record `REPIN=alpha SAME|CHANGED` and `REPIN=beta SAME|CHANGED`, the shape
`evidence/ca03/acceptance.txt:7-8` already uses.

### 3.2 Stages

Each stage is one commit on `task/g0` (or a short series, each independently green),
with the pre-stage SHA in the commit message. No merge, no push.

#### G0-1 — this document + baseline (no code)

Deliverable: `docs/G0-1-DESIGN.md`.

Record in the commit message:
- `wc -l native/src/main.cpp` = 20,618;
- `sha256sum native/src/main.cpp`;
- base `42192c7f`;
- alpha/beta OFF pins SAME at base;
- `bash build-target.sh tf2_demo_native` exit 0.

Acceptance: only this file differs (`git status --short`); no build artefact changes;
no lock taken (per task brief).

#### G0-2 — `capture_export.cpp` + `diagnostics.cpp` (tail first)

Why first: both are "call a function at the same point" extractions. Capture is the last
consumer of the capture locals and the exit decision is after the draw, so the extracted
call can be placed exactly where the block was. The summaries are straight-line reads
with a fixed order; `main_shutdown.cpp` already proves the pattern
(`main_internal.h:60-84`, `main.cpp:20,578`).

Moves:
- `:19,884-19,930` capture arming/request and
  `:20,222-20,290` readings and `:20,258-20,271` exit decision;
- `:20,347-20,568` summaries and `:20,587-20,611` eye counters, excluding the
  `runShutdownPersistence` call (`:20,578`) and `g_renderer = nullptr` / return
  (`:20,613-20,618`).

Gate updates required in the same commit:
- `quiet-capture-check.sh:687` m3 anchor
  `renderer.requestFrameCapture(captureFramePath.wstring());` moves to
  `capture_export.cpp`; update `MUTABLE`/anchor and run `--mutation`.

Gates:
1. `bash build-target.sh tf2_demo_native`
2. `bash tools/warn-check.sh` (`WARN-GATE=PASS new=0 fixed=0 same=0`)
3. alpha + beta pins SAME (§3.1)
4. `bash frame-capture-check.sh` and `--mutation`
5. `bash quiet-capture-check.sh` and `--mutation`
6. `bash quality-audit-check.sh`
7. `bash build-identity-check.sh`
8. `bash tools/audit-tree.sh`
9. `bash verify-all.sh` steps 1/2/4-7/9/11-12/14-18/20-22/30 (full chain once before
   the stage is declared done if wall-clock permits)

Expected readings: capture exit codes 0 / 16 / 17 unchanged; `capture: summary`,
`mode: summary`, `draw: end`, `camera: eye summary` byte-identical; `FRAME-CAPTURE=PASS`;
`QUIET-CAPTURE-MUTATION=PASS`.

#### G0-3 — `hud_shell.cpp`

Why second: the per-frame panel push reads `nativeUi`, `g_hud`, minimap pose locals and
`g_spectateDirector`, but writes only HUD/panel state. It has no source-text mutation
anchor in the moved range (the HUD gate's mutation-3 anchor is `registerKeybinds`, which
stays in `main.cpp` at `:2,713`, and `main_hud.h:14-19` records that decision).

Moves: `:19,687-19,866` (camera trace, `setPlaybackState`, controls sync, results click,
title, minimap frame, timeline follow, broadcast, `hudApplyLive`, `writeMetrics` call).
Keep the `writeMetrics` lambda definition and pass its result through the struct, or move
the lambda with its call site.

Gates:
1. build + warn + alpha/beta pins
2. `bash hud-check.sh --mutation`
3. `bash hud-live-check.sh`, `bash hud-text-check.sh`, `bash minimap-hud-check.sh`
4. `bash timeline-check.sh`, `bash timeline-hud-check.sh`
5. `bash camera-ui-check.sh --mutation` (its T50 anchor stays in `main.cpp`)
6. `bash spectate-check.sh`
7. `bash review-workspace-check.sh`
8. `bash build-identity-check.sh`, `bash tools/audit-tree.sh`
9. verify-all steps 18/21-22/24-27/30

Expected: `hud:`, `keys: table`, `hud: save`, `minimap:`, `timeline:`, `analysis:
results click` line order and counts unchanged; `HUD-CHECK=PASS`.

#### G0-4 — `demo_session.cpp`

Why last of the mechanical set: startup plumbing is a self-contained sequence but it
arms the scan (`:6,607-6,610`), which feeds the interp index and the tick audit. The
extraction must keep the arm-before-scan order.

Moves: `:6,528-6,818` (open, asset root, item schema, header/index/scan, interp index,
workspace bind). `LocalFree(arguments)` at `:6,527` stays in `wWinMain` (the argument
buffer is used by the loop before this point).

Gates:
1. build + warn + alpha/beta pins
2. `bash demo-clock-check.sh --mutation` (m1/m2 anchors move into the new TU only if the
   scan/lookup code moves; the current anchors at `demo-clock-check.sh:412/:439` are in
   the scene block and H7 respectively — update the latter's target if moved)
3. `bash playback-control-check.sh`, `bash playback-error-paths-check.sh`
4. `bash idle-spin-check.sh --mutation`
5. `bash audio-*` / `verify-audio.sh`
6. `bash build-identity-check.sh`, `bash tools/audit-tree.sh`
7. verify-all steps 10/11/15/18/27

Expected: `demo:`, `resources:`, `interp: index`, `audio: timeline`, `scene: clock`
unchanged; `DEMO-CLOCK=PASS`; pins SAME.

#### Deferred (G0-5 and later, require their own design/ruling)

| task | module | reason it is not mechanical |
|---|---|---|
| G0-5 | `main_cli.cpp` | ~200 locals must become `CommandLine` fields; every read site changes; 201 `wcscmp` arms; C1061 block limit (`main.cpp:6,047`, `:3,675`, `:3,710`) |
| G0-5 | `playback_loop.cpp` | `g_playback.tick` has three writers and a wide read fan-out (§1.4); ownership is a product decision |
| G0-6 | `scene_frame.cpp` | 14,355 lines, ~20 globals, 9 statics, 60 lambdas; it is a rewrite of the scene's state model |
| G0-6 | camera hook sites / interp insertion point | `setObserverDemoViewWorld` at `:15,369`, `:15,557`; `clearObserverDemoView` `:15,350`; `applyDiagnosticView` `:15,574`; CA-02c block `:15,133` — all inside L4, so they move only with `scene_frame` |

---

## 4. Hazards

### 4.1 Linkage and ownership

- A file-scope object must be **defined once** and declared in a header. Do not copy a
  definition into a new TU. The existing declarations are the model:
  `main_internal.h:134-168` (UI handles, `g_renderer`, key tables),
  `main_hud.h:45-59`, `main_camera.h:34-38`.
- A moved function keeps its old spelling at the call site through
  `using namespace tf2::native::main_internal;` (`main.cpp:120`). Renaming calls would
  turn a motion into a rewrite and make the diff unprovable.
- `main_cli.h` is header-only (`:1-8`); do not add a `.cpp` until G0-5.

### 4.2 Static state

The 11 function-local statics in §1.4 must remain `static` (file-scope or function-scope)
with the same identity. If a scene sub-unit is ever extracted, these must move as
function-scope statics in that unit, not as fields of a per-frame context.

### 4.3 Lambda captures

60 by-reference lambdas; the ones in §1.4 cross the frame boundary. Rule: a lambda that
is called from a different TU boundary becomes a function with an explicit input struct;
its call sites move with it. Never pass a `[&]` lambda into a function that stores it.

### 4.4 Headers and include cycles

- `main_internal.h` includes `Windows.h`, `demo_header.h`, `keybinds.h`, `native_ui.h`,
  `install_lifecycle.h` (`:25-38`), and forward-declares `ReviewSession`/`Renderer`
  (`:40-45`).
- `main_hud.h` includes `demo_header.h`, `playback_state.h`, `keybinds.h`,
  `native_renderer.h` (`:25-39`).
- A new header may include these; do **not** make `main_internal.h` include a new
  module header, and do not make two module headers include each other. Declare the
  minimum (forward declarations for `Renderer`, `ReviewSession`, `AssetRoot`).
- Keep the "not a public header" rule: nothing in the new headers is exported or
  included by another target.

### 4.5 `/W4` and `/WX`

`tf2_demo_native` is in `TF2_WX_DEFAULT_TARGETS` (`native/CMakeLists.txt:110-118`) and
gets `/W4` at `native/cmake/tf2-package.cmake:88`. A new TU inherits both from the
target, so it has no warning baseline: any C4xxx in moved code is a build failure.
`tools/warn-check.sh` compares against `tools/warn-baseline.tsv`; moving a baseline
warning out of `main.cpp` changes the count and fails the gate until the baseline is
regenerated — which is a deliberate, reviewed gate change, not a silent `--emit-baseline`.

### 4.6 Gate and script hazard list (a move must not blind these)

Legend: **A** = patches/mutates `main.cpp` text; **B** = greps `main.cpp` text;
**C** = hashes/mtimes/restores `main.cpp`; **D** = compiles `main.cpp`; **E** =
comment only (line numbers rot; no action).

#### A. Source-text mutation anchors (the gate reports `PATTERN NOT FOUND` / `MUTATION-SETUP=FAIL` if moved without updating it)

| script:line | anchor / expected result |
|---|---|
| `camera-ui-check.sh:1562` | `    if (g_playback.enabled && !g_playback.paused) {` → drops `!paused`; expects the pause-freeze assertion red |
| `demo-clock-check.sh:412-414` | `? firstPacketTick + g_playback.tick : -1;` → signon entry tick; expects `check_a1` red |
| `demo-clock-check.sh:439-441` | `            demoNetworkSummary, sceneTick, currentEntityStates, &resolvedSceneTick);` → `sceneEntryTick`; expects `check_a3` red |
| `hud-check.sh:1315-1319` | deletes `  g_keybinds.registerDefault("hud.toggle", tf2::native::parseChord("Shift+H"));` once; expects `hotkey_check` red |
| `idle-spin-check.sh:350-365` | `const double waitMs = std::clamp(std::ceil(remainingMs), 1.0, 16.0);` → max/min 1 ms; expects idle mean-wait red |
| `build-identity-check.sh:942-959` | `result = "suppressed-by-focus";` once; expects compiled-input relink + content hash move |
| `build-identity-check.sh:1342` | `unrecognizedArguments.push_back(arguments[i]);` → `(void)arguments[i];`; expects `args: unrecognized=1` red |
| `lighting-dark-account-check.sh:779-781` | `      } else if (wcscmp(arguments[i], L"--no-world-cull") == 0) {` renamed; expects cull account red |
| `lighting-semantics-check.sh:560-562` | `if (worldDynamicLightGiven) persistent.render.dynamicLighting = worldDynamicLightRequested;` couples specular; expects A/B red |
| `quiet-capture-check.sh:679-680` | `  if (hiddenWindow) {\n    // --hidden-window:` → `if (false)` |
| `quiet-capture-check.sh:683-684` | `  if (audioDisabled) {\n    // --audio-disabled:` → `if (false)` |
| `quiet-capture-check.sh:687-689` | `        renderer.requestFrameCapture(captureFramePath.wstring());\n        captureArmed = false;` → guarded by `!hiddenWindow`; **moves in G0-2** |
| `quiet-capture-check.sh:691` | `      return ...PlaybackOutcome::skipped;` → `played` |
| `timeline-patchlib.py:30-40` (driven by `timeline-mutations.sh`) | m1 removes the capture hold block (`captureArmed && captureTick > 0 && g_playback.tick > captureTick`) |
| `timeline-patchlib.py:48-53` | m2 `if (end && *end == L'\0' && parsed > 0.0) playbackSpeed = parsed;` → 8x played at 4x |
| `mutate.sh:858` | m12 `        if (renderer.uploadEntityModelTexture(prepared.cacheKey, painted.materialSlot, painted.skinFamily,` |
| `mutate.sh:948` | m14 priority sort body ending `return left < right;  // same priority: the demo's own order decides` |
| `evidence/t85/run-budget-priority-mutation.sh:36` | same m14 sort body (one-shot m14) |
| `player-animation-pixel-mutations.sh:568` | m7 `                request.sequence = chosen;` |
| `player-animation-pixel-mutations.sh:592-594` | m8 `      moving ? ...WholeToken\n             : ...Substring,` |
| `player-animation-pixel-mutations.sh:623` | m10 `const std::int32_t chosen = runtime.moving ? choice.moving : choice.idle;` |
| `player-animation-pixel-mutations.sh:637` | m11 `                request.sequence = chosen;` (instance-level) |
| `player-animation-pixel-mutations.sh:669` | m12 `              const int entityId = static_cast<int>(draws.size()) + 1;` |
| `terrain-blend-check.sh:859-861` | m6 `          if (lb != rb) return lb;` |
| `t2-visual-matrix.sh:509-511` | m1 `constexpr std::size_t kWorldTriangleCapacity = 400000;` → 200000 |
| `viewmodel-apply-check.sh:657-661` | m1 `                   && renderer.uploadViewModelBones(outcome.skinMatrices)) {` → `{}` |
| `viewmodel-presentation-check.sh:880-883` | m1 `viewModelWeaponBody.ranges = viewModelDrawRangesFor(..., viewModelWeaponMaterialSlotOverride);` → `-1` |
| `viewmodel-presentation-check.sh:909-912` | m2 `      const std::int32_t slot = slotOverride >= 0\n        ? slotOverride : source.materialSlot;` → `(source.materialSlot + 1) % 2` |
| `viewmodel-material-check.sh:1156-1158` | `range-key-dropped`: `        range.materialKey = materialSlot.vtfPath;` |
| `viewmodel-material-check.sh:1166-1170` | `injection-dropped`: `    if (viewModelMaterialMissingSlot >= 0\n        && ... < request.materials.slots.size()) {` |
| `viewmodel-material-check.sh:1184-1196` | `texture-rebuilt-every-frame`: `    if (!path.empty() && viewModelMeshBufferPath == path) return true;` |
| `viewmodel-range-check.sh:681-683` | `first-range-drawn`: `for (const auto& source : request.mesh.ranges) {` |
| `viewmodel-companion-check.sh:1196-1197` | `force-v-model`: `          companionDrawn ? viewModelCompanion.request : viewModelRequest;` |
| `viewmodel-companion-check.sh:1201-1202` | `owner-cleared`: `          animationInput.hasOwner = readSlotValue("m_hOwner", ownerHandle);` |
| `world-geometry-hole-check.sh:1618-1620` | M6 `        renderer.setWorldBackfaceCull(worldCullGiven ? worldCullRequested : true);` |
| `world-material-face-check.sh:511-513` | M3 `        value *= light[c] * lighting;` |
| `world-material-check.sh:849` | `const bool enabled = worldVisClipGiven ? worldVisClipRequested : true;` → `false` |
| `world-material-check.sh:906-908` | `const int cameraCluster = tf2::native::BspParser::clusterAt(displayMap, eyeX, eyeY, eyeZ);` → `-1` |
| `world-material-effects-check.sh:565` | `waterRequest.warpAmplitude = waterEnabled ? waterVertexWarpAmplitude : 0.0f;` → `0.0f` |
| `world-render-reliability-check.sh:410` | sed `^\( *\)renderer\.clearLastError();` → commented out |
| `evidence/t85/run-coverage-after.sh:31-35` | greps `attachMeshResolvedFromWorld`, then applies `.scratch/patch-coverage.py` (out-of-tree) |

If an anchor moves, the gate must be updated in the same commit to point at the new
file/text, and its `--mutation` (or equivalent) mode run to prove it still finds the
anchor and still goes red. Updating the gate is a reviewed change; silently deleting
the mutation is not.

#### B. Structural greps (a moved line makes the grep return false and the gate red — loud, but it must be updated, not ignored)

| script:line | what it expects in `main.cpp` |
|---|---|
| `tools/lt3-runtime-gate.sh:70` | `uploadModelLightwarpLut(` |
| `tools/lt3-runtime-gate.sh:79` | `persistent.render.modelLightwarp = g_cliModelLightwarpRequested` |
| `tools/lt3-runtime-gate.sh:110` | trace string `gpu: viewmodel lightwarp switch=%s key=%s vtf=%s state=%s` |
| `tools/lt4-ambient-gate.sh:77` | `persistent\.render\.ambientSmooth = g_cliAmbientSmoothRequested` |
| `tools/lt4-ambient-gate.sh:78` | `persistent\.render\.ambientBoost = g_cliAmbientBoostRequested` |
| `tools/lt4-ambient-gate.sh:79` | `if \(g_cliAmbientSmoothGiven\)` |
| `tools/lt4-ambient-gate.sh:80` | `if \(g_cliAmbientBoostGiven\)` |
| `tools/lt4-ambient-gate.sh:81` | `g_cliAmbientRejected > 0` |
| `evidence/t85/run-coverage-after.sh:31` | `attachMeshResolvedFromWorld` |
| `t88-mutation-window.sh:34` | `git diff --stat native/src/main.cpp native/src/bsp_map.cpp` must be empty after mutations (add new TUs to this list) |

#### C. Hash / mtime / restore coverage (the dangerous blindness: the gate keeps passing while the moved code is not covered)

| script:line | current coverage | what to add after a move |
|---|---|---|
| `spectate-check.sh:195` | `native/src/main.cpp -nt "$EXE"` → `STALE-BINARY` | every new TU in the product must be in this freshness list, or a stale binary passes |
| `player-animation-pixels.sh:89-91` | freshness list includes `main.cpp` | add the new animation-related TU |
| `timeline-mutations.sh:102,241` | hashes and byte-compares only `main.cpp` | add every TU a timeline mutation can touch |
| `install-lifecycle-check.sh:1015,1023,1267` | backs up/restores `main.cpp` + 3 lifecycle files | add any TU that G0 moves (a mutant left behind is worse than a red gate) |
| `t88-mutation-window.sh:34` | diff cleanliness only `main.cpp` / `bsp_map.cpp` | add new TUs mutated by the geometry gates |
| `build-identity-check.sh:1119` | records `main_cpp_sha256` as evidence | `native_tree_sha256` still covers the new TUs; keep the line, do not treat it as coverage |
| `evidence/t85/run-outline-full2.sh:32` | prints `main.cpp` sha | evidence only |
| `tools/audit-tree.sh:36` | ownership list names `native/src/main.cpp` | add the new TUs to the audit list |
| `tools/gate-registry-check.sh` | presence of gate files in a chain | cannot detect a blind gate; run the gate's mutation mode |

#### D. Compiles `main.cpp` (new TUs are inherited by target-based checks, fixed lists are not)

| script:line | check | action |
|---|---|---|
| `logstf-syntax-check.sh:64` | `/Zs` syntax check of `main.cpp` | add the new TUs to the `check` list |
| `tools/warn-check.sh` | `/W4` recompile of the target's TUs | verify it enumerates the CMake target; if fixed-list, add the new TUs |
| `build-target.sh` | incremental build | prove the new TU is in `objects1.rsp` (see §4.7) |
| `native/cmake/tf2-product.cmake:16-57` | the product source list | add each new TU with a T76-style comment |

#### E. Comment-only references (no gate action; line numbers are already stale)

`attach-weapon-budget-check.sh:96,182`; `minimap-hud-check.sh:922`;
`class-pose-family-check.sh:6`; `class-pixels-check.sh:41,52,147,327`;
`third-person-weapon-check.sh:576`; `playback-error-paths-check.sh:199,208,709`;
`gate-launch-hygiene-check.sh:7`; `sultry-translucent-atlas-check.sh:109`;
`stability-run-case.ps1:57`; `map-geometry-lighting-check.sh:201`;
`argument-refusal-check.sh:5`; `install-lifecycle-check.sh:1019`;
`native/tools/db1_parent_parity.py:13`; `resource-reachability-check.sh:19-23`;
`verify-all.sh:46,295,822-824`. Update opportunistically; never rely on the numbers
(prior-plan lesson R10, `docs/N24-MAIN-SPLIT-PLAN-2026-11-16.md:305-308`).

### 4.7 Stale-object trap (measured in the prior split)

The N24 phase-1 landing record (`docs/N24-MAIN-SPLIT-PLAN-2026-11-16.md:368-404`) is
explicit: an edit tool that preserved mtimes left `main.cpp.obj` stale, NMake neither
recompiled nor re-ran CMake, and the binary was pre-split code that passed the selftest.
The identity gate caught it only when its compiled-input probe forced a link. After every
stage:

```sh
touch native/CMakeLists.txt                 # only if a .cmake file changed
bash build-target.sh tf2_demo_native
grep -c '<new-tu-stem>' native/build-nmake/CMakeFiles/tf2_demo_native.dir/objects1.rsp   # must be 1
sha256sum native/build-nmake/tf2_demo_native.exe                                         # must change
```

A "successful" no-op build is not evidence of freshness; the object list is.

### 4.8 C1061 and trace contract

- The argument chain is at MSVC's block-nesting limit: comments at `main.cpp:6,047`,
  `:3,675`, `:3,710`. Do not add nesting; G0-2..G0-4 do not touch the chain, which is
  why they are safe.
- `traceFmt` appears **407** times. Moving code must not change a format string, its
  argument order, or line order. Re-indentation is safe only for lines no mutation
  patches (§4.6A).

---

## 5. Acceptance criteria and rollback

### 5.1 Per stage

A stage is accepted only when all of the following hold:

1. `git diff --stat` names only the intended files (new TU, header, CMake list, and the
   gate scripts whose anchors moved).
2. `bash build-target.sh tf2_demo_native` exits 0; the object list contains the new TU.
3. `bash tools/warn-check.sh` reports `new=0 fixed=0 same=0`.
4. Alpha and beta OFF pins are SAME (the driver's own `REPIN=... SAME` lines).
5. The stage's specific gates (§3.2) PASS, normal and mutation mode where available.
6. `bash build-identity-check.sh` PASS and `bash tools/audit-tree.sh` shows only the
   reviewed diff.
7. `bash verify-all.sh` has no new red step attributable to the move (full chain before
   the stage is declared done).
8. No trace line, BMP byte, exit code or saved-settings byte changed.

### 5.2 Rollback

- Each stage is a single commit whose message names its parent. Rollback is
  `git reset --hard <pre-stage-sha>` in this worktree, then
  `touch native/CMakeLists.txt` (if CMake changed) and `bash build-target.sh
  tf2_demo_native`; re-run the stage's gate set to prove the tree is back.
- If a gate goes red for a reason that is not the move (fixture, missing demo, expired
  pin), **stop**: fix the gate first in a separate commit. Never repin during G0.
- No merge and no push. F owns landing; this branch stays local until F reviews the
  stage evidence.
