#!/usr/bin/env bash
# tools/frame-timing-probe.sh -- P0-1 cold/warm 5-stage + P1-1 multi-demo startup breakdown
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2

EXE="${TF2_PROBE_EXE:-$ROOT/native/build-nmake/tf2_demo_native.exe}"
TF_ROOT="${TF2_PROBE_TF_ROOT:-D:/SteamLibrary/steamapps/common/Team Fortress 2/tf}"
OUT_DIR="${TF2_PROBE_OUT_DIR:-$ROOT/.scratch/frame-timing-probe}"
MODE="coldwarm"

while [ $# -gt 0 ]; do
  case "$1" in
    --mode) MODE="$2"; shift 2 ;;
    --out) OUT_DIR="$2"; shift 2 ;;
    *) echo "unknown arg: $1" >&2; exit 2 ;;
  esac
done

PY=""
for candidate in \
  "C:/Users/Administrator/.workbuddy-ai/binaries/python/versions/3.13.12/python.exe" \
  "C:/Users/Administrator/AppData/Local/Programs/Python/Python310/python.exe" \
  python python3 py; do
  if [ -x "$candidate" ] || command -v "$candidate" >/dev/null 2>&1; then PY="$candidate"; break; fi
done
if [ -z "$PY" ]; then
  echo "FRAME-TIMING-PROBE=FAIL reason=python-missing" >&2
  exit 2
fi

mkdir -p "$OUT_DIR"

run_one() {
  local name="$1"
  local demo="$2"
  local run_mode="$3"
  local seek_flag="${4:-}"
  local prefix
  prefix="$(cygpath -am "$OUT_DIR/$name")"
  local exe_win demo_win
  exe_win="$(cygpath -am "$EXE")"
  demo_win="$(cygpath -am "$demo")"
  tools/lockrun.sh "frame-timing-$name" -- powershell -NoProfile -ExecutionPolicy Bypass -File \
    "$(cygpath -am "$ROOT/tools/frame_timing_run.ps1")" \
    -ExePath "$exe_win" -TfRoot "$TF_ROOT" -DemoPath "$demo_win" -OutPrefix "$prefix" -Mode "$run_mode" $seek_flag
}

if [ "$MODE" = "coldwarm" ] || [ "$MODE" = "all" ]; then
  STV_DEMO="${TF2_PROBE_STV_DEMO:-$ROOT/.scratch/entity-snapshot-opt/sunshine.dem}"
  [ -f "$STV_DEMO" ] || STV_DEMO="E:/demo测试/cp_sunshine/STV/SUNSHINE.dem"
  run_one "cold-1" "$STV_DEMO" "pacing" "-CheckSeek" || exit 1
  run_one "warm-2" "$STV_DEMO" "pacing" "-CheckSeek" || exit 1
  run_one "warm-3" "$STV_DEMO" "pacing" "-CheckSeek" || exit 1
  "$PY" tools/frame_timing_report.py "$OUT_DIR/cold-1.trace" "$OUT_DIR/warm-2.trace" "$OUT_DIR/warm-3.trace"
fi

if [ "$MODE" = "startup" ] || [ "$MODE" = "all" ]; then
  POV_SMALL="E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem"
  STV_MED="$ROOT/.scratch/entity-snapshot-opt/sunshine.dem"
  [ -f "$STV_MED" ] || STV_MED="E:/demo测试/cp_sunshine/STV/SUNSHINE.dem"
  STV_LARGE="D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem"
  run_one "startup-pov-small" "$POV_SMALL" "startup" || exit 1
  run_one "startup-stv-med" "$STV_MED" "startup" || exit 1
  run_one "startup-stv-large" "$STV_LARGE" "startup" || exit 1
  "$PY" tools/frame_timing_report.py \
    "$OUT_DIR/startup-pov-small.trace" \
    "$OUT_DIR/startup-stv-med.trace" \
    "$OUT_DIR/startup-stv-large.trace"
fi

echo "FRAME-TIMING-PROBE=PASS mode=$MODE out=$OUT_DIR"
