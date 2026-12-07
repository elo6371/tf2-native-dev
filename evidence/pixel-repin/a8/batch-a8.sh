#!/usr/bin/env bash
# a8 batch: run the a8 gate from the worktree (cwd is irrelevant: the gate cds itself).
cd /d/TF2_Native_Worktrees/t117-merge || exit 2
date +%H:%M:%S
bash a8-move-blend-check.sh
rc=$?
date +%H:%M:%S
echo "A8_GATE_RC=$rc"
exit $rc
