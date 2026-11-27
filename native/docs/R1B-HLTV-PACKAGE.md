# R1-b HLTV camera math package

Status: source-ready in `D:/TF2_Native_Worktrees/t108-anim`; standalone MSVC build and
unit test pass on 2026-11-27. Not wired into CMake or `tf2_demo_native` yet; W1 froze
`native/src/main.cpp`, so this package deliberately adds no main.cpp hunk.

## Files

| File | Role | Lines |
|---|---|---:|
| `native/include/hltv_camera.h` | Public state/input/output structs and formatting API | 153 |
| `native/src/hltv_camera.cpp` | Pure chase camera state machine and L14 trace formatters | 425 |
| `native/tools/hltv_camera_test.cpp` | Standalone unit test (no world, no renderer, no main.cpp) | 530 |

The hull sweep is injected through `HltvHullTraceFn`; the package has no collision-world
or renderer dependency. It can be linked into the product when the R1-b integration hook
lands, without changing main.cpp.

## Contract implemented

- Fixed chase distance 96, growth 32/s, hull half-extent 6, sweep step 1.
- `dt = dtTicks / tickRate`; dtTicks is `tick - anchorTick` for continuous playback.
- Applied distance `min(distTrace, lastBefore + 32*dt)`; no 16-unit floor.
- Target change resets `lastDistance` to 96; target index 0 / <=0 skips with
  `no-target-selected`; startSolid and unavailable collision worlds are refused.
- TF2 view heights: standing 72, duck 45, dead 14 (dead wins).
- Pitch: alive 0, dead +15; roll always 0; forward is Source `(cp*cy, cp*sy, -sp)`.
- Dormant/missing pose is Hold and keeps the previous pose; hard refusals clear it.
- Formatters match the L14 R1-c / R1-e field names used by the HLTV trace.

## Test cases

`native/tools/hltv_camera_test.cpp` has seven groups:

1. constants and math helpers;
2. clean sky (96 sweep, no movement);
3. wall then recovery (clamped distance, 32/s growth);
4. target switch resets `m_flLastDistance` to 96;
5. dead target pitch 15 and height 14;
6. zero dt freezes distance, invalid tick rate stays fail-closed;
7. auxiliary and fail-closed paths (no world, start-solid, target 0, Hold, Refused).

## Build and run

```bat
call vcvars64.bat
cl /nologo /std:c++17 /W4 /permissive- /utf-8 /EHsc /WX ^
  /I native\include native\src\hltv_camera.cpp native\tools\hltv_camera_test.cpp ^
  /Fe:hltv_camera_test.exe /Fo:<obj-dir>\
hltv_camera_test.exe
```

Actual result on 2026-11-27:

```
SELFTEST=PASS 1065/1065 passed
```

Evidence: `.scratch/a1d/r1b-product/hltv-test.out` (exit 0).
