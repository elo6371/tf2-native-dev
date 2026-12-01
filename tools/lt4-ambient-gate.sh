#!/usr/bin/env bash
# lt4-ambient-gate.sh -- RETIRED 2026-12-01.
#
# WHY RETIRED
#   LT-4 was reworked and merged as a05937ed ("fix(lt4): decouple ambient
#   smooth/boost; VDC continuous boost + r_lightaverage temporal smooth").  That
#   commit removed the 0.25 lerp / 0.08 dark test / 1.35 lift this gate pinned,
#   deleted the `ambientCubeArmEffective()` conjunction (smooth && boost && leaf)
#   in favour of independent ambientSmoothEffective()/ambientBoostEffective()
#   predicates, and changed lightingParams.w from arm=0/1 to a two-bit mask
#   (bit0 = smooth, bit1 = boost).  Its R2 premise -- one switch alone must stay
#   pixel-inert -- is now false BY DESIGN.
#
#   Measured on this tree (2026-12-01): `bash tools/lt4-ambient-gate.sh
#   --structural-only` printed LT4-AMBIENT-GATE=STRUCTURAL-FAIL, red on S7a,
#   S7b, S8a-S8e, S9d, S10a, S10c and S10d.  The harness is stale, not the
#   product; porting it would mean rewriting every structural pin and R1-R4
#   against the new contract.
#
# REPLACEMENT GATE AND PROOF
#   tools/lt-clean-matte-gate.sh --mode lt4
#     bash tools/lt-clean-matte-gate.sh --exe <abs-exe> --demo <abs-demo> \
#       --out <abs-out> --mode lt4 --tick 30000 --smooth-tick 64161
#   The merge proof (a05937ed) is recorded in docs/reports/MASTER-TASKLIST.md
#   section 3 and docs/PROJECT-STATUS-2026-12-01.md section 5 item 2: boost at
#   --tick 30000, smooth at --smooth-tick 64161, each asserted as an independent
#   arm bit; mutation red and two-family pin SAME.
#
# This file is a tombstone. It runs no product and never reports PASS.
set -uo pipefail
cat >&2 <<'EOF'
lt4-ambient-gate.sh is RETIRED (2026-12-01).
LT-4 now runs through tools/lt-clean-matte-gate.sh --mode lt4
  (proof: --tick 30000 --smooth-tick 64161; see docs/reports/MASTER-TASKLIST.md
   section 3 and docs/PROJECT-STATUS-2026-12-01.md section 5 item 2).
This tombstone runs nothing and never reports PASS.
EOF
echo "LT4-AMBIENT-GATE=RETIRED"
exit 2
