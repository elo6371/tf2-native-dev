# g09 scope-range-owns-pixels

Gate assertion: viewmodel-presentation-check.sh:582
Report baseline HEAD: db2f85b7
Exe: c06138e44fa0497be4c05c0b5c4811026751aa4146f6db57aa825d9415a61cf7 (carried copy; local path redacted)
Exe source tree: 98f9e1fb0c5a (carried) ; tree head at run: 9ba248d7
July (old baseline, exe b021ec14..., recording autorecord_2026-07-02_13-26-46.dem): 1302
archive-pov (new input, today): 0

Why the number moved: forced slot 1 moves 19182 px (= union); forced slot 0 moves 0

## Old baseline log lines (gate-forward-integration-head.log)
    OK   the scope range owns pixels = 1302 (>= 200)

## New run log lines (this window)
    (no line for this key in the new log)

## Frames
new measurement pair: bon vs bslot0  ->  changed=0
new pictures: bon.bmp, bslot0.bmp
old pictures: body-natural.bmp, body-slot0.bmp, body-slot1.bmp
new crop region: 1100,180,164,501 ; old (July) crop region: 640,340,120,260

Green box = review region (old frames use the July bbox, new frames the new one).
Yellow box = measured bbox of the pair difference on the new frame.

Open 10-new-* first: does the picture show the thing the number claims?
Then compare 20-old-* (different recording: composition is expected to differ, only the claim must hold).
