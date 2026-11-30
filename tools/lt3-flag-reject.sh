#!/usr/bin/env bash
# lt3-flag-reject.sh -- LT-3: an illegal --model-lightwarp value must be refused
# (exit 13), not silently treated as off. Reads the process exit code, so it needs
# the product exe and therefore the verify-all lock.
set -uo pipefail
export TF2_NATIVE_WINDOW_SIZE="${TF2_NATIVE_WINDOW_SIZE:-1280x720}"
cd "$(dirname "$0")/.." || exit 2
EXE=native/build-nmake/tf2_demo_native.exe
TF="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
DEMO="E:/demo测试/cp_sultry_b8a/STV/f63a7a2040379d7d6a8414f76bbb81dc_matcha-20260703-1442-cp_sultry_b8a.dem"
OUT="${LT3_OUT:-.scratch/lt3-capture}"
mkdir -p "$OUT"
. "$(dirname "$0")/../verify-iso.sh"
ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-lt3rej.XXXXXX") || exit 2
iso_seed_gate_settings "$ISO_DIR" || exit 2
iso_chain_exit "$ISO_DIR"
abs_win_path() { case "$1" in /*|[A-Za-z]:*) cygpath -m "$1" ;; *) cygpath -m "$PWD/$1" ;; esac; }
fail=0
probe() { # probe <value> <expected-rc> <label>
  local value="$1" want="$2" label="$3"
  timeout 300 "$EXE" --tf-root "$TF" --demo "$DEMO" --audio-disabled --hidden-window \
    --settings-file "$(abs_win_path "$ISO_DIR/settings.ini")" \
    --ui-settings-file "$(abs_win_path "$ISO_DIR/ui.ini")" \
    --capture-tick 2000 --capture-frame "$(abs_win_path "$OUT/reject-$label.bmp")" \
    --model-lightwarp "$value" > "$OUT/reject-$label.log" 2>&1
  local rc=$?
  echo "  --model-lightwarp $value -> rc=$rc (want $want)"
  [ "$rc" -eq "$want" ] && echo "  ok $label" || { echo "  FAIL $label rc=$rc want=$want"; fail=1; }
}
probe yes 13 illegal
probe on 0 legal-on
probe off 0 legal-off
[ "$fail" -eq 0 ] && echo "LT3-FLAG-REJECT=PASS" || echo "LT3-FLAG-REJECT=FAIL"
exit "$fail"