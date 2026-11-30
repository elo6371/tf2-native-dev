#!/usr/bin/env bash
# tools/l14-replay.sh
# L14（LT-1/l14 chase 验收）重放驱动 —— BUG-DOC-1 ④ 重建物。
#
# 背景：2026-11-30 清理时误删 .scratch/a1d 下 61 个未跟踪的 l14 运行材料
#       （L14-COMMAND-PACKAGE.v3.md / l14-run.v3.sh / l14-a/ 等），无 git 副本。
#       本脚本按 D:/TF2_Native_Delivery/handoff/2026-11-27/L14-NEXT.md 的约定，
#       把「怎么跑」固化成纳入跟踪的驱动层：
#         hostlock(owner) -> lockrun(owner) -> runner
#       本脚本只持锁与转发、并做 D-42 静态守卫检查；捕获与断言仍由 runner 负责。
#
# 硬规则：D-60 绝对路径；D-61 传给产品的路径先 cygpath -m；被调脚本一律 --unlocked；
#         零容差 fail-closed（守卫缺失时默认拒绝运行）。
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
HOSTLOCK="/d/TF2_Native_Worktrees/_shared/hostlock.sh"
# 2026-11-30 owner ruling: the chase fix now lives in source (no patch to apply),
# so the patch A/B harness is superseded by a tracked verifier that runs the
# built product directly with c_baseplayer constants (16/96/6/48).
DEFAULT_RUNNER="${REPO_ROOT}/tools/l14-chase-verify.sh"

RUNNER="${L14_RUNNER:-${DEFAULT_RUNNER}}"
OWNER="anim-root"
OUT_DIR=""
ALLOW_UNGUARDED=0
SELF_TEST=0

usage() {
  cat <<'EOF'
Usage: tools/l14-replay.sh [options]
  --runner <abs-sh>   l14 runner（默认 $L14_RUNNER 或 chase-fix/l14-run-v2-adapted.sh）
  --owner <name>      锁所有者（默认 anim-root）
  --out <abs-dir>     输出目录（默认 <repo>/evidence/l14/<UTC 时间戳>）
  --allow-unguarded   明示接受 runner 缺少 D-42 守卫（默认 fail-closed 拒绝运行）
  --self-test         只做静态自检，不启动 runner、不取锁
  -h, --help          显示本帮助

守卫（D-42，缺任一即拒绝运行）：
  1) runner 中必须出现 --window-size  （禁止漏窗口尺寸导致 1904x1041 类失真）
  2) runner 中必须出现 colors=         （空白帧必须被判 INVALID）
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --runner) RUNNER="$2"; shift 2 ;;
    --owner) OWNER="$2"; shift 2 ;;
    --out) OUT_DIR="$2"; shift 2 ;;
    --allow-unguarded) ALLOW_UNGUARDED=1; shift ;;
    --self-test) SELF_TEST=1; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "FAIL: unknown argument: $1" >&2; exit 2 ;;
  esac
done

check_static() {
  local rc=0
  if [[ ! -x "${SCRIPT_DIR}/lockrun.sh" ]]; then
    echo "FAIL: missing ${SCRIPT_DIR}/lockrun.sh" >&2; rc=1
  fi
  if [[ ! -f "${HOSTLOCK}" ]]; then
    echo "FAIL: missing ${HOSTLOCK}" >&2; rc=1
  fi
  [[ "${rc}" -eq 0 ]]
}

guard_report() {
  local g_window=0 g_colors=0
  if [[ -f "${RUNNER}" ]]; then
    grep -q -- '--window-size' "${RUNNER}" && g_window=1
    grep -q -- 'colors=' "${RUNNER}" && g_colors=1
  fi
  if [[ ${g_window} -eq 1 ]]; then w=ok; else w=MISSING; fi
  if [[ ${g_colors} -eq 1 ]]; then c=ok; else c=MISSING; fi
  printf 'D42 window-size=%s colors=%s\n' "$w" "$c"
  [[ ${g_window} -eq 1 && ${g_colors} -eq 1 ]]
}

if [[ "${SELF_TEST}" -eq 1 ]]; then
  check_static || { echo "SELF-TEST=FAIL reason=static" >&2; exit 1; }
  if [[ ! -f "${RUNNER}" ]]; then
    echo "SELF-TEST=PASS driver=${SCRIPT_DIR}/l14-replay.sh runner=MISSING(${RUNNER})"
    echo "NOTE: runner 缺失时 self-test 仍 PASS（只校验驱动自身）；实跑会被拒绝。" >&2
    exit 0
  fi
  if guard_report; then
    echo "SELF-TEST=PASS driver=${SCRIPT_DIR}/l14-replay.sh runner=${RUNNER} d42=ok"
  else
    echo "SELF-TEST=PASS driver=${SCRIPT_DIR}/l14-replay.sh runner=${RUNNER} d42=MISSING(overridable with --allow-unguarded)"
  fi
  exit 0
fi

check_static || exit 2

if [[ ! -f "${RUNNER}" ]]; then
  echo "FAIL: runner not found: ${RUNNER}" >&2
  exit 3
fi

if ! guard_report; then
  if [[ "${ALLOW_UNGUARDED}" -ne 1 ]]; then
    echo "FAIL [D-42]: runner lacks required guards; refusing to run (fail-closed)." >&2
    echo "      override only with an explicit justification: --allow-unguarded" >&2
    exit 4
  fi
  echo "WARN [D-42]: guards waived by --allow-unguarded; captures are NOT trustworthy." >&2
fi

if [[ -z "${OUT_DIR}" ]]; then
  OUT_DIR="${REPO_ROOT}/evidence/l14/$(date -u +%Y%m%dT%H%M%SZ)"
fi
mkdir -p "${OUT_DIR}"
LOG="${OUT_DIR}/l14-replay.log"

say() { printf '%s\n' "$*" | tee -a "${LOG}"; }

say "== L14 replay $(date -u +%Y-%m-%dT%H:%M:%SZ) =="
say "repo=${REPO_ROOT} head=$(git -C "${REPO_ROOT}" rev-parse --short HEAD 2>/dev/null || echo unknown)"
say "owner=${OWNER} runner=${RUNNER} out=${OUT_DIR}"

set +e
bash "${HOSTLOCK}" run "${OWNER}" \
  bash "${SCRIPT_DIR}/lockrun.sh" "${OWNER}" -- bash "${RUNNER}" 2>&1 | tee -a "${LOG}"
rc=${PIPESTATUS[0]}
set -e

say "L14-REPLAY-EXIT rc=${rc} log=${LOG}"
grep -E '^(L14=|L14-OFFLINE=|base_exe=|patched_exe=)' "${LOG}" 2>/dev/null | tail -6 | tee -a "${LOG}" || true
exit "${rc}"
