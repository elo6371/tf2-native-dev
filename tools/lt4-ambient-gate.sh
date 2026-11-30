#!/usr/bin/env bash
# lt4-ambient-gate.sh -- LT-4 (ambient cube smoothing + dark lift) gate.
#
# --structural-only checks the wiring exists and points the right way, without
# an exe or a lock (fast; usable while editing). Without the flag it also runs
# tools/lt4-ambient-capture.sh, which needs the product exe and therefore the
# verify-all lock.
#
# The structural checks are deliberately narrow: each one names a line that, if
# it disappeared, would leave a trail of green readings behind a feature that
# does nothing. LT-3's column shipped exactly that (the LUT sample sat inside a
# branch that never ran; every structural check passed and OFF/ON frames were
# byte-identical), so S9/S10/S11 pin the shader arithmetic and R1 requires a
# real pixel difference -- structure alone is never a pass here.
#
# Usage: bash tools/lt4-ambient-gate.sh [--structural-only]
set -uo pipefail
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

CLI=native/src/main_cli.h
MAIN=native/src/main.cpp
HDR=native/include/native_renderer.h
FRAME=native/src/native_renderer_frame.cpp
ENTITY=native/src/native_renderer_entity.cpp
SHADERS=native/src/native_renderer_shaders.cpp
TABLE=native/include/leaf_ambient_table.h
CAPTURE=tools/lt4-ambient-capture.sh

fail=0
ok()   { echo "  ok $*"; }
bad()  { echo "  FAIL $*"; fail=1; }

# check <label> <file> <count> <pattern>  -- grep -c exact, count must match.
check() {
  local label="$1" file="$2" want="$3" pattern="$4" got
  [ -f "$file" ] || { bad "$label ($file missing)"; return; }
  got=$(grep -cE -- "$pattern" "$file" 2>/dev/null)
  [ "${got:-0}" -eq "$want" ] && ok "$label ($got)" || bad "$label got=${got:-0} want=$want  pattern: $pattern"
}

# has <label> <file> <pattern> -- at least one line matches.
has() {
  local label="$1" file="$2" pattern="$3"
  [ -f "$file" ] || { bad "$label ($file missing)"; return; }
  grep -qE -- "$pattern" "$file" && ok "$label" || bad "$label  pattern: $pattern"
}

# absent <label> <file> <pattern>
absent() {
  local label="$1" file="$2" pattern="$3"
  grep -qE -- "$pattern" "$file" 2>/dev/null && bad "$label (found: $pattern)" || ok "$label"
}

# window <label> <file> <anchor-pattern> <lines-after> <pattern-in-window>
window() {
  local label="$1" file="$2" anchor="$3" n="$4" want="$5"
  if grep -A"$n" -E -- "$anchor" "$file" 2>/dev/null | grep -qE -- "$want"; then
    ok "$label"
  else
    bad "$label (no '$want' within $n lines after '$anchor')"
  fi
}

echo "== LT-4 ambient gate (structural)"

echo "-- S1 both switches exist in the flag table"
check "S1a --ambient-smooth registered" "$CLI" 1 'L"--ambient-smooth"'
check "S1b --ambient-boost registered"  "$CLI" 1 'L"--ambient-boost"'

echo "-- S2 handler signatures"
check "S2a --ambient-smooth uses the unnamed-env signature" "$CLI" 1 'L"--ambient-smooth".*\[\]\(CliParseEnv&, LPWSTR\* arguments, int argumentCount, int& i\)'
check "S2a2 --ambient-boost uses the unnamed-env signature" "$CLI" 1 'L"--ambient-boost".*\[\]\(CliParseEnv&, LPWSTR\* arguments, int argumentCount, int& i\)'
absent "S2b no ambient flag names its env parameter" "$CLI" 'ambient-(smooth|boost).*CliParseEnv& \w+'
absent "S2c a bad value returns false (would be reported as an unknown flag)" "$CLI" 'return value =='

echo "-- S3..S5 the switches reach persistent.render and an illegal value exits 13"
has "S3a ambientSmooth is assigned in main.cpp" "$MAIN" 'persistent\.render\.ambientSmooth = g_cliAmbientSmoothRequested'
has "S3b ambientBoost is assigned in main.cpp"  "$MAIN" 'persistent\.render\.ambientBoost = g_cliAmbientBoostRequested'
has "S3c the assignments are guarded by their Given flags" "$MAIN" 'if \(g_cliAmbientSmoothGiven\)'
has "S3d boost guarded too" "$MAIN" 'if \(g_cliAmbientBoostGiven\)'
has "S4a reject counter is consulted" "$MAIN" 'g_cliAmbientRejected > 0'
# the branch carries a three-line comment, so the window is 8 lines, not 4
window "S4b that branch returns 13" "$MAIN" 'g_cliAmbientRejected > 0' 8 'return 13;'

echo "-- S5 w is written, from the conjunction of the two switches"
window "S5a lightingParams.w reads ambientCubeArmEffective()" "$FRAME" \
  'constants\.lightingParams = DirectX::XMFLOAT4\(' 3 'ambientCubeArmEffective\(\)'
window "S5b ambientCubeArmEffective is smooth && boost && leaf axis" "$HDR" \
  'bool ambientCubeArmEffective\(\) const \{' 2 'return settings_\.ambientSmooth && settings_\.ambientBoost && leafAmbientEffective\(\);'
has "S5b2 the leaf axis term is that predicate, not a copy of the switches" "$HDR" \
  'return settings_\.modelLighting == RenderSettings::ModelLightingMode::Leaf;'
check "S5c exactly one writer of lightingParams" "$FRAME" 1 'constants\.lightingParams = DirectX::XMFLOAT4\('

echo "-- S6 LT-3's z component is untouched"
window "S6a z is still modelLightwarpEffective()" "$FRAME" \
  'constants\.lightingParams = DirectX::XMFLOAT4\(' 3 'modelLightwarpEffective\(\) \? 1\.0f : 0\.0f'
check "S6b z's writer still exists exactly once in the constants builder" "$FRAME" 1 'modelLightwarpEffective\(\) \?'

echo "-- S7 the shader branch is gated on w and on w only"
check "S7a one w guard" "$SHADERS" 1 'if \(lightingParams\.w > 0\.5\)'
has "S7b the guard wraps the smoothing loop" "$SHADERS" 'for \(int smoothFace = 0; smoothFace < 6; \+\+smoothFace\)'

echo "-- S8 the arithmetic is the one the CPU twin mirrors"
# The shader pins below are anchored with ^[[:space:]]* so a commented-out copy
# (the M2 mutation) cannot satisfy them: measured 2026-11-30, the unanchored
# pattern 'leafCube[smoothFace].rgb \*= 1.35;' matched inside "// ..." and the
# whole gate stayed green over a dead lift. Same reasoning for the C++ twins:
# ^[^/]* forbids a '//' earlier on the line.
has "S8a lerp toward the global cube at 0.25" "$SHADERS" \
  '^[[:space:]]*leafCube\[smoothFace\]\.rgb = lerp\(leafCube\[smoothFace\]\.rgb, ambientCube\[smoothFace\]\.rgb, 0\.25\);'
has "S8b CPU twin uses the same 0.25" "$FRAME" '^[^/]*\* 0\.25f;'
has "S8c the dark test threshold is 0.08" "$SHADERS" \
  '^[[:space:]]*if \(max\(faceRgb\.r, max\(faceRgb\.g, faceRgb\.b\)\) < 0\.08\)'
has "S8d CPU twin uses the same 0.08" "$FRAME" '^[^/]*brightest < 0\.08f'
has "S8e the lift multiplier is 1.35" "$SHADERS" \
  '^[[:space:]]*leafCube\[smoothFace\]\.rgb \*= 1\.35;'
absent "S8f no commented-out copy of the lift formula" "$SHADERS" '//[[:space:]]*leafCube\[smoothFace\]'
absent "S8g no commented-out copy of the lerp formula" "$SHADERS" '//[[:space:]]*if \(lightingParams\.w'

echo "-- S9 the A-column capture line"
has "S9a format string" "$FRAME" 'capture: ambient-cube smooth=%d boost=%d samples=%zu darkened=%zu'
has "S9b smooth prints the requested switch" "$FRAME" 'settings_\.ambientSmooth \? 1 : 0'
has "S9c samples/darkened come from ambientSmoothStats()" "$FRAME" \
  'const AmbientSmoothStats ambient = ambientSmoothStats\(lighting\);'
has "S9d arm is read back out of the uploaded w" "$FRAME" 'ambient\.darkened, lighting\.lightingParams\.w > 0\.5f \? 1 : 0'
# S9e: the line has to sit inside the two guards that make a capture-only
# print safe -- modelLightingConstants_ (the cbuffer exists) and
# !capturePath_.empty() (a normal run's stdout stays byte-identical). grep -n
# gives the line, then the 80 lines above it are searched for both.
amb_line=$(grep -n 'capture: ambient-cube smooth=' "$FRAME" | head -1 | cut -d: -f1)
if [ -z "${amb_line:-}" ]; then
  bad "S9e line not found"
else
  amb_start=$((amb_line - 80)); [ "$amb_start" -lt 1 ] && amb_start=1
  amb_window=$(sed -n "${amb_start},$((amb_line - 1))p" "$FRAME")
  if printf '%s' "$amb_window" | grep -q 'if (!capturePath_.empty())' &&
     printf '%s' "$amb_window" | grep -q 'if (modelLightingConstants_)'; then
    ok "S9e inside the capturePath + modelLightingConstants guards (line $amb_line)"
  else
    bad "S9e not inside both capture guards (line $amb_line)"
  fi
fi
has "S9f stats are computed, not printed from the switches" "$FRAME" \
  'stats\.samples = ambientSmoothCubes_\.size\(\);'

echo "-- S10 the readings are about the frame's own data"
has "S10a the arm stores the rows it uploaded" "$ENTITY" 'ambientSmoothCubes_ = distinct;'
has "S10b a new upload clears the stale rows" "$ENTITY" 'ambientSmoothCubes_\.clear\(\);'
window "S10c the store happens only while armed" "$ENTITY" 'if \(ambientCubeArmEffective\(\)\) \{' 3 'ambientSmoothCubes_ = distinct;'
has "S10d OFF yields 0/0 without touching the data" "$FRAME" 'if \(!ambientCubeArmEffective\(\)\) return stats;'

echo "-- S11 the 96-byte stride is untouched"
has "S11a the leaf face struct is still 6x float4" "$TABLE" 'std::array<std::array<float, 4>, kLeafAmbientFaces> rgb\{\};'
has "S11b the static_assert is the 96-byte one" "$ENTITY" 'static_assert\(sizeof\(LeafAmbientCubeFace\) == kCubeBytes'
window "S11c kCubeBytes is faces*float*4" "$ENTITY" 'constexpr std::size_t kCubeBytes =' 2 'kLeafAmbientFaces\) \* sizeof\(float\) \* 4;'

echo "-- S12 the shader writes rgb only, never the padding lane"
absent "S12a no writes to a .w of a leaf face" "$SHADERS" 'leafCube\[smoothFace\]\.[xyzw]*w\s*='
absent "S12b no writes to the fourth lane" "$SHADERS" 'leafCube\[smoothFace\]\.rgb\[3\]'

echo "-- S13 the flags default off"
has "S13a RenderSettings defaults smooth to false" "$HDR" 'bool ambientSmooth = false;'
has "S13b boost too" "$HDR" 'bool ambientBoost = false;'

echo "-- S14 no second path into the shader"
check "S14a the ambient switches never appear in the shader source" "$SHADERS" 0 'ambientSmooth|ambientBoost'

if [ "${1:-}" = "--structural-only" ]; then
  if [ "$fail" -eq 0 ]; then echo "LT4-AMBIENT-GATE=STRUCTURAL-PASS"; exit 0; fi
  echo "LT4-AMBIENT-GATE=STRUCTURAL-FAIL"
  exit 1
fi

echo "== LT-4 ambient gate (runtime)"
if [ -f "$CAPTURE" ]; then
  bash "$CAPTURE" "${LT4_SUFFIX:-gate}" || fail=1
else
  bad "runtime driver missing: $CAPTURE"
fi

if [ "$fail" -eq 0 ]; then echo "LT4-AMBIENT-GATE=PASS"; exit 0; fi
echo "LT4-AMBIENT-GATE=FAIL"
exit 1
