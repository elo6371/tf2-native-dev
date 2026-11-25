# g04 body-own-albedo

Gate assertion: viewmodel-presentation-check.sh:368
Report baseline HEAD: db2f85b7
Exe: c06138e44fa0497be4c05c0b5c4811026751aa4146f6db57aa825d9415a61cf7 (carried copy; local path redacted)
Exe source tree: 98f9e1fb0c5a (carried) ; tree head at run: 9ba248d7
July (old baseline, exe b021ec14..., recording autorecord_2026-07-02_13-26-46.dem): c_pro_rifle.vtf present
archive-pov (new input, today): c_sniperrifle.vtf (no c_pro_rifle)

Why the number moved: body keys today: materials/models/weapons/c_models/c_sniperrifle/c_sniperrifle.vtf

## Old baseline log lines (gate-forward-integration-head.log)
    OK   body: its own albedo is bound

## New run log lines (this window)
    OK   body: its own albedo is bound

## Frames
new measurement pair: bind vs bodyoff  ->  changed=33053
new pictures: bind.bmp
old pictures: body-natural.bmp
new crop region: 990,220,274,461 ; old (July) crop region: 600,190,220,430

Green box = review region (old frames use the July bbox, new frames the new one).
Yellow box = measured bbox of the pair difference on the new frame.

Open 10-new-* first: does the picture show the thing the number claims?
Then compare 20-old-* (different recording: composition is expected to differ, only the claim must hold).
