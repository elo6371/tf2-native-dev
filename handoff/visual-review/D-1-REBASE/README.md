# D-1-REBASE visual review materials

Fourteen folders, one per presentation assertion whose Oct-19 pin was calibrated on the
July recording and is therefore stale on this host's archive-pov input (lead ruling:
D-1 = DEFERRED -> D-1-REBASE; root cause 81a2bbaf, N01 plan A).

## How to read a folder

| file | what it is |
|------|------------|
| `10-new-<frame>.png` | the archive-pov frame the new number is measured on; green box = review region, yellow box = measured bbox of the subtraction |
| `11-new-<frame>-crop.png` | 3x crop of the review region (this is the one to look at) |
| `02-pair-diff.png` | the subtraction the gate ran (pair A vs pair B): changed pixels painted red on the dimmed frame |
| `03-pair-diff-crop.png` | 3x crop of that subtraction |
| `20-old-<frame>.png` | archived July frame for the same claim (where archived); green box = July bbox |
| `21-old-<frame>-crop.png` | 3x crop of the July region |
| `READINGS.md` | July value, new value, verbatim old/new gate log lines, frames and hashes |

## What the reviewer is confirming

The new pins describe **this input's picture**, not a rendering defect. The recording and
camera changed on purpose; composition differs from July, so pixel totals differ. What must
hold: the number in `READINGS.md` is the thing the picture shows (mask size, margin, leak,
strip emptiness), and no ViewModel-content regression is hiding inside the change.

## Provenance

- Old frames: `evidence/viewmodel/presentation/*.bmp` (tracked). Their sha256 match the July
  run 20261019140801-2117 summary exactly, frame by frame:
  bind-pose=frame.bind, applied-pose=frame.apply, world=frame.world, arms-slot0/1=frame.pslot0/1,
  fullmodel-slot0/1=frame.kslot0/1, body-natural=frame.bon, body-slot0/1=frame.bslot0/1.
- July `pbind`/`papply`/`pbodyoff`/`papplyslot0` were never archived; for the pose groups the
  July `bind-pose`/`applied-pose` pair is shown as the closest archived reference and
  `READINGS.md` says so.
- New frames: the REBASE measurement run's capture directory; `provenance.json` records every
  file's sha256 and the log paths, plus the recording basename/bytes/sha256 and both executable hashes.
- **First-person latch (FP-2, V0.1-SCOPE.md §4)**: every capture runs `--first-person on`;
  `world`/`kworld` are the two no-ViewModel controls and pass `--first-person off` explicitly,
  so FP-3's default flip cannot change a frame. The exact per-frame capture command is recorded in
  `provenance.json` (`capture_commands` + `capture_common_args`).
- **Incident note (2026-11-25 19:07)**: the D-1 first run's staging directory
  `.scratch/viewmodel-presentation-20261125150314-47888` was deleted by mistake during cleanup
  (operator accident, not evidence fabrication). That run's readings are preserved verbatim in
  `t108-viewmodel/.scratch/vm-five-20261125/presentation.log` (166 lines, all fourteen failing
  assertions quoted) and in the preserved dry-run sample at
  `t108-viewmodel/.scratch/vm-five-20261125b/d1-materials/sample/` (114 PNGs + provenance.json
  frame hashes; that sample is not part of the commit).
  The REBASE forward run regenerates all originals; nothing in this review depends on the
  deleted directory.
- **Sign-off**: fill the verdict cell of every row in `CHECKLIST.md` with 是 / 否 / 看不清 plus
  the date and initials. A 否 or 看不清 row blocks the commit.

## Regenerate

```sh
python make-materials.py \
  --old  <worktree>/evidence/viewmodel/presentation \
  --old-log <worktree>/evidence/viewmodel/presentation/gate-forward-integration-head.log \
  --new  <measurement run dir> \
  --new-log <gate log of that run> \
  --out  <this directory> \
  --recording <pinned .dem> \
  --gate <worktree>/viewmodel-presentation-check.sh \
  --readme <this file>
```

The generator never invents numbers: `CHECKLIST.md` and each `READINGS.md` quote the gate log
lines it was given, and the pair-difference images are recomputed from the BMPs.

## Run facts

- Report baseline HEAD: db2f85b7
- Tree head at run: 9ba248d7
- Gate: viewmodel-presentation-check.sh sha256 ddefa71c92166ae9f1fee9efde619ce63f6eb0199091e77555ea7c1343b0be16
- Executable: c06138e44fa0497be4c05c0b5c4811026751aa4146f6db57aa825d9415a61cf7 (carried copy; local path redacted)
- Exe source tree: 98f9e1fb0c5a (carried)
- Captures: --first-person on (FP-2); world/kworld controls pass --first-person off.
- Mutation: 12 assertions, 0 failures; 9 captures (5 baseline + 3 mutants + 1 restored);
  MUTATION-CAUGHT=PASS (3 of 3); post-mutation clean rebuild from 9ba248d7 gave exe
  af9362925355ad37b23a2af10e9e6096468d670db4445671aee5d061e2517762.
- Concurrency disclosure: capture #18 (bflat) overlapped a foreign capture process at
  22:02:17-22:04:0x; it was re-captured alone and compared byte-identical (cmp) to the
  forward BMP, and the gate's bflat assertions passed.
