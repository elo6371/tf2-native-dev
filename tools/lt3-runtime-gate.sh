#!/usr/bin/env bash
# lt3-runtime-gate.sh -- the four LT-3 runtime supports, as one gate.
#
# WHY A STRUCTURAL GATE AS WELL AS A CAPTURE
#   LT-3-ACCEPTANCE.md lists four supports that each fail silently in a
#   different way: a flag that parses but never reaches persistent.render, a
#   z-channel nobody writes, a LUT nobody uploads, a t13 nobody binds. Three of
#   the four are invisible to a C++ build (/WX sees none of them) and one is
#   invisible to a capture (a LUT bound at t12 still produces a picture). So
#   this gate reads the source for the four contracts AND runs the OFF/ON
#   capture that proves the arm reaches the pixels.
#
# WHERE
#   Structural items read this tree's source; the runtime item shells out to
#   tools/lt3-warp-capture.sh, which owns the argv, the tick and the two-state
#   comparison. Nothing here writes to the source tree.
#
# Usage: bash tools/lt3-runtime-gate.sh [--structural-only]
# Exit: 0 all structural contracts hold (and, without --structural-only, the
#          runtime capture passed)
#       1 a contract is broken or the capture failed
set -uo pipefail
cd "$(dirname "$0")/.." || { echo "FATAL: not inside the repository" >&2; exit 2; }

SHADERS=native/src/native_renderer_shaders.cpp
FRAME=native/src/native_renderer_frame.cpp
VIEWMODEL=native/src/native_renderer_viewmodel.cpp
MAIN=native/src/main.cpp
CLI=native/src/main_cli.h

fail=0
bad() { echo "FAIL $1"; fail=1; }
ok() { echo "ok   $1"; }

count_of() { # count_of <file> <fixed string>
  grep -F -c "$2" "$1" 2>/dev/null || true
}

# S1 -- the LUT is declared in all three pixel shader units, at t13.
n=$(count_of "$SHADERS" "Texture2D lightWarpLut : register(t13);")
if [ "${n:-0}" -eq 3 ]; then ok "S1 t13 declaration x$n"; else bad "S1 t13 declarations=$n (want 3): the LUT must be declared in world, model and viewmodel PS"; fi

# S2 -- and nowhere else. A second register would sample something that is not
# the LUT while every other line still looked right.
n=$(grep -c "lightWarpLut : register(t1[0-24-9]\|lightWarpLut : register(t[02-9]\|lightWarpLut : register(t1[1-24-9])" "$SHADERS" 2>/dev/null || true)
if [ "${n:-0}" -eq 0 ]; then ok "S2 no lightWarpLut outside t13"; else bad "S2 lightWarpLut declared at a non-t13 register ($n sites)"; fi

# S3 -- six sample sites, each guarded by lightingParams.z. Three are the ones
# inside modelLightingRgb (one per PS unit) and three are the INDEPENDENT warp
# arms: the model-lighting arm is off in a default frame, so a sample that only
# lives inside modelLightingRgb never runs and ON would be a no-op.
n=$(grep -F -c "lightWarpLut.Sample(" "$SHADERS" 2>/dev/null || true)
if [ "${n:-0}" -eq 6 ]; then ok "S3 warp sample x$n"; else bad "S3 warp sample sites=$n (want 6: 3 in modelLightingRgb + 3 independent arms)"; fi
n=$(grep -F -c "lightingParams.z > 0.5" "$SHADERS" 2>/dev/null || true)
if [ "${n:-0}" -ge 6 ]; then ok "S4 z guard x$n"; else bad "S4 lightingParams.z guards=$n (want >=6)"; fi

# S5 -- the CPU writes z. Without this the three branches above never fire and
# the only evidence is a constant zero nobody reads.
# The assignment is wrapped over two source lines (arm, trace, warp, reserved),
# so the window is three lines, not one: a one-line grep misses the writer and
# reports the very defect this check exists to find.
if grep -F -A3 "constants.lightingParams = DirectX::XMFLOAT4(" "$FRAME" | grep -q "modelLightwarpEffective()"; then
  ok "S5 lightingParams.z writer"
else
  bad "S5 lightingParams.z has no writer in buildModelLightingConstants()"
fi

# S6 -- the LUT is uploaded (a texture the product never creates cannot be bound).
if grep -q "Renderer::uploadModelLightwarpLut" "$VIEWMODEL"; then ok "S6 uploadModelLightwarpLut exists"; else bad "S6 no uploadModelLightwarpLut in $VIEWMODEL"; fi
if grep -q "uploadModelLightwarpLut(" "$MAIN"; then ok "S7 main.cpp calls the upload"; else bad "S7 main.cpp never uploads the LUT"; fi

# S8 -- and bound at t13 in all three passes that draw models: world, the
# standalone model pass, and the viewmodel pass.
n=$(grep -c "PSSetShaderResources(13, 1," "$FRAME" "$VIEWMODEL" 2>/dev/null | awk -F: '{s+=$2} END {print s+0}')
if [ "${n:-0}" -eq 3 ]; then ok "S8 t13 SRV binds x$n"; else bad "S8 t13 SRV bindings=$n (want 3: world, model, viewmodel)"; fi

# S9 -- the flag reaches persistent.render.
if grep -q "L\"--model-lightwarp\"" "$CLI"; then ok "S9 flag table entry"; else bad "S9 no --model-lightwarp in the flag table"; fi
if grep -q "persistent.render.modelLightwarp = g_cliModelLightwarpRequested" "$MAIN"; then ok "S10 flag applied to persistent.render"; else bad "S10 --model-lightwarp never reaches persistent.render"; fi

# S11 -- the A-column capture line exists and reads arm back out of z.
if grep -q "capture: model-lightwarp arm=%d path=%s state=%s" "$FRAME"; then ok "S11 capture line"; else bad "S11 A-column capture line missing"; fi

# S12b -- the three independent arms: model PS (no material), viewmodel PS
# (no material) and viewmodel PS (material path, warp with the cube off). Each
# is a z guard OUTSIDE the lightingParams.x branch.
n=$(grep -F -c "if (lightingParams.z > 0.5)" "$SHADERS" 2>/dev/null || true)
m=$(grep -F -c "else if (lightingParams.z > 0.5)" "$SHADERS" 2>/dev/null || true)
if [ "${n:-0}" -ge 3 ] && [ "${m:-0}" -ge 1 ]; then
  ok "S12b independent warp arms (z-only guards=${n}, warp-with-cube-off=${m})"
else
  bad "S12b independent warp arm missing (z-only=${n:-0}, warp-with-cube-off=${m:-0})"
fi

# S13 -- the VMT key is actually read. Without it every material reports the
# default path, the arm stays 0 on every weapon, and the capture still looks
# plausible because "no lightwarp in this material" is a legal answer.
if grep -q 'material.lightwarpTexture = scalar(root, "\$lightwarptexture")' native/src/vmt_material.cpp; then
  ok "S13 \$lightwarptexture read from the VMT"
else
  bad "S13 the VMT's \$lightwarptexture is never read"
fi
if grep -q "std::string lightwarpTexture;" native/include/vmt_material.h; then
  ok "S14 lightwarpTexture field"
else
  bad "S14 VmtMaterial has no lightwarpTexture field"
fi

# S12 -- the VMT-state trace line exists (the $lightwarptexture capture trace).
if grep -q "gpu: viewmodel lightwarp switch=%s key=%s vtf=%s state=%s" "$MAIN"; then ok "S12 VMT-state trace"; else bad "S12 lightwarp VMT-state trace missing"; fi

# S15 -- the sampler each PS unit samples the LUT with must EXIST in that unit.
# This is the defect the first pass shipped: modelPixelSource had no sampler0 and
# viewModelPixelSource had only albedoSampler, so "lightWarpLut.Sample(sampler0,
# ...)" was an undefined identifier. HLSL compiles at runtime through D3DCompile,
# so a clean /WX C++ build (exe_count=63, warnings=0) says nothing about it --
# the shader would have failed at first draw and every pixel claim would be moot.
n=$(grep -F -c "SamplerState sampler0 : register(s0);" "$SHADERS" 2>/dev/null || true)
m=$(grep -F -c "lightWarpLut.Sample(albedoSampler" "$SHADERS" 2>/dev/null || true)
if [ "${n:-0}" -ge 4 ] && [ "${m:-0}" -ge 1 ]; then
  ok "S15 LUT samplers declared (sampler0 units=${n}, albedoSampler sites=${m})"
else
  bad "S15 a PS unit samples the LUT with an undeclared sampler (sampler0 units=${n:-0}, albedoSampler sites=${m:-0}; want >=4 and >=1)"
fi

if [ "${1:-}" = "--structural-only" ]; then
  if [ "$fail" -eq 0 ]; then echo "LT3-RUNTIME-GATE=STRUCTURAL-PASS"; exit 0; fi
  echo "LT3-RUNTIME-GATE=STRUCTURAL-FAIL"; exit 1
fi

# The runtime half: the whole two-state capture, including the two axes it must
# stay independent of (phong off + clean-matte) and the both-arms-on case. One
# definition of "the ON frame", in tools/lt3-warp-capture.sh.
if bash tools/lt3-warp-capture.sh "${LT3_SUFFIX:-gate}"; then
  ok "R1 OFF/ON capture"
else
  bad "R1 OFF/ON capture"
fi

if [ "$fail" -eq 0 ]; then echo "LT3-RUNTIME-GATE=PASS"; exit 0; fi
echo "LT3-RUNTIME-GATE=FAIL"
exit 1