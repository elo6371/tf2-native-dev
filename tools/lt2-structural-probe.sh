#!/usr/bin/env bash
# lt2-structural-probe.sh -- the post-select upload gate (mutation M4) and the
# rest of the structural anchors, reported as file:line.
#
# WHY THIS EXISTS
#   M4 deletes the cbuffer upload that follows light selection. The capture line
#   still reads selected=4, because the counting happens before the upload, so a
#   reading-only gate cannot see the deletion. That is the whole point of the
#   mutation: the reading is not evidence of the pixel. This probe proves the
#   upload statement is still there and still sits AFTER the selection and its
#   capture line, and the pair capture proves ON differs from OFF on screen.
#
# Usage: bash tools/lt2-structural-probe.sh
# Exit: 0 every anchor present and ordered; 1 an anchor is missing/misordered.
set -uo pipefail
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

CLI=native/src/main_cli.h
RENDER_H=native/include/native_renderer.h
BSP_H=native/include/bsp_map.h
BSP_CPP=native/src/bsp_map.cpp
MAIN_CPP=native/src/main.cpp
FRAME=native/src/native_renderer_frame.cpp

fail=0
one() { # one <label> <file> <fixed-string>
  local n; n=$(grep -nF -- "$3" "$2" | head -1 | cut -d: -f1)
  if [ -n "${n:-}" ]; then printf '  OK   %-34s %s:%s\n' "$1" "$2" "$n"
  else printf '  MISS %-34s %s  <<< %s\n' "$1" "$2" "$3"; fail=1; fi
}
first_line() { grep -nF -- "$2" "$1" | head -1 | cut -d: -f1; }

# --- the switch itself: declared CLI-only, applied to RenderSettings --------
one "CLI flag declared"      "$CLI"       'L"--worldlights-bsp"'
one "CLI given flag"         "$CLI"       'g_cliWorldLightsBspGiven'
one "RenderSettings field"   "$RENDER_H"  'bool worldlightsBsp = false;'
one "flag applied"           "$MAIN_CPP" 'g_cliWorldLightsBspGiven) persistent.render.worldlightsBsp = g_cliWorldLightsBspRequested;'
one "arm selected in main"   "$MAIN_CPP" 'lights.bspWorldLights = persistent.render.worldlightsBsp;'

# --- the lump: M1 deletes this decode call (or the constant) ----------------
one "lump constant 15"       "$BSP_CPP"  'kLumpWorldLights = 15'
one "lump constant 54"       "$BSP_CPP"  'kLumpWorldLightsHdr = 54'
one "decode entry declared"  "$BSP_H"    'decodeWorldLights(const std::vector<std::uint8_t>& bytes'
one "lump decoded (M1)"      "$BSP_CPP"  'decodeLumpBytes(bytes, kLumpWorldLights, decoded)'
one "record stride 88"       "$BSP_CPP"  'kRecordSize = 88'
one "decode call in main"    "$MAIN_CPP" 'BspParser::decodeWorldLights(*mapPakfileBytes, worldLights)'

# --- the cull: M2 deletes this comparison ----------------------------------
one "min illumination const" "$FRAME"    'kBspWorldLightMin = 0.0002f'
one "cull comparison (M2)"   "$FRAME"    'if (!(peak * ratio >= kBspWorldLightMin))'

# --- the cap: M3 changes 4 to 8 --------------------------------------------
one "top-4 cap (M3)"         "$FRAME"    'kBspWorldLightCap = 4'

# --- the reading and the upload, in that order -----------------------------
one "capture line"           "$FRAME"    'capture: worldlights-bsp arm=%d parsed=%zu kept=%zu selected=%zu'
one "selection fills slots"  "$FRAME"    'constants.lightCountAndParams = XMFLOAT4(static_cast<float>(bestCount),'
one "cbuffer upload (M4)"    "$FRAME"    'context_->UpdateSubresource(worldConstants_.Get(), 0, nullptr, &constants, 0, 0);'

CAP_LINE=$(first_line "$FRAME" 'capture: worldlights-bsp arm=')
UPLOAD_LINE=$(first_line "$FRAME" 'context_->UpdateSubresource(worldConstants_.Get(), 0, nullptr, &constants, 0, 0);')
SELECT_LINE=$(grep -nF 'constants.lightCountAndParams = XMFLOAT4(static_cast<float>(bestCount),' "$FRAME" | head -1 | cut -d: -f1)
if [ -n "${CAP_LINE:-}" ] && [ -n "${UPLOAD_LINE:-}" ] && [ "${UPLOAD_LINE}" -gt "${CAP_LINE}" ]; then
  printf '  OK   %-34s upload %s:%s after capture %s:%s\n' "upload after capture" "$FRAME" "$UPLOAD_LINE" "$FRAME" "$CAP_LINE"
else
  printf '  MISS %-34s upload=%s capture=%s (upload must follow the reading)\n' "upload after capture" "${UPLOAD_LINE:-none}" "${CAP_LINE:-none}"; fail=1
fi
if [ -n "${SELECT_LINE:-}" ] && [ -n "${CAP_LINE:-}" ] && [ "${CAP_LINE}" -gt "${SELECT_LINE}" ]; then
  printf '  OK   %-34s capture %s:%s after selection %s:%s\n' "capture after selection" "$FRAME" "$CAP_LINE" "$FRAME" "$SELECT_LINE"
else
  printf '  MISS %-34s capture=%s selection=%s\n' "capture after selection" "${CAP_LINE:-none}" "${SELECT_LINE:-none}"; fail=1
fi

# --- mutual exclusion: one path per frame, never both ----------------------
one "bsp arm branch"         "$FRAME"    'if (worldLights_.bspWorldLights) {'
one "n21 arm branch"         "$FRAME"    '} else if (worldLights_.enabled && !worldLights_.lights.empty()) {'

# --- OFF must not read the lump: the trace names the path ------------------
one "off trace marker"       "$MAIN_CPP" 'off-no-lump-read'
one "trace line"             "$MAIN_CPP" 'worldlights-bsp: worldlightsBsp=%d arm=%d parsed=%zu selected=0 stage=load '

# --- the lump record struct is additive, not a reorder --------------------
one "BspWorldLight struct"   "$BSP_H"    'struct BspWorldLight'
one "record type field"      "$BSP_H"    'int type = 0;'
one "attenuation triple"     "$BSP_H"    'float constantAttn = 0.0f;'

if [ "$fail" -eq 0 ]; then echo "LT2-STRUCTURAL=PASS"; exit 0; fi
echo "LT2-STRUCTURAL=FAIL"
exit 1
