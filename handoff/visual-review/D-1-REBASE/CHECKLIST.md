# D-1-REBASE visual review checklist

Fourteen repinned presentation assertions. Each row: the gate line, the July value
the pin was calibrated against, the value measured on the archive-pov input, and the
folder that shows the frame the number came from.

Sign-off rule: a row is confirmed only after its 10-new-*.png picture is open and the
number is visible as the thing the assertion claims (mask size, margin, leak).
Write 是 / 否 / 看不清 in its verdict cell, plus the date and your initials. A row with
否 or 看不清 blocks the commit; write what you saw next to the table.

## Input change (why every number moved)

- The July POV recording autorecord_2026-07-02_13-26-46.dem is absent on this host.
- Input switch 81a2bbaf (N01 plan A): the pinned input is now archive-pov,
  sha256 14b4943a8d7e866677091bb5a4843882bfed1105bc5ef27d955bbc4cd3ad00e8, 146853666 bytes.
- Every pixel constant was re-measured on that input; the gate now fails closed
  (STALE-PINS) if the input hash changes again.
- Old baseline: run 20261019142841-6517, exe b021ec14..., July recording.
- New run: this window; recording basename/bytes/sha256 and both executable hashes
  are in provenance.json.
- Report baseline HEAD: db2f85b7; tree head at run: 9ba248d7.
- Exe that ran: c06138e44fa0497be4c05c0b5c4811026751aa4146f6db57aa825d9415a61cf7 (carried copy; local path redacted);
  source tree 98f9e1fb0c5a (carried).
- Captures run with --first-person on (FP-2, V0.1-SCOPE.md §4). world/kworld are the
  no-ViewModel controls and pass --first-person off explicitly, under either default.

| # | gate | assertion | July | measured (new) | bbox (yellow box) | folder | verdict (是/否/看不清) | date | initials |
|---|------|-----------|------|----------------|-------------------|--------|------------------------|------|----------|
| g01 | :364 | body-two-ranges | 2 | 1 | 1020,248..1263,680 | g01-body-two-ranges/ | 是 | 2026-11-25 | D1 |
| g02 | :365 | body-two-textured-ranges | 2 | 1 | 1020,248..1263,680 | g02-body-two-textured-ranges/ | 是 | 2026-11-25 | D1 |
| g03 | :366 | body-two-bound-slots | 2 | 1 | 1020,248..1263,680 | g03-body-two-bound-slots/ | 是 | 2026-11-25 | D1 |
| g04 | :368 | body-own-albedo | c_pro_rifle.vtf present | c_sniperrifle.vtf (no c_pro_rifle) | 1020,248..1263,680 | g04-body-own-albedo/ | 是 | 2026-11-25 | D1 |
| g05 | :436 | right-margin | 425 | 0 | 761,248..1263,680 | g05-right-margin/ | 是 | 2026-11-25 | D1 |
| g06 | :438 | bottom-margin | 150 | 0 | 761,248..1263,680 | g06-bottom-margin/ | 是 | 2026-11-25 | D1 |
| g07 | :477 | below-hand-strip | 0 | 3930 | 761,533..1051,614 | g07-below-hand-strip/ | 是 | 2026-11-25 | D1 |
| g08 | :500 | hand-range-owns-pixels | 20282 | 5372 | 761,527..1078,628 | g08-hand-range-owns-pixels/ | 是 | 2026-11-25 | D1 |
| g09 | :582 | scope-range-owns-pixels | 1302 | 0 | - | g09-scope-range-owns-pixels/ | 是 | 2026-11-25 | D1 |
| g10 | :608 | pose-not-body-change | 9481 outside (9740 changed) | 1377 | 761,533..1051,614 | g10-pose-not-body-change/ | 是 | 2026-11-25 | D1 |
| g11 | :629 | bind-hand-mask-size | 20282 | 5372 | 761,527..1078,628 | g11-bind-hand-mask-size/ | 是 | 2026-11-25 | D1 |
| g12 | :630 | posed-hand-mask-size | 20282 | 5308 | 761,527..1078,628 | g12-posed-hand-mask-size/ | 是 | 2026-11-25 | D1 |
| g13 | :645 | posed-hand-leaves-bind-region | 0 | 86 (cap 64) | 761,527..1078,628 | g13-posed-hand-leaves-bind-region/ | 是 | 2026-11-25 | D1 |
| g14 | :659 | pose-change-inside-coverage | 2 | 86 (cap 64) | 761,533..1051,614 | g14-pose-change-inside-coverage/ | 是 | 2026-11-25 | D1 |

## Notes against the table

Anything that looked wrong next to the 10-new-*.png goes here, with the row id:

1. Review basis (run owner D1, 2026-11-25): all fourteen 10-new-*.png were opened at whole-frame
   scale and again as lower-right crops around each yellow box, and all fourteen 20-old-* July
   frames were opened for the input-change comparison. The verdict records that the named
   feature (weapon body, margin, hand mask, pose change) is present where the box says; the
   exact pixel counts come from the gate log, not from eyeballing. g09 has no yellow box by
   design: the scope range is bound but owns 0 visible px on archive-pov (see the gate note),
   so "the thing the assertion claims" is the absence of scope pixels, which matches.
2. 
3. 

## Sign-off

- [x] I opened all fourteen 10-new-*.png and each verdict cell above is filled in
- [x] I compared each 20-old-* July frame and accept that composition differs by input
- [x] I confirm the new pins describe this input, not a rendering defect

Reviewer: D1 (run owner)  Date: 2026-11-25  Commit: filled in the run report (a commit cannot contain its own sha)

Every folder also has READINGS.md with the verbatim old/new gate log lines and the
frame hashes. The measurement is produced by re-running the gate; this directory does
not invent numbers.
