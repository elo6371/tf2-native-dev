#!/usr/bin/env bash
# lt4-ambient-capture.sh -- RETIRED 2026-12-01.
#
# WHY RETIRED
#   LT-4 was reworked and merged as a05937ed.  This capture driver asserted the
#   old contract: OFF reads arm=0, smooth+boost read arm=1, and each switch
#   ALONE (R2) must be pixel-identical to OFF because w was their conjunction.
#   The merged implementation decoupled the switches into a two-bit mask
#   (bit0 = smooth, bit1 = boost), so smooth alone arms bit0 and boost alone
#   arms bit1 by design; R2 and its "arm=1" pins are inverted evidence now.
#   The 0.25/0.08/1.35 formulas R1 compared were deleted in the same commit
#   (VDC continuous boost + r_lightaverage temporal smooth).
#
# REPLACEMENT GATE AND PROOF
#   tools/lt-clean-matte-gate.sh --mode lt4
#     bash tools/lt-clean-matte-gate.sh --exe <abs-exe> --demo <abs-demo> \
#       --out <abs-out> --mode lt4 --tick 30000 --smooth-tick 64161
#   It asserts the decoupled mask (boost alone must read arm=2, smooth alone
#   arm=1), requires boosted>0 at --tick 30000, and requires smooth_sha to differ
#   from the leaf-lit OFF frame at --smooth-tick 64161.  Merge proof:
#   docs/reports/MASTER-TASKLIST.md section 3 and
#   docs/PROJECT-STATUS-2026-12-01.md section 5 item 2.
#
# This file is a tombstone. It runs no product and never reports PASS.
set -uo pipefail
cat >&2 <<'EOF'
lt4-ambient-capture.sh is RETIRED (2026-12-01).
LT-4 now runs through tools/lt-clean-matte-gate.sh --mode lt4
  (proof: --tick 30000 --smooth-tick 64161; see docs/reports/MASTER-TASKLIST.md
   section 3 and docs/PROJECT-STATUS-2026-12-01.md section 5 item 2).
This tombstone runs nothing and never reports PASS.
EOF
echo "LT4-AMBIENT-CAPTURE=RETIRED"
exit 2
