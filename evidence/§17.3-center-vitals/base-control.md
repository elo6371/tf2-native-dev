# crosshair-check window pin: why it was repaired separately

crosshair-check.sh compared the HUD client rect against the `window: created` line in the
trace. On the merged tree that comparison failed in both arms:

    FAIL fp_on window outer=1280x720 client=1264x661 (trace says (1280, 720, 1264, 681))
    FAIL 1080p window outer=1920x1080 client=1904x1021 (trace says (1920, 1080, 1904, 1041))

The capture's client really is 20 px shorter than the created client (681-20, 1041-20); the
D2D shell adds a chrome band after creation, and main_hud.cpp reads GetClientRect at HUD time,
so the published client rect and the captured bitmap are the shorter pair.

## It is pre-existing, not caused by §17.3

At base commit 68a74300 the §17.3 files were stashed out, the target rebuilt, and the gate
re-run: the same two FAIL lines appeared (exit 1) -- see base-crosshair-check.out. Popping the
stash and rebuilding reproduced the gate-time exe sha256 ed01a946... exactly. Historical
evidence/E/DB/db3-baseline-20261127/*/trace.log:27 shows a Nov 27 trace where the created
client still matched the drawn one (1264x681), i.e. the band was added after that baseline.

## What the repaired pins assert instead

* outer size is exactly 1280x720 / 1920x1080 (the arm's own request),
* the drawn client fits inside that outer size,
* after read_bmp: the captured bitmap is exactly the client rect the product published
  (1264x661 / 1904x1021).

That is strictly stronger about the thing the gate actually tests (the frame it judges) than
the old equality with an unmaintained creation-time value. Red control: --mutation removes the
crosshair centre dot, rebuilds, and requires the repaired gate to go red; post-restore rebuild
returns the exe to 9a8ba00f... (crosshair-check-mutation.out).