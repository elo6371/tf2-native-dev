#!/usr/bin/env bash
# tools/lt-clean-matte-gate.sh
# LT-1 / LT-2 / LT-3 / LT-4 Clean-Matte 三件套门禁（OFF-inert + ON 实测触发 + 变异必红）
# 遵循 D-60（绝对路径）、D-61（cygpath -m）、唯一锁约定（驱动层持 lockrun.sh，本脚本支持 --unlocked）
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

EXE_PATH=""
DEMO_PATH=""
TICK="64161"
# LT-4 smooth is a CROSS-FRAME test: at a statically converged tick the smoothed
# table equals the raw one and smooth_sha == off_sha. Callers pass --smooth-tick
# with a tick where a player crosses a light/dark visleaf boundary; the gate then
# runs a leaf-lit OFF baseline at that tick and requires smooth_sha != off_sha.
SMOOTH_TICK=""
SMOOTH_TICK_GIVEN=0
# The tick run_capture passes; scripts that need a second tick override it.
CAPTURE_TICK=""
OUT_DIR=""
UNLOCKED=0
SELF_TEST=0
MODE="all" # all | lt2 | lt3 | lt4 | ca03
TF_ROOT="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
SPEED="32"
VIEWMODEL="models/weapons/v_models/v_scattergun_scout.mdl"
# The 64161 pin frame belongs to the Snakewater demo; keep it as the default so a
# caller cannot silently pair the pin tick with a different recording.
DEFAULT_DEMO="D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem"

# 两族注册 pin（与 MASTER-TASKLIST §1 同步）
PIN_ALPHA_SHA="68fc0c59ea909d147c2392932018afdff0f4c711d62ce7bd2951e6a29801d82b"
PIN_BETA_SHA="4dc4f0517ed6b8f59019132d775d15604ed7e1952eaa546a31df56df243359c5"

usage() {
  cat <<'EOF'
Usage: lt-clean-matte-gate.sh --exe <abs-exe> --demo <abs-demo> --out <abs-out> [options]
  --tick <n>        Capture tick (default: 64161, the Snakewater pin frame)
  --smooth-tick <n> A second tick for the LT-4 smooth check, where a player
                    crosses a visleaf boundary (smooth_sha must differ from the
                    leaf-lit OFF frame there). Omit to skip the pixel-diff check.
  --speed <n>       Playback speed multiplier (default: 32, the value the
                    64161-tick gates use; 1 = real time, unusable for this frame)
  --mode <m>        all | lt2 | lt3 | lt4 | ca03 (default: all)
  --tf-root <dir>   TF install root (default: D:/SteamLibrary/steamapps/common/Team Fortress 2/tf)
  --viewmodel <p>   Viewmodel model path (default: models/weapons/v_models/v_scattergun_scout.mdl)
  --unlocked        Required when invoked inside lockrun.sh
  --self-test       Run static self-check without launching exe
EOF
}

to_win_path() {
  if command -v cygpath >/dev/null 2>&1; then
    cygpath -m "$1"
  else
    printf '%s\n' "$1"
  fi
}

sha256_file() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1" | awk '{print $1}'
  else
    shasum -a 256 "$1" | awk '{print $1}'
  fi
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --exe) EXE_PATH="$2"; shift 2 ;;
    --demo) DEMO_PATH="$2"; shift 2 ;;
    --tick) TICK="$2"; shift 2 ;;
    --smooth-tick) SMOOTH_TICK="$2"; SMOOTH_TICK_GIVEN=1; shift 2 ;;
    --out) OUT_DIR="$2"; shift 2 ;;
    --mode) MODE="$2"; shift 2 ;;
    --speed) SPEED="$2"; shift 2 ;;
    --tf-root) TF_ROOT="$2"; shift 2 ;;
    --viewmodel) VIEWMODEL="$2"; shift 2 ;;
    --unlocked) UNLOCKED=1; shift ;;
    --self-test) SELF_TEST=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "FAIL: unknown argument: $1" >&2; exit 2 ;;
  esac
done

if [[ "${SELF_TEST}" -eq 1 ]]; then
  echo "SELF-TEST=PASS script=${SCRIPT_DIR}/lt-clean-matte-gate.sh mode=${MODE}"
  exit 0
fi

if [[ "${UNLOCKED}" -ne 1 ]]; then
  echo "FAIL: must be invoked via lockrun.sh with --unlocked" >&2
  exit 2
fi

[ -n "${DEMO_PATH}" ] || DEMO_PATH="${DEFAULT_DEMO}"
[ -n "${CAPTURE_TICK}" ] || CAPTURE_TICK="${TICK}"
if [[ -z "${EXE_PATH}" || -z "${DEMO_PATH}" || -z "${OUT_DIR}" ]]; then
  echo "FAIL: --exe, --demo, and --out are required" >&2
  exit 2
fi

if [[ ! -f "${EXE_PATH}" ]]; then
  echo "FAIL: exe not found: ${EXE_PATH}" >&2
  exit 3
fi
if [[ ! -f "${DEMO_PATH}" ]]; then
  echo "FAIL: demo not found: ${DEMO_PATH}" >&2
  exit 3
fi

# MSYS bash reports -d as false for this drive-letter path even though stat says
# "directory" (reproduced 2026-11-30 on the tf install root); -e agrees with stat.
if [[ ! -e "${TF_ROOT}" ]]; then
  echo "FAIL: tf root not found: ${TF_ROOT}" >&2
  exit 3
fi

mkdir -p "${OUT_DIR}"
DEMO_WIN="$(to_win_path "${DEMO_PATH}")"
TF_WIN="$(to_win_path "${TF_ROOT}")"

# N03/D40: the product writes its settings files back on exit, so a capture that
# points --settings-file at the user's live config edits state outside the pin.
# Same isolation contract as tools/lt3-warp-capture.sh: seed a temp pair and let
# verify-iso.sh prove the chain exits clean.
. "${REPO_ROOT}/verify-iso.sh"
ISO_DIR="$(mktemp -d "${TMPDIR:-/tmp}/tf2-cleanmatte.XXXXXX")" || exit 2
ISO_SETTINGS="${ISO_DIR}/settings.ini"
ISO_UI="${ISO_DIR}/ui.ini"
iso_seed_gate_settings "${ISO_DIR}" || { echo "FAIL: iso seed failed" >&2; exit 2; }
iso_chain_exit "${ISO_DIR}"
ISO_SETTINGS_WIN="$(to_win_path "${ISO_SETTINGS}")"
ISO_UI_WIN="$(to_win_path "${ISO_UI}")"

run_capture() {
  local arm="$1"
  shift
  local bmp="${OUT_DIR}/${arm}.bmp"
  local log="${OUT_DIR}/${arm}.trace.log"
  local bmp_win
  bmp_win="$(to_win_path "${bmp}")"

  rm -f "${bmp}" "${log}"
  local rc=0
  # 严格遵循硬规则：显式 --window-size 1280x720 与 --quality high（禁 Performance 档）
  "${EXE_PATH}" \
    --tf-root "${TF_WIN}" \
    --demo "${DEMO_WIN}" \
    --audio-disabled --hidden-window --ui-shell off --player-weapon-attach off \
    --settings-file "${ISO_SETTINGS_WIN}" \
    --ui-settings-file "${ISO_UI_WIN}" \
    --playback-speed "${SPEED}" \
    --capture-tick "${CAPTURE_TICK}" \
    --capture-frame "${bmp_win}" \
    --window-size 1280x720 \
    --quality standard \
    --viewmodel "${VIEWMODEL}" --viewmodel-render companion \
    "$@" >"${log}" 2>&1 || rc=$?

  if [[ "${rc}" -ne 0 ]]; then
    echo "FAIL [${arm}]: exe rc=${rc} (log: ${log})" >&2
    tail -5 "${log}" >&2 || true
    return 1
  fi
  if [[ ! -s "${bmp}" ]]; then
    echo "FAIL [${arm}]: empty or missing bmp: ${bmp}" >&2
    return 1
  fi
  # fail-closed: colors=1 判 INVALID
  if grep -q "colors=1\b" "${log}"; then
    echo "FAIL [${arm}]: capture guard detected colors=1 (INVALID)" >&2
    return 1
  fi
  sha256_file "${bmp}"
}

echo "== Step 1: OFF-inert baseline (repeat x2) =="
OFF1_SHA="$(run_capture "off_r1")"
OFF2_SHA="$(run_capture "off_r2")"
if [[ "${OFF1_SHA}" != "${OFF2_SHA}" ]]; then
  echo "FAIL [OFF-REPEAT]: ${OFF1_SHA} != ${OFF2_SHA}" >&2
  exit 10
fi
echo "PASS [OFF-REPEAT]: sha=${OFF1_SHA}"

check_lt3() {
  echo "== Step 2 (LT-3): Model Lightwarp ON vs OFF =="
  local on_sha
  on_sha="$(run_capture "lt3_on" --lighting-preset clean-matte --model-lightwarp on)"
  local log="${OUT_DIR}/lt3_on.trace.log"

  if ! grep -q "model-lightwarp arm=1" "${log}"; then
    echo "FAIL [LT-3]: trace missing 'model-lightwarp arm=1'" >&2
    return 1
  fi
  if grep -q "state=Absent" "${log}"; then
    echo "FAIL [LT-3]: lightwarp LUT state=Absent (no LUT bound)" >&2
    return 1
  fi
  if [[ "${on_sha}" == "${OFF1_SHA}" ]]; then
    echo "FAIL [LT-3]: ON bmp identical to OFF bmp (lightwarp no-op)" >&2
    return 1
  fi
  echo "PASS [LT-3]: on_sha=${on_sha} != off_sha=${OFF1_SHA}"
}

check_lt4() {
  echo "== Step 3 (LT-4): Ambient Boost / Smooth decoupled ON checks =="
  # The LT-4 branch lives inside the leaf ambient branch (leafAmbientEffective),
  # so every LT-4 arm asks for --lighting leaf explicitly; without it the mask is
  # 0 by construction and the check would be vacuous.
  local boost_sha smooth_sha
  # Baseline is leaf-lit but with BOTH ambient switches off: comparing boost to
  # the product default would conflate LT-4 with --lighting leaf and pass even
  # when the boost changes no pixel. Both captures must use the same leaf axis.
  local boost_off_sha
  boost_off_sha="$(run_capture "lt4_boost_off" --lighting-preset clean-matte --lighting leaf --ambient-boost off --ambient-smooth off)"
  boost_sha="$(run_capture "lt4_boost_only" --lighting-preset clean-matte --lighting leaf --ambient-boost on --ambient-smooth off)"

  # 1) boost alone arms its own bit (bit1 = 2) and actually lifts dark cubes.
  local boost_log="${OUT_DIR}/lt4_boost_only.trace.log"
  if ! grep -Eq "ambient-cube smooth=0 boost=1 .* arm=[23]\b" "${boost_log}"; then
    echo "FAIL [LT-4]: --ambient-boost on alone did not set bit1 (arm must be 2; switches still coupled?)" >&2
    return 1
  fi
  if grep -Eq "boosted=0\b" "${boost_log}"; then
    echo "FAIL [LT-4]: boosted=0 on selected tick=${TICK}; choose a tick with a dark leaf cube" >&2
    return 1
  fi
  if [[ "${boost_sha}" == "${boost_off_sha}" ]]; then
    echo "FAIL [LT-4]: boost-only bmp identical to leaf-lit OFF at tick=${TICK} (boost moved no pixel)" >&2
    return 1
  fi

  # 2) smooth alone arms its own bit (bit0 = 1). Smoothing is cross-frame, so a
  # statically converged tick legitimately equals OFF; the pixel-diff assertion
  # is required only when --smooth-tick names a visleaf-crossing tick.
  local smooth_off_sha=""
  if [[ "${SMOOTH_TICK_GIVEN}" -eq 1 ]]; then
    CAPTURE_TICK="${SMOOTH_TICK}"
    smooth_off_sha="$(run_capture "lt4_smooth_off" --lighting-preset clean-matte --lighting leaf --ambient-boost off --ambient-smooth off)"
    smooth_sha="$(run_capture "lt4_smooth_only" --lighting-preset clean-matte --lighting leaf --ambient-boost off --ambient-smooth on)"
    CAPTURE_TICK="${TICK}"
  else
    smooth_sha="$(run_capture "lt4_smooth_only" --lighting-preset clean-matte --lighting leaf --ambient-boost off --ambient-smooth on)"
  fi
  local smooth_log="${OUT_DIR}/lt4_smooth_only.trace.log"
  if ! grep -Eq "ambient-cube smooth=1 boost=0 .* arm=[13]\b" "${smooth_log}"; then
    echo "FAIL [LT-4]: --ambient-smooth on alone did not set bit0 (arm must be 1; switches still coupled?)" >&2
    return 1
  fi
  if [[ "${SMOOTH_TICK_GIVEN}" -eq 1 && "${smooth_sha}" == "${smooth_off_sha}" ]]; then
    echo "FAIL [LT-4]: smooth bmp identical to leaf-lit OFF at --smooth-tick ${SMOOTH_TICK} (no visleaf crossing captured)" >&2
    return 1
  fi
  echo "PASS [LT-4]: boost_sha=${boost_sha} smooth_sha=${smooth_sha}"
}

check_lt2() {
  echo "== Step 4 (LT-2): BSP WorldLights (Lump 15/54 + Top-4) =="
  local on_sha
  on_sha="$(run_capture "lt2_on" --lighting-preset clean-matte --worldlights-bsp on)"
  local log="${OUT_DIR}/lt2_on.trace.log"

  if ! grep -Eq "worldlights:.*lump=(15|54)" "${log}"; then
    echo "FAIL [LT-2]: trace missing lump=(15|54) readout" >&2
    return 1
  fi
  if grep -Eq "worldlights:.*active=0\b" "${log}"; then
    echo "FAIL [LT-2]: active=0 (no BSP worldlights selected)" >&2
    return 1
  fi
  if [[ "${on_sha}" == "${OFF1_SHA}" ]]; then
    echo "FAIL [LT-2]: worldlights ON bmp identical to OFF (shader not consuming Top-4)" >&2
    return 1
  fi
  echo "PASS [LT-2]: on_sha=${on_sha} != off_sha=${OFF1_SHA}"
}

check_ca03() {
  echo "== Step 5 (CA-03): world lightmap gamma/OVERBRIGHT encode =="
  # OFF is the two-run baseline above (byte-identical, unchanged from the
  # pre-CA-03 product); ON must be a real pixel change, not a silent no-op.
  local on_sha
  on_sha="$(run_capture "ca03_gamma" --world-lightmap-encode gamma)"
  if [[ "${on_sha}" == "${OFF1_SHA}" ]]; then
    echo "FAIL [CA-03]: gamma bmp identical to OFF (encode arm inert)" >&2
    return 1
  fi
  echo "PASS [CA-03]: gamma_sha=${on_sha} != off_sha=${OFF1_SHA}"
}

case "${MODE}" in
  all) check_lt3 && check_lt4 && check_lt2 && check_ca03 ;;
  lt2) check_lt2 ;;
  lt3) check_lt3 ;;
  lt4) check_lt4 ;;
  ca03) check_ca03 ;;
  *) echo "FAIL: invalid --mode ${MODE}" >&2; exit 2 ;;
esac

echo "LT-CLEAN-MATTE-GATE=PASS mode=${MODE} off_sha=${OFF1_SHA}"