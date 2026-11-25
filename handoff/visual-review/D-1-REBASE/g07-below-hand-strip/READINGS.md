# g07 below-hand-strip

Gate assertion: viewmodel-presentation-check.sh:477
Report baseline HEAD: db2f85b7
Exe: c06138e44fa0497be4c05c0b5c4811026751aa4146f6db57aa825d9415a61cf7 (carried copy; local path redacted)
Exe source tree: 98f9e1fb0c5a (carried) ; tree head at run: 9ba248d7
July (old baseline, exe b021ec14..., recording autorecord_2026-07-02_13-26-46.dem): 0
archive-pov (new input, today): 3930

Why the number moved: strip 0,420,1264,261; hand today y=527..628 sits above the strip

## Old baseline log lines (gate-forward-integration-head.log)
    OK   the pose does not touch anything below the hand = 0

## New run log lines (this window)
    ..   derived strip below the hand (y=632..680): [BMP-DIFF region=0,632,1264,49 differing=0 total=185808 percent=0.0000 max_delta=0 share=0.0000]
    OK   the pose does not touch the stock below the hand (derived strip) = 0

## Frames
new measurement pair: pbind vs papply  ->  changed=1377
new pictures: pbind.bmp, papply.bmp
old pictures: bind-pose.bmp, applied-pose.bmp
new crop region: 560,420,704,261 ; old (July) crop region: 540,260,330,421

Green box = review region (old frames use the July bbox, new frames the new one).
Yellow box = measured bbox of the pair difference on the new frame.

Open 10-new-* first: does the picture show the thing the number claims?
Then compare 20-old-* (different recording: composition is expected to differ, only the claim must hold).
