# S19.7 dynamic-brush rotation -- on-machine before/after capture plan

Status: READY TO RUN. Owner r6-brush. Do NOT run inside the verify lock without
coordinating with the lead suite owner (lock file D:/TF2_Native_Delivery/proven/.scratch/verify-all.lock).

## What this proves
dynamicBrushRotationRows used to write a column permutation of Source AngleMatrix instead of
the matrix itself. The lock-free proof already shows RED/GREEN (evidence/dynamic-brush/unfixed/,
evidence/dynamic-brush/fixed/). This capture is the independent, on-machine proof: the same
demo tick, the same engine build flags, two binaries that differ ONLY in those nine lines.

## Binaries (both built here, same compiler, same flags)
  prefix  (UNFIXED, from a58756ff via git stash)  D:/TF2_Native_Worktrees/t129-brush/evidence/dynamic-brush/tf2_demo_native-prefix.exe
    sha256 5c535823a126ac15c406358aa295bf1fe2c3557fd1aa112b7b262e18ddb11b5c  (4834304 bytes)
  postfix (FIXED, rows[]=m00,m01,m02 / m10,m11,m12 / m20,m21,m22)  D:/TF2_Native_Worktrees/t129-brush/evidence/dynamic-brush/tf2_demo_native-postfix.exe
    sha256 708d1fe435d0982a52c115e063a56ff23351ea4650bdc2c0bb89c194d97a59cb  (4834304 bytes)

## Command lines
Exactly as written in CAPTURE-ARGV-prefix.txt / CAPTURE-ARGV-postfix.txt. Every path is
absolute on purpose: proven/tools/lockrun.sh chdirs into proven/ before exec.

## IMPORTANT -- do not trip LOCKRUN=TRACKED-DIRTY (exit 97)
lockrun.sh snapshots `git status` of native/tests/fixtures and evidence INSIDE proven/ and
aborts if they change mid-run. Both --capture-frame and TF2_NATIVE_TRACE therefore point into
the t129-brush worktree (evidence/dynamic-brush/), never into proven/. Keep them there.

## The reading -- what to compare
For each arm, in the trace, take:
  1. the `brush: dyn model=*N ent=E class=C origin=X,Y,Z angles=P,Y,R ...` row for the FIRST
     model with tris>0 and hidden=0 (main.cpp:17218-17228); on pl_upward tick 1200 that is *103
     (ent=246, func_door, faces=6 tris=12, bounds (-48,-6,-64.2)..(48,6,64.2)).
  2. `gpu: world brush dynamic draw ... sample=(bx,by,bz)` (main.cpp:17233-17238) -- this is the
     FIRST vertex pushed this frame, i.e. convert(pose(v0)) for that model.
  3. `gpu: world metric scale=S center=cx,cy minZ=mz` (main.cpp:14465).

Convert the sample back to map units:  mapX = bx/S + cx   mapY = by/S + cy   mapZ = (bz-0.1)/S + mz

Discriminator (the door is 128.4 units tall and 12 units thick in its own model space):
  CORRECT  mapZ - originZ ~= +-64.2   and   mapY - originY ~= +-6
  DEFECT   mapZ - originZ ~= +-6      and   mapY - originY ~= +-64.2   (Y and Z exchanged)
With S ~= 1.4648e-4 that is ~0.0094 vs ~0.00088 in box units: a 10x separation, so the two
arms cannot be confused. The defect arm also lands at the WRONG WORLD POSITION, not merely a
wrong orientation, because the translation slots rows[3]/[7]/[11] are untouched but the vertex
offset inside the model is rotated into the wrong axis.

KEY POINT for the fixture question: the defect fires at angles = (0.0000, 0.0000, 0.0000) too.
At zero angles the permutation is still the Y<->Z exchange (rows = [1 0 0 | 0 0 1 | 0 1 0],
determinant -1). So the plain func_doors already captured on pl_upward reproduce this; no
rotating door and no new demo are needed.

## Answer to (a) -- would any existing gate have caught it?
No. The fixture demos do contain the trigger: plain func_door, which carries m_angRotation.
Every existing gate is blind because dynamic-brush-check.sh compares only rows[3]/[7]/[11]
(world translation) against demo_open_probe --parent-rows, which also prints translation only;
DB-4's PASS (docs/reports/MASTER-TASKLIST.md:209, 'door moved 10,607 px') is pixel displacement.
No assertion anywhere reads the 3x3 block or the pushed sample.

## Answer to (b) -- cheapest fixture that does exercise rotation
The one already recorded: pl_upward_f12 at tick 1200. Zero-angle doors are sufficient because
the permutation is wrong even at identity. If a genuine non-zero brush angle is wanted as an
extra, koth_bagel_rc11 (installed at tf/download/maps) carries 4 func_door_rotating + 1
func_rotating; demo dfbce608c80a4d72a390c70c597f0377_match-20261101-1959-koth_bagel_rc11.dem
plays it. A synthetic drive is not needed and would be more work.

## Expected verdict lines
  prefix arm  : sample Z offset ~ 16x too small, Y/Z exchanged  -> FAIL(before)
  postfix arm : sample Z offset ~ 64.2 map units under origin    -> PASS(after)
