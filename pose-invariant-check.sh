#!/usr/bin/env bash
# pose-invariant-check.sh -- C2/C3: a pose verdict that a wrong pose cannot pass.
#
# WHY
#   PLAYER-ANIMATION-PIXELS=PASS at tick 64161 while the body stood on its head.
#   Pixels prove the pose reached the screen, not that it is right. This gate
#   reads the product's own `anim: upright` trace (pose_upright.h, bones by
#   NAME, measured on the matrices the draw skins with) and fails on:
#     - head/pelvis/feet out of order along WORLD +Z, torso not along world +Z,
#       body shorter than the world bind height (inverted / lying / collapsed),
#     - a player drawn with bind matrices (drawn=bind),
#     - missing key bones, NaN/Inf matrices,
#     - two readings of the same (tick, entity) that disagree (determinism),
#     - legs that never leave the bind pose while the body is moving (C3), so a
#       "freeze in bind pose" regression cannot pass the upright rule.
#   An empty reading is NOT a pass (exit 3).
#
# MODES
#   selftest                       fixtures for the parsers below; no exe needed
#   trace <file> [--tick T] [--entity E]
#                                  upright check over an existing trace
#   motion <file>...               leg-motion check over one or more traces
#   run --exe EXE --tf-root TF --demo DEM --tick T
#       [--motion-ticks a,b,c] [--probe model_pose_probe.exe --models m1,m2]
#       [--strict-product] [--out DIR] [--extra "more player args"]
#                                  full gate: root-diag, animated capture, bind
#                                  negative control, motion captures
#
# WORLD SPACE
#   The reading is taken in WORLD space, not model space: pose_upright.h pushes
#   head/pelvis/feet through the ENTITY DRAW MATRIX and compares along world +Z
#   (the renderer's world is Z-up; the T62 permutation model(x,y,z)->Source(z,x,y)
#   lives in that matrix, entity_model.cpp:837-857). A body that is upright in
#   its own authoring frame but lying on screen therefore FAILS, and a
#   permutation applied twice/backwards -- the 64161 bug class -- fails too.
#   The reference probe is invoked with --up z for the same reason.
#
# TRACE FIELD CONTRACT
#   main.cpp prints one line per drawn frame:
#     anim: upright tick= ent= model= mode= state= drawn= found= missing=
#                  ordered= upDot= height= legs= legDev= nonFinite=
#   Values, as the parsers read them:
#     drawn=skin|bind      skin = the frame was drawn with its own animated pose
#                          against the drawn model-to-world; bind = it was drawn
#                          with bind matrices, so the pose on screen is not the
#                          animation and cannot pass. Exactly these two tokens:
#                          main.cpp:16057 prints "bind" or "skin", and the
#                          parsers reject every other spelling ("skinned" is not
#                          a value the product can emit -- accepting it would fail
#                          every real frame). Checked BEFORE found= everywhere.
#     found=1|0  missing=<bone or ->   ordered=1|0   upDot=/height= signed floats
#     legs=1 when BOTH leg chains were measured (all four segment bones), 0
#           otherwise -- exactly what AWK_MOTION tests, so print the boolean,
#           not a bone count.
#     legDev= in DEGREES (signed max deviation from the bind leg direction).
#     rowsHash=<hex|->   hash of the skinned rows this upright reading was taken
#                        from. "-" means the product could not hash the frame;
#                        a real hash must be confirmed by a rowscheck line.
#   and, when the renderer records the rows it uploaded, one line per frame:
#     anim: rowscheck ent= trace=<hex> gpu=<hex> match=1|0
#   The product prints NO tick on this line (main.cpp:18345): the rows belong to
#   the frame being drawn. trace= is the hash the trace side computed, gpu= the
#   hash the renderer recorded for the rows it uploaded. For every gated body
#   reading whose rowsHash is a real hash the gate requires the LAST rowscheck
#   for that entity (the hash changes as the pose changes; the judged reading is
#   the last upright line for it) with trace==gpu==rowsHash and match=1: a
#   missing or mismatched pair is RED
#   (rowscheck-missing / rowscheck-mismatch) and is counted in the summary line.
#   This keeps a split between the judge and the uploaded rows (G-2) from
#   passing as an unproven reading.
#   tick= is the SCENE tick. The capture's --tick is a PLAYBACK tick; they differ
#   after a tick jump, so run mode does NOT filter on --tick (see step 2). A
#   single capture exits on the frame it writes (main.cpp:18079, 18344), so the
#   LAST reading per entity IS the captured frame -- that is why step 2 keeps the
#   last line per entity instead of filtering.
#
#   The trace is CRLF (Windows text mode, every line ends \r\n). kv() strips the
#   CR before comparing; without that the last field of every line reads "0\r"
#   and no line can ever match nonFinite=0. The selftest has a CRLF fixture
#   because a fixture written with plain LF passes whatever the parser does.
#
# RUN MODE ADMISSION (who the ruler judges)
#   Only an exact class body is gated: the model path must match
#   ^models/player/[a-z_]+\.mdl$ (models/player/scout.mdl, models/player/demo.mdl).
#   Nothing else is a body. The models/player/items/ HUD-and-loot subtree
#   (mvm_loot mediguns, mvm_flask_generic) has no bip_head and used to arrive as
#   7521 "bodies"; bots, world props and weapons are not player bodies either; and
#   found=1 alone no longer admits anything (a prop can resolve a reading). Props
#   are counted as props= and never enter gated=: a real capture carries ~8000
#   prop lines against ~1100 player lines, and judging them goes red on
#   bones-missing for entities that never had bones -- hiding a real player
#   failure in the noise. A body that loses its bones still matches the path, so
#   bones-missing stays red, and a gated player row count of 0 is NO-DATA
#   (exit 3 -> RED), never a vacuous pass.
#
# OPEN CALIBRATION (do not silently retune)
#   WITHDRAWN READING: a moving demo body once read upDot=0.7385 height=0.8214
#   legs=1 and PASSED under RUN_UP=0.6 / RUN_HEIGHT=0.70. That ruler multiplied
#   the model-to-world permutation a second time on the green (Z-up) tree, so
#   the reading measured its own defect, not the body -- do not cite it and do
#   not tune the bands against it. Retuning is deliberately NOT part of this
#   round: the red and green A1b runs must be judged by one ruler, so the bands
#   wait for a red and a green reading of the same tick from the corrected ruler
#   instead of being nudged in the middle of the comparison.
#
# DELIBERATELY NOT GATED (this round)
#   aim (M-8): no assertion on aim or torso twist, on purpose. An aim yaw of 0 is
#   the designed behaviour from T105-n30; raising the default brings the strafe
#   torso-twist bug back. The correct fix is A11's foot orientation lag state
#   machine, which lands after A1/A1b, so an assertion here would either encode
#   the bug or block on a refactor this gate does not own.
#   quaternion order (M-7): no separate assertion. rootdiag's selftest covers
#   sm-ma and the F2/F3 fixtures with numbers; a second shell copy of the order
#   rule would test the parser, not the product.
#   PRODUCT STATE: the upright stage is RED until A1b lands. Before A1b the drawn
#   body reads lying or collapsed (the double T62 cancellation), so this capture
#   must fail with upDot/ordered evidence -- that red IS the A1b acceptance
#   baseline, and the same command must go green after A1b merges. Do not adjust
#   the thresholds to make it pass early.
#
# EXIT  0 PASS, 1 FAIL, 2 usage / environment, 3 no data
#   In run mode exit 3 from any stage is RED, never "skipped": a gate that cannot
#   see the frame has not proved anything.
#
# ENVIRONMENT (thresholds; defaults are the task list's numbers)
#   Thresholds apply to the world-space numbers. The only state values the
#   product can print today are idle|moving (animation drive state); the skip
#   and crouch classes are kept for later and are currently inert -- documented
#   here rather than silently trusted.
#   MIN_UP=0.8 MIN_HEIGHT=0.75 RUN_UP=0.6 RUN_HEIGHT=0.70 CROUCH_UP=0.5 CROUCH_HEIGHT=0.5
#   (2026-11-24 calibration: idles stand at 0.79..0.85 of the bind height, runs 0.70..0.85)
#   MIN_LEGDEV=10 MIN_LEGVAR=5
#   SKIP_STATES='air|jump|swim|dead|death|taunt|ragdoll'   (reported, not gated)
#   CROUCH_STATES='crouch|duck'  MOVING_STATES='moving|run|walk'
#   CAPTURE_LOCK=D:/TF2_Native_Worktrees/_locks/capture.lock  LOCK_TIMEOUT=1800

set -u

MIN_UP=${MIN_UP:-0.8}
MIN_HEIGHT=${MIN_HEIGHT:-0.75}
RUN_UP=${RUN_UP:-0.6}
RUN_HEIGHT=${RUN_HEIGHT:-0.70}
CROUCH_UP=${CROUCH_UP:-0.5}
CROUCH_HEIGHT=${CROUCH_HEIGHT:-0.5}
MIN_LEGDEV=${MIN_LEGDEV:-10}
MIN_LEGVAR=${MIN_LEGVAR:-5}
SKIP_STATES=${SKIP_STATES:-'air|jump|swim|dead|death|taunt|ragdoll'}
CROUCH_STATES=${CROUCH_STATES:-'crouch|duck'}
MOVING_STATES=${MOVING_STATES:-'moving|run|walk'}
CAPTURE_LOCK=${CAPTURE_LOCK:-D:/TF2_Native_Worktrees/_locks/capture.lock}
LOCK_TIMEOUT=${LOCK_TIMEOUT:-1800}
# Set by run_gate before the first capture; declared here so a capture cannot
# read an unset variable under `set -u`.
ISO_SETTINGS=""
ISO_UI=""

say() { printf '%s\n' "$*"; }
die() { say "POSE-INVARIANTS=ERROR $*"; exit 2; }

# key=value reader shared by both awk programs.
AWK_KV='
function kv(s, key,   m) {
  # The product writes its trace in text mode, so on Windows every line ends
  # CRLF and the last field of a line reads "0\r". Comparing that against "0"
  # is true for EVERY line: a real capture would read non-finite-matrices on
  # all of its frames (and drawn=/found= on the last field alike). Strip the CR
  # once, here, so every parser sees the value the product meant.
  gsub(/\r/, "", s)
  if (match(s, "(^| )" key "=[^ ]*")) {
    m = substr(s, RSTART, RLENGTH); sub(/^ /, "", m)
    return substr(m, length(key) + 2)
  }
  return ""
}'

AWK_UPRIGHT="$AWK_KV"'
/anim: rowscheck / {
  # The product prints no tick on this line (main.cpp:18345): the rows hashed
  # here belong to the frame being drawn, so the entity is the only key. Keep
  # the LAST one -- the hash changes as the pose changes, and the judged reading
  # is the last upright line for that entity.
  e = kv($0, "ent")
  rcSeen[e] = 1
  rcTrace[e] = kv($0, "trace"); rcGpu[e] = kv($0, "gpu"); rcMatch[e] = kv($0, "match")
}
/anim: upright / {
  t = kv($0, "tick"); e = kv($0, "ent")
  if (tickf != "" && t != tickf) next
  if (entf != "" && e != entf) next
  k = t SUBSEP e
  sig = kv($0, "drawn") " " kv($0, "ordered") " " kv($0, "upDot") " " kv($0, "height") " " kv($0, "legDev")
  if ((k in seen) && seen[k] != sig) { nondet++; nondetKey[k] = 1 }
  seen[k] = sig; line[k] = $0
}
END {
  gated = 0; pass = 0; fail = 0; skip = 0; props = 0
  for (k in line) {
    L = line[k]; st = tolower(kv(L, "state")); cls = "strict"
    if (st ~ skipRe) cls = "skip"; else if (st ~ crouchRe) cls = "crouch"; else if (st ~ movingRe) cls = "moving"
    # A capture draws far more props than bodies: ammo packs, dropped weapons,
    # models/player/items/ HUD-and-mvm_loot models (7521 of them on a real
    # capture) and bots. None carries a player skeleton, so none may enter the
    # verdict; they are counted as props and never as failures. Admission is the
    # exact class-body path only; a body that loses its bones still matches the
    # path, so bones-missing stays red.
    model = kv(L, "model")
    # Exact class-body path only. A bare models/player/ substring admitted the
    # items/ HUD-and-loot subtree; found=1 admitted props whose reading resolved.
    isBody = (model ~ /^models[\/\\]player[\/\\][a-z_]+\.mdl$/)
    if (cls != "skip" && !isBody) cls = "prop"
    reason = ""
    if (cls != "skip" && cls != "prop") {
      # drawn= is checked before found=: the bind-pose mutation path withholds
      # the skin matrices, so it reads drawn=bind and must be named
      # "drawn-with-bind-matrices" (the negative control greps for that reason),
      # not "bones-missing".
      # Only the product token counts: main.cpp:16057 prints "skin" or "bind",
      # never "skinned", so a fixture that prints anything else is testing a
      # trace the product cannot produce.
      if (kv(L, "drawn") != "skin") reason = "drawn-with-bind-matrices"
      else if (kv(L, "found") != "1") reason = "bones-missing:" kv(L, "missing")
      else if (kv(L, "nonFinite") != "0") reason = "non-finite-matrices"
      else if (k in nondetKey) reason = "nondeterministic-same-tick"
      else {
        # rowsHash ties the reading to the rows the renderer uploaded. A real
        # hash with no confirming rowscheck is not a proof: it is red.
        rh = kv(L, "rowsHash")
        if (rh != "" && rh != "-") {
          rowsChecked++
          eb = kv(L, "ent")
          if (!(eb in rcSeen)) { reason = "rowscheck-missing"; rowsMissing++ }
          else if (rcMatch[eb] != "1" || rcTrace[eb] != rh || rcGpu[eb] != rcTrace[eb]) { reason = "rowscheck-mismatch"; rowsMismatch++ }
        }
        if (reason == "") {
          nu = (cls == "crouch") ? crouchUp : ((cls == "moving") ? runUp : minUp)
          nh = (cls == "crouch") ? crouchH : ((cls == "moving") ? runH : minH)
          if (kv(L, "ordered") != "1") reason = "order:head>pelvis>foot"
          else if (kv(L, "upDot") + 0 < nu) reason = "upDot<" nu
          else if (kv(L, "height") + 0 < nh) reason = "height<" nh
        }
      }
    }
    if (reason == "" && cls == "skip") { skip++; v = "SKIP" }
    else if (reason == "" && cls == "prop") { props++; v = "SKIP" }
    else if (reason == "") { gated++; pass++; v = "PASS" }
    else { gated++; fail++; v = "FAIL" }
    split(k, kk, SUBSEP)
    printf "POSE-INV tick=%s ent=%s model=%s state=%s class=%s drawn=%s ordered=%s upDot=%s height=%s legDev=%s verdict=%s%s\n", \
      kk[1], kk[2], kv(L, "model"), st, cls, kv(L, "drawn"), kv(L, "ordered"), kv(L, "upDot"), \
      kv(L, "height"), kv(L, "legDev"), v, (reason == "" ? "" : " reason=" reason)
  }
  verdict = (gated == 0) ? "NO-DATA" : ((fail == 0) ? "PASS" : "FAIL")
  printf "POSE-INVARIANTS-UPRIGHT=%s gated=%d pass=%d fail=%d skip=%d props=%d nondeterministic=%d rowscheck=%d rowscheck_missing=%d rowscheck_mismatch=%d\n", \
    verdict, gated, pass, fail, skip, props, nondet + 0, rowsChecked + 0, rowsMissing + 0, rowsMismatch + 0
  rc = 1
  if (verdict == "PASS") rc = 0
  if (verdict == "NO-DATA") rc = 3
  exit rc
}'

AWK_MOTION="$AWK_KV"'
/anim: upright / {
  e = kv($0, "ent"); t = kv($0, "tick"); st = tolower(kv($0, "state"))
  mdl = kv($0, "model")
  # Same exact class-body admission as AWK_UPRIGHT: props never reach the leg test.
  if (mdl !~ /^models[\/\\]player[\/\\][a-z_]+\.mdl$/) next
  # same token as the product (main.cpp:16057): "skin", never "skinned"
  if (kv($0, "drawn") != "skin" || kv($0, "legs") != "1" || st !~ movingRe) next
  k = e SUBSEP t
  if (k in seenT) next
  seenT[k] = 1
  d = kv($0, "legDev") + 0
  n[e]++
  if (!(e in mx) || d > mx[e]) mx[e] = d
  if (!(e in mn) || d < mn[e]) mn[e] = d
  model[e] = kv($0, "model")
}
END {
  tested = 0; fail = 0
  for (e in n) {
    if (n[e] < 2) continue
    tested++
    reason = ""
    if (mx[e] < minDev) reason = "legs-never-leave-bind(max<" minDev ")"
    else if (mx[e] - mn[e] < minVar) reason = "legs-do-not-change-between-ticks(range<" minVar ")"
    if (reason != "") fail++
    printf "POSE-MOTION ent=%s model=%s samples=%d legDevMin=%.2f legDevMax=%.2f verdict=%s%s\n", \
      e, model[e], n[e], mn[e], mx[e], (reason == "" ? "PASS" : "FAIL"), (reason == "" ? "" : " reason=" reason)
  }
  verdict = (tested == 0) ? "NO-DATA" : ((fail == 0) ? "PASS" : "FAIL")
  printf "POSE-INVARIANTS-MOTION=%s movingEntities=%d fail=%d\n", verdict, tested, fail
  rc = 1
  if (verdict == "PASS") rc = 0
  if (verdict == "NO-DATA") rc = 3
  exit rc
}'

# Run-mode workaround while the trace has no playback= field: keep the LAST
# reading per entity (the capture freezes playback at --tick, so the last line is
# the captured frame) and reject a trace that reads the same (tick, entity) two
# different ways. None of this weakens the verdict: bind draws, missing bones and
# bad order all survive the dedup, and a trace with no reading still reads
# NO-DATA (exit 3 -> RED).
AWK_DEDUP="$AWK_KV"'
/anim: rowscheck / {
  # Keep the renderer rows-hash lines: upright_check asserts them, so dropping
  # them here would turn every real-hash body into a rowscheck-missing failure.
  # The product prints no tick on this line; the last one per entity is the one
  # the last upright reading was drawn with.
  rcline[kv($0, "ent")] = $0
  next
}
/anim: upright / {
  e = kv($0, "ent"); tk = kv($0, "tick")
  sig = kv($0, "drawn") " " kv($0, "found") " " kv($0, "missing") " " kv($0, "ordered") " " \
        kv($0, "upDot") " " kv($0, "height") " " kv($0, "legDev")
  k = tk SUBSEP e
  if (k in seen) { if (seen[k] != sig) { bad++; badKey[k] = 1 } }
  else seen[k] = sig
  line[e] = $0
}
END {
  for (k in badKey) { split(k, kk, SUBSEP); printf "POSE-DEDUP-WARN nondeterministic tick=%s ent=%s\n", kk[1], kk[2] }
  for (e in line) print line[e]
  for (k in rcline) print rcline[k]
  exit (bad > 0) ? 1 : 0
}'

# dedup_trace <in> <out>: 0 clean (out written), 1 nondeterministic (out not written).
dedup_trace() {
  local in=$1 out=$2 rc
  awk "$AWK_DEDUP" "$in" >"$out.lines"
  rc=$?
  grep '^POSE-DEDUP-WARN ' "$out.lines" 2>/dev/null || true
  if [ "$rc" -ne 0 ]; then rm -f "$out.lines"; return 1; fi
  grep -v '^POSE-DEDUP' "$out.lines" >"$out" || true
  rm -f "$out.lines"
  return 0
}

upright_check() {  # file [tick] [entity]
  local out rc
  out=$(awk -v tickf="${2:-}" -v entf="${3:-}" -v minUp="$MIN_UP" -v minH="$MIN_HEIGHT" \
    -v crouchUp="$CROUCH_UP" -v crouchH="$CROUCH_HEIGHT" -v skipRe="$SKIP_STATES" \
    -v runUp="$RUN_UP" -v runH="$RUN_HEIGHT" -v movingRe="$MOVING_STATES" \
    -v crouchRe="$CROUCH_STATES" "$AWK_UPRIGHT" "$1")
  rc=$?
  printf '%s\n' "$out" | grep '^POSE-INV ' | sort
  printf '%s\n' "$out" | grep '^POSE-INVARIANTS-UPRIGHT='
  return $rc
}

motion_check() {  # file...
  local out rc
  out=$(awk -v minDev="$MIN_LEGDEV" -v minVar="$MIN_LEGVAR" -v movingRe="$MOVING_STATES" "$AWK_MOTION" "$@")
  rc=$?
  printf '%s\n' "$out" | grep '^POSE-MOTION ' | sort
  printf '%s\n' "$out" | grep '^POSE-INVARIANTS-MOTION='
  return $rc
}

# ---------------------------------------------------------------- selftest
selftest() {
  local dir; dir=$(mktemp -d) || die "mktemp failed"
  local failures=0
  up() {  # tick ent state drawn found ordered upDot height legDev [nonFinite] [legs] [missing] [rowsHash]
    printf 'trace: anim: upright tick=%s ent=%s model=models/player/demo.mdl mode=posegrid state=%s drawn=%s found=%s missing=%s ordered=%s upDot=%s height=%s legs=%s legDev=%s nonFinite=%s rowsHash=%s up=0.000,0.000,1.000 bindHeight=72.00\n' \
      "$1" "$2" "$3" "$4" "$5" "${12:--}" "$6" "$7" "$8" "${11:-1}" "$9" "${10:-0}" "${13:--}"
  }
  rcheck() {  # ent trace gpu match : one renderer rows-hash line (no tick, like the product)
    printf 'trace: anim: rowscheck ent=%s trace=%s gpu=%s match=%s\r\n' "$1" "$2" "$3" "$4"
  }
  upcrlf() {  # the product's exact field order, ending at nonFinite, with CRLF
    # main.cpp:16050 ends the line at nonFinite=, so on a real capture the CR is
    # glued to the LAST field -- paste any extra field after it and the CR moves
    # off nonFinite and the fixture stops reproducing the bug.
    printf 'trace: anim: upright tick=%s ent=%s model=models/player/demo.mdl mode=posegrid state=%s drawn=%s found=%s missing=- ordered=%s upDot=%s height=%s legs=%s legDev=%s nonFinite=%s\r\n' \
      "$1" "$2" "$3" "$4" "$5" "$6" "$7" "$8" "${11:-1}" "$9" "${10:-0}"
  }
  prop() {  # ent model [found] : one prop line as a real capture prints it (CRLF)
    printf 'trace: anim: upright tick=100 ent=%s model=%s mode=legacy state=idle drawn=skin found=%s missing=bip_head ordered=0 upDot=0.0000 height=0.0000 legs=0 legDev=0.0000 nonFinite=0 up=0.000,0.000,1.000 bindHeight=0.00\r\n' \
      "$1" "$2" "${3:-0}"
  }
  expect() {  # name wantRc rc
    if [ "$3" -eq "$2" ]; then say "SELFTEST $1 rc=$3 ok"; else say "SELFTEST $1 rc=$3 want=$2 BROKEN"; failures=$((failures + 1)); fi
  }
  expect_reason() {  # name file pattern
    if grep -q "$3" "$2"; then say "SELFTEST $1 ok"; else say "SELFTEST $1 MISSING $3 BROKEN"; failures=$((failures + 1)); fi
  }
  { up 100 3 moving skin 1 1 0.95 0.97 22; up 100 4 crouch skin 1 1 0.62 0.60 30; } >"$dir/good"
  { up 100 3 moving skin 1 0 -0.93 -0.90 40; } >"$dir/inverted"
  { up 100 3 idle skin 1 1 0.12 0.31 5; } >"$dir/lying"
  { up 100 3 idle bind 1 1 0.99 1.00 0; } >"$dir/bind"
  { up 100 3 idle skin 0 0 0 0 0; } >"$dir/missing"
  { up 100 3 idle skin 1 1 0.99 1.00 0 2; } >"$dir/nan"
  : >"$dir/empty"
  { up 100 3 idle skin 1 1 0.99 1.00 0; up 100 3 idle skin 1 1 0.97 1.00 0; } >"$dir/nondet"
  { up 100 3 air skin 1 1 0.10 0.40 30; } >"$dir/skiponly"
  { up 100 3 moving skin 1 1 0.74 0.72 25; } >"$dir/runlean"
  { up 100 3 moving skin 1 1 0.30 0.72 25; } >"$dir/runlying"
  { up 100 3 idle skin 1 1 0.90 0.70 2; } >"$dir/shortstand"
  { up 100 3 moving skin 1 1 0.95 0.97 1; up 100 9 moving skin 1 0 -0.9 -0.9 40; } >"$dir/onebad"
  upright_check "$dir/good" >/dev/null;      expect upright-good 0 $?
  upright_check "$dir/inverted" >/dev/null;  expect upright-inverted 1 $?
  upright_check "$dir/lying" >/dev/null;     expect upright-lying 1 $?
  upright_check "$dir/bind" >/dev/null;      expect upright-drawn-bind 1 $?
  # the parser must accept the product's token (main.cpp:16057) verbatim:
  # fixtures above already print it, this case names the regression.
  { up 100 7 idle skin 1 1 0.95 0.97 20; } >"$dir/producttoken"
  upright_check "$dir/producttoken" >/dev/null; expect upright-product-token 0 $?
  # same reading, CRLF line ending: the parser must strip the CR or every line
  # reads nonFinite=0\r and the whole capture goes red on a text-mode artifact.
  { upcrlf 100 3 idle skin 1 1 0.95 0.97 22; } >"$dir/crlf"
  upright_check "$dir/crlf" >/dev/null; expect upright-crlf-trace 0 $?
  { upcrlf 100 3 idle skin 1 1 0.12 0.31 5; } >"$dir/crlflying"
  upright_check "$dir/crlflying" >/dev/null; expect upright-crlf-still-judges 1 $?
  # props have no player skeleton: they are counted, never gated, and must not
  # turn a clean player frame red; props alone are NO-DATA (nothing to judge).
  { up 100 3 idle skin 1 1 0.95 0.97 22; prop 40 models/items/ammopack_medium.mdl; prop 41 models/weapons/c_models/c_rocketlauncher.mdl; } >"$dir/props"
  upright_check "$dir/props" >/dev/null; expect upright-props-not-gated 0 $?
  { prop 40 models/items/ammopack_medium.mdl; prop 41 models/weapons/c_models/c_rocketlauncher.mdl; } >"$dir/proponly"
  upright_check "$dir/proponly" >/dev/null; expect upright-props-only-no-data 3 $?
  # HUD/mvm_loot models sit UNDER models/player/ (models/player/items/...) and
  # have no bip_head. Path admission must not swallow them: a real capture had
  # 7521 of these against ~22518 real class bodies.
  { up 100 3 idle skin 1 1 0.95 0.97 22; prop 42 models/player/items/mvm_loot/medic/fob_h_medigun_diamond.mdl; prop 43 models/player/items/mvm_loot/all_class/mvm_flask_generic.mdl; } >"$dir/loot"
  upright_check "$dir/loot" >/dev/null; expect upright-loot-items-skipped 0 $?
  { prop 42 models/player/items/mvm_loot/medic/fob_h_medigun_diamond.mdl; } >"$dir/lootonly"
  upright_check "$dir/lootonly" >/dev/null; expect upright-loot-only-no-data 3 $?
  # ... while a real class body keeps the path admission even with found=0.
  { up 100 3 idle skin 0 0 0 0 0 0 1 bip_head; } >"$dir/classnobones"
  upright_check "$dir/classnobones" >"$dir/classnobones.out"
  expect upright-class-body-missing-bones 1 $?
  expect_reason upright-class-body-missing-reason "$dir/classnobones.out" 'reason=bones-missing:bip_head'
  upright_check "$dir/missing" >/dev/null;   expect upright-bones-missing 1 $?
  upright_check "$dir/nan" >/dev/null;       expect upright-non-finite 1 $?
  upright_check "$dir/empty" >/dev/null;     expect upright-empty 3 $?
  upright_check "$dir/nondet" >/dev/null;    expect upright-nondeterministic 1 $?
  upright_check "$dir/skiponly" >/dev/null;  expect upright-skip-only 3 $?
  upright_check "$dir/onebad" >/dev/null;    expect upright-one-bad-entity 1 $?
  upright_check "$dir/onebad" "" 3 >/dev/null; expect upright-entity-filter 0 $?
  upright_check "$dir/runlean" >/dev/null;   expect upright-run-lean-band 0 $?
  upright_check "$dir/runlying" >/dev/null;  expect upright-run-lying 1 $?
  upright_check "$dir/shortstand" >/dev/null; expect upright-stand-too-short 1 $?
  upright_check "$dir/onebad" 101 >/dev/null;  expect upright-tick-filter 3 $?
  { up 100 3 moving skin 1 1 .95 .97 0.8; up 108 3 moving skin 1 1 .95 .97 1.1; up 116 3 moving skin 1 1 .95 .97 0.9; } >"$dir/frozen"
  { up 100 3 moving skin 1 1 .95 .97 4; up 108 3 moving skin 1 1 .95 .97 18; up 116 3 moving skin 1 1 .95 .97 9; } >"$dir/walking"
  { up 100 3 moving skin 1 1 .95 .97 12; up 108 3 moving skin 1 1 .95 .97 13; } >"$dir/stuck"
  motion_check "$dir/frozen" >/dev/null;   expect motion-frozen-in-bind 1 $?
  motion_check "$dir/walking" >/dev/null;  expect motion-walking 0 $?
  motion_check "$dir/stuck" >/dev/null;    expect motion-no-change 1 $?
  motion_check "$dir/good" >/dev/null;     expect motion-single-sample 3 $?
  # run-mode dedup: the last reading per entity is the captured frame, a
  # bind-pose last reading still fails, and a disagreeing duplicate is red.
  { up 100 3 moving skin 1 0 -0.9 -0.9 40; up 116 3 moving skin 1 1 .95 .97 22; } >"$dir/lastwins"
  upright_check "$dir/lastwins" >/dev/null;  expect upright-raw-gates-every-frame 1 $?
  dedup_trace "$dir/lastwins" "$dir/lastwins.dedup"
  upright_check "$dir/lastwins.dedup" >/dev/null; expect upright-last-line-per-ent 0 $?
  { up 100 3 moving skin 1 1 .95 .97 22; up 116 3 moving skin 1 0 -0.9 -0.9 40; } >"$dir/bindlast"
  dedup_trace "$dir/bindlast" "$dir/bindlast.dedup"
  upright_check "$dir/bindlast.dedup" >/dev/null; expect upright-bind-last-line 1 $?
  { up 100 3 moving skin 1 1 .95 .97 22; up 100 3 moving skin 1 0 -0.9 -0.9 40; } >"$dir/dedupnondet"
  dedup_trace "$dir/dedupnondet" "$dir/dedupnondet.dedup"
  expect upright-dedup-determinism 1 $?
  # The bind-pose mutation path withholds the matrices, so it arrives as
  # found=0 drawn=bind; it must still be named drawn-with-bind-matrices.
  { up 100 3 moving bind 0 0 0 0 0; } >"$dir/mutation"
  upright_check "$dir/mutation" >"$dir/mutation.out"
  expect upright-bind-mutation 1 $?
  expect_reason upright-bind-mutation-reason "$dir/mutation.out" 'reason=drawn-with-bind-matrices'
  # G-2 rowsHash: a real hash must be confirmed by the last rowscheck for that
  # entity (trace==gpu==rowsHash, match=1). The flipped-hash case is the
  # mutation that must go red -- that is the whole point of the assertion.
  { up 100 3 idle skin 1 1 0.95 0.97 22 0 1 - aaaa; rcheck 3 aaaa aaaa 1; } >"$dir/rowsgood"
  upright_check "$dir/rowsgood" >/dev/null; expect upright-rowscheck-good 0 $?
  { up 100 3 idle skin 1 1 0.95 0.97 22 0 1 - aaaa; } >"$dir/rowsmissing"
  upright_check "$dir/rowsmissing" >"$dir/rowsmissing.out"; expect upright-rowscheck-missing 1 $?
  expect_reason upright-rowscheck-missing-reason "$dir/rowsmissing.out" 'reason=rowscheck-missing'
  { up 100 3 idle skin 1 1 0.95 0.97 22 0 1 - bbbb; rcheck 3 aaaa aaaa 1; } >"$dir/rowsflip"
  upright_check "$dir/rowsflip" >"$dir/rowsflip.out"; expect upright-rowscheck-flip 1 $?
  expect_reason upright-rowscheck-flip-reason "$dir/rowsflip.out" 'reason=rowscheck-mismatch'
  { up 100 3 idle skin 1 1 0.95 0.97 22 0 1 - aaaa; rcheck 3 aaaa cccc 0; } >"$dir/rowsgpu"
  # The product hashes every drawn frame; a later rowscheck must win over an earlier one.
  { up 100 3 idle skin 1 1 0.95 0.97 22 0 1 - aaaa; rcheck 3 bbbb bbbb 1; rcheck 3 aaaa aaaa 1; } >"$dir/rowslast"
  upright_check "$dir/rowslast" >/dev/null; expect upright-rowscheck-last-wins 0 $?
  upright_check "$dir/rowsgpu" >"$dir/rowsgpu.out"; expect upright-rowscheck-gpu-mismatch 1 $?
  dedup_trace "$dir/rowsgood" "$dir/rowsgood.dedup"
  upright_check "$dir/rowsgood.dedup" >/dev/null; expect upright-rowscheck-dedup-keeps 0 $?
  { up 100 3 moving skin 1 1 0.95 0.97 22 0 1 - -; } >"$dir/rowsdash"
  upright_check "$dir/rowsdash" >/dev/null; expect upright-rowscheck-dash-skipped 0 $?
  rm -rf "$dir"
  if [ "$failures" -eq 0 ]; then say "POSE-INVARIANT-SELFTEST=PASS"; return 0; fi
  say "POSE-INVARIANT-SELFTEST=FAIL broken=$failures"; return 1
}

# ---------------------------------------------------------------- capture lock
LOCK_HELD=0
take_lock() {
  mkdir -p "$(dirname "$CAPTURE_LOCK")" 2>/dev/null || true
  local waited=0
  until mkdir "$CAPTURE_LOCK" 2>/dev/null; do
    if [ "$waited" -ge "$LOCK_TIMEOUT" ]; then
      die "capture lock busy for ${LOCK_TIMEOUT}s: $CAPTURE_LOCK (owner: $(cat "$CAPTURE_LOCK/owner" 2>/dev/null || echo unknown)); not breaking it"
    fi
    sleep 5; waited=$((waited + 5))
  done
  LOCK_HELD=1
  printf '%s pid=%s host=%s at=%s\n' "$(basename "$PWD")" "$$" "${COMPUTERNAME:-?}" "$(date '+%F %T')" >"$CAPTURE_LOCK/owner"
}
drop_lock() { if [ "$LOCK_HELD" -eq 1 ]; then rm -rf "$CAPTURE_LOCK"; LOCK_HELD=0; fi; }
trap drop_lock EXIT INT TERM

capture() {  # name tick [extra player args...]
  local name=$1 tick=$2; shift 2
  local trace="$OUT/$name.trace" frame="$OUT/$name.bmp"
  rm -f "$trace" "$frame"
  take_lock
  TF2_NATIVE_TRACE="$trace" TF2_NATIVE_POSECHECK=1 "$EXE" --tf-root "$TF_ROOT" --demo "$DEMO" \
    --settings-file "$ISO_SETTINGS" --ui-settings-file "$ISO_UI" \
    --capture-tick "$tick" --capture-frame "$frame" --player-animation on $EXTRA "$@" >"$OUT/$name.stdout" 2>&1
  local rc=$?
  drop_lock
  say "POSE-CAPTURE name=$name tick=$tick rc=$rc trace=$trace"
  [ "$rc" -eq 0 ] || return 1
  [ -s "$trace" ] || { say "POSE-CAPTURE name=$name trace-empty"; return 1; }
  return 0
}

# ---------------------------------------------------------------- run
run_gate() {
  EXE=""; TF_ROOT=""; DEMO=""; TICK=""; MOTION_TICKS=""; PROBE=""; MODELS=""; STRICT_PRODUCT=0
  OUT="evidence/pose-invariants"; EXTRA=""
  while [ $# -gt 0 ]; do
    case "$1" in
      --exe) EXE=$2; shift 2 ;;
      --tf-root) TF_ROOT=$2; shift 2 ;;
      --demo) DEMO=$2; shift 2 ;;
      --tick) TICK=$2; shift 2 ;;
      --motion-ticks) MOTION_TICKS=$2; shift 2 ;;
      --probe) PROBE=$2; shift 2 ;;
      --models) MODELS=$2; shift 2 ;;
      --strict-product) STRICT_PRODUCT=1; shift ;;
      --out) OUT=$2; shift 2 ;;
      --extra) EXTRA=$2; shift 2 ;;
      *) die "unknown run argument: $1" ;;
    esac
  done
  [ -n "$EXE" ] && [ -n "$TF_ROOT" ] && [ -n "$DEMO" ] && [ -n "$TICK" ] || die "run needs --exe --tf-root --demo --tick"
  [ -x "$EXE" ] || [ -f "$EXE" ] || die "exe not found: $EXE"
  mkdir -p "$OUT" || die "cannot create $OUT"
  # --- isolated settings (D-22) --------------------------------------------
  # Every capture below launches the product, which persists settings.ini and
  # ui.ini under %LOCALAPPDATA%/TF2 Demo Player on exit. Both flags name a
  # throwaway directory seeded with the tracked gate fixture, so this gate
  # neither reads nor edits the operator's profile (and two runs start from the
  # same input). An empty settings file is NOT the defaults (verify-iso.sh:
  # preset falls back to 0 = Performance). cygpath -m because the paths are
  # handed to the product as argv (D-61).
  ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-iso.XXXXXX") || die "cannot create isolated settings directory"
  . "$(dirname "$0")/verify-iso.sh"
  iso_chain_exit "$ISO_DIR"
  iso_seed_gate_settings "$ISO_DIR" || die "cannot seed the isolated gate settings"
  : > "$ISO_DIR/ui.ini" || die "cannot create the isolated ui settings"
  ISO_SETTINGS=$(cygpath -m "$ISO_DIR/settings.ini")
  ISO_UI=$(cygpath -m "$ISO_DIR/ui.ini")
  [ -n "$MOTION_TICKS" ] || MOTION_TICKS="$TICK,$((TICK + 8)),$((TICK + 16)),$((TICK + 24))"
  local verdict=PASS

  # 0. the parsers themselves
  selftest >"$OUT/selftest.txt" || { say "POSE-STAGE selftest=FAIL (see $OUT/selftest.txt)"; verdict=FAIL; }

  # 1. reference semantics (no capture, no lock)
  if [ -n "$PROBE" ]; then
    [ -n "$MODELS" ] || die "--probe needs --models"
    # Exit codes (root_diagnosis.h): 0 all pass, 1 reference broken (or product
    # mismatch under --require-product), 3 reference sound + product mismatch.
    # The verdict is read from the printed lines as well, so a stale binary that
    # still exits 0 on a product mismatch cannot pass this stage either.
    local strict=""; [ "$STRICT_PRODUCT" -eq 1 ] && strict="--require-product"
    # The selftest is ALWAYS run with --require-product. v3 makes a product
    # mismatch rc=3 even without the flag, but a gate that accepts "not 1" as
    # green would have passed the v2 probe, whose mismatch was rc=0 with a
    # PRODUCT-FIXTURE=FAIL line (silent false green). Pin the strict form so the
    # exit code and the printed tokens mean the same thing, and also read the
    # printed lines so a stale binary cannot slip through.
    "$PROBE" --root-diagnose-selftest --require-product >"$OUT/rootdiag-selftest.txt" 2>&1
    local src=$?
    grep -q '^ROOTDIAG-SELFTEST=PASS' "$OUT/rootdiag-selftest.txt" || { say "POSE-STAGE rootdiag-selftest=FAIL rc=$src"; verdict=FAIL; }
    if ! grep -q '^PRODUCT-FIXTURE=PASS' "$OUT/rootdiag-selftest.txt"; then
      say "POSE-STAGE product-fixture=FAIL rc=$src (the probe's own product fixture is not green)"
      grep -E '^(PRODUCT-FIXTURE|PRODUCT-FIXTURE-ONE|PRODUCT-MISMATCH)' "$OUT/rootdiag-selftest.txt" | head -n 6
      verdict=FAIL
    fi
    "$PROBE" --root-diagnose --quiet --up z --tf-root "$TF_ROOT" --model "$MODELS" $strict >"$OUT/rootdiag.txt" 2>&1
    local prc=$?
    grep -E '^(ROOTDIAG-HULL|ROOTDIAG-SUMMARY|ROOTDIAG-HINT|ROOT-DIAG=|PRODUCT-MATCH=)' "$OUT/rootdiag.txt"
    if ! grep -q '^ROOT-DIAG=PASS' "$OUT/rootdiag.txt"; then
      say "POSE-STAGE rootdiag=FAIL rc=$prc (reference reading not sound)"; verdict=FAIL
    elif [ "$STRICT_PRODUCT" -eq 1 ] && ! grep -q '^PRODUCT-MATCH=PASS' "$OUT/rootdiag.txt"; then
      say "POSE-STAGE product-match=FAIL rc=$prc"; verdict=FAIL
    elif ! grep -q '^PRODUCT-MATCH=PASS' "$OUT/rootdiag.txt"; then
      say "POSE-STAGE product-match=REPORTED rc=$prc (not gated without --strict-product)"
    fi
  fi

  # 2. the animated frame must be upright (world +Z, world bind height)
  #    No --tick filter: that filter is a playback tick and the line carries the
  #    scene tick, so it would drop every reading and turn the stage into a
  #    false NO-DATA. Last reading per entity = the captured frame.
  if capture animated "$TICK"; then
    if dedup_trace "$OUT/animated.trace" "$OUT/animated.dedup"; then
      upright_check "$OUT/animated.dedup" | tee "$OUT/upright.txt"
      local urc=${PIPESTATUS[0]}
      if [ "$urc" -eq 3 ]; then
        say "POSE-INVARIANTS-NO-DATA (no anim: upright reading reached the trace for this capture)"; verdict=FAIL
      elif [ "$urc" -ne 0 ]; then
        say "POSE-STAGE upright=FAIL"; verdict=FAIL
      fi
    else
      say "POSE-INVARIANTS-NO-DATA (the same tick+entity was read two different ways)"; verdict=FAIL
    fi
  else
    say "POSE-STAGE upright=FAIL (capture)"; verdict=FAIL
  fi

  # 3. negative control: bind matrices must NOT pass (proves drawn= is wired)
  if capture bindctl "$TICK" --entity-bind-pose-mutation; then
    dedup_trace "$OUT/bindctl.trace" "$OUT/bindctl.dedup" >/dev/null
    upright_check "$OUT/bindctl.dedup" >"$OUT/bindctl.txt"
    local brc=$?
    if [ "$brc" -eq 1 ] && grep -q 'reason=drawn-with-bind-matrices' "$OUT/bindctl.txt"; then
      say "POSE-STAGE negative-control=PASS (bind matrices rejected)"
    else
      say "POSE-STAGE negative-control=FAIL rc=$brc (the gate accepted a bind-pose draw)"; verdict=FAIL
    fi
  else
    say "POSE-STAGE negative-control=FAIL (capture)"; verdict=FAIL
  fi

  # 4. C3: moving legs actually move
  #    Raw traces, no dedup: every (entity, tick) is a sample. This uses N
  #    separate processes, so the animation clock restarts at each tick jump
  #    (risk A13); the clock-continuous alternative is one process with
  #    --capture-sequence <dir> <startTick> <count> (main.cpp:13559).
  local traces=() t
  IFS=',' read -r -a ticks <<<"$MOTION_TICKS"
  for t in "${ticks[@]}"; do
    if capture "motion-$t" "$t"; then traces+=("$OUT/motion-$t.trace"); else verdict=FAIL; fi
  done
  if [ "${#traces[@]}" -ge 2 ]; then
    motion_check "${traces[@]}" | tee "$OUT/motion.txt"
    local mrc=${PIPESTATUS[0]}
    if [ "$mrc" -eq 3 ]; then
      say "POSE-STAGE motion=FAIL (no moving player with >=2 samples; pick ticks where a player runs)"; verdict=FAIL
    elif [ "$mrc" -ne 0 ]; then
      say "POSE-STAGE motion=FAIL"; verdict=FAIL
    fi
  else
    say "POSE-STAGE motion=FAIL (fewer than two motion captures)"; verdict=FAIL
  fi

  say "POSE-INVARIANTS=$verdict out=$OUT"
  [ "$verdict" = PASS ]
}

case "${1:-}" in
  selftest) selftest ;;
  trace) shift; [ $# -ge 1 ] || die "trace <file> [--tick T] [--entity E]"
         f=$1; shift; tk=""; en=""
         while [ $# -gt 0 ]; do case "$1" in --tick) tk=$2; shift 2 ;; --entity) en=$2; shift 2 ;; *) die "unknown: $1" ;; esac; done
         [ -f "$f" ] || die "no such trace: $f"
         upright_check "$f" "$tk" "$en" ;;
  motion) shift; [ $# -ge 1 ] || die "motion <file>..."; motion_check "$@" ;;
  run) shift; run_gate "$@" ;;
  *) sed -n '2,40p' "$0"; exit 2 ;;
esac
