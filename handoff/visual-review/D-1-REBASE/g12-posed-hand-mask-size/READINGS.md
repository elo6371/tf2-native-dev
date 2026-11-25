# g12 posed-hand-mask-size

Gate assertion: viewmodel-presentation-check.sh:630
Report baseline HEAD: db2f85b7
Exe: c06138e44fa0497be4c05c0b5c4811026751aa4146f6db57aa825d9415a61cf7 (carried copy; local path redacted)
Exe source tree: 98f9e1fb0c5a (carried) ; tree head at run: 9ba248d7
July (old baseline, exe b021ec14..., recording autorecord_2026-07-02_13-26-46.dem): 20282
archive-pov (new input, today): 5308

Why the number moved: posed hand mask 5222 inside the bind hand mask, 86 outside

## Old baseline log lines (gate-forward-integration-head.log)
    OK   the posed hand's mask is large enough to judge = 18929 (>= 8000)

## New run log lines (this window)
    OK   the posed hand's mask is large enough to judge = 5308 (>= 4500)

## Frames
new measurement pair: papply vs papplyslot0  ->  changed=5308
new pictures: papply.bmp, papplyslot0.bmp
old pictures: applied-pose.bmp
new crop region: 740,470,420,211 ; old (July) crop region: 540,260,330,200

Green box = review region (old frames use the July bbox, new frames the new one).
Yellow box = measured bbox of the pair difference on the new frame.

Open 10-new-* first: does the picture show the thing the number claims?
Then compare 20-old-* (different recording: composition is expected to differ, only the claim must hold).
