# g10 pose-not-body-change

Gate assertion: viewmodel-presentation-check.sh:608
Report baseline HEAD: db2f85b7
Exe: c06138e44fa0497be4c05c0b5c4811026751aa4146f6db57aa825d9415a61cf7 (carried copy; local path redacted)
Exe source tree: 98f9e1fb0c5a (carried) ; tree head at run: 9ba248d7
July (old baseline, exe b021ec14..., recording autorecord_2026-07-02_13-26-46.dem): 9481 outside (9740 changed)
archive-pov (new input, today): 1377

Why the number moved: pose change sits on the weapon body on this input, not beside it

## Old baseline log lines (gate-forward-integration-head.log)
    OK   the pose change is not a body change (most of it is off the body) = 9481 (>= 5000)

## New run log lines (this window)
    OK   the pose change is not a body change (most of it is off the body) = 1377 (>= 1000)

## Frames
new measurement pair: pbind vs papply  ->  changed=1377
new pictures: pbind.bmp, papply.bmp
old pictures: bind-pose.bmp, applied-pose.bmp
new crop region: 700,470,460,211 ; old (July) crop region: 540,280,330,160

Green box = review region (old frames use the July bbox, new frames the new one).
Yellow box = measured bbox of the pair difference on the new frame.

Open 10-new-* first: does the picture show the thing the number claims?
Then compare 20-old-* (different recording: composition is expected to differ, only the claim must hold).
