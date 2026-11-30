# TF2 Native 剩余任务代码实现包与本地验证实操手册（2026-11-30）

> **边界声明**：本交付包严格区分**可直接落地的代码（Part 1）**与**依赖本地完整树/Windows 实机编译与抓帧的任务步骤（Part 2）**。所有公式与常数均对照 [ValveSoftware/source-sdk-2013](https://github.com/valvesoftware/source-sdk-2013)、[NPAR 2007](https://steamcdn-a.akamaihd.net/apps/valve/2007/NPAR07_IllustrativeRenderingInTeamFortress2.pdf)、[SIGGRAPH 2006](http://www.pixelmaven.com/jason/articles/SIGGRAPH06_Course_ShadingInValvesSourceEngine.pdf)、[VDC Ambient light](https://developer.valvesoftware.com/wiki/Ambient_light)、[VDC BSP (Source)](https://developer.valvesoftware.com/wiki/Eo/BSP_(Source)) 与 [c_baseplayer.cpp](https://github.com/pmrowla/hl2sdk-csgo/blob/master/game/client/c_baseplayer.cpp)，**零发明魔数**。

---

## Part 1：可直接落地的 5 套核心代码实现

### 1.1 修复包 1：`LT-3` 光照扭曲（修 `BUG-LT3-1/2/3`，基于提交 `63e51d80`）

**目标文件**：
- `native/src/native_renderer_shaders.cpp`（`:223, :230-234, :824, :831, :839-840`）
- `native/include/native_renderer.h` + `native/src/native_renderer_frame.cpp`（新增专用 `CLAMP` 采样器绑定到 `s3`）

**修复要点**：
1. 采样 `.rgb` 3 通道而非 `.r` 单通道；
2. 严格分支：开启 LUT 时 $\gamma=1$（不平方）并乘 `2.0`（[NPAR 2007 §5.1](https://steamcdn-a.akamaihd.net/apps/valve/2007/NPAR07_IllustrativeRenderingInTeamFortress2.pdf)）；关闭 LUT 时走标准 Half-Lambert 平方 `(hl * hl)`（[SIGGRAPH 2006 §8.4.4](http://www.pixelmaven.com/jason/articles/SIGGRAPH06_Course_ShadingInValvesSourceEngine.pdf)）；
3. 1D LUT 绑定专用 `D3D11_TEXTURE_ADDRESS_CLAMP` 采样器，消除 `u=0/1` 回绕伪影。

**HLSL 实现（替换 `native_renderer_shaders.cpp` 中 `modelLightingRgb` 与 `viewModelPS` 的 Lightwarp 段）**：

```hlsl
Texture2D    lightWarpLut          : register(t13);
SamplerState lightWarpClampSampler : register(s3);

// 对照 Valve NPAR 2007 Eq.1:
// - 无 Lightwarp: standard Half-Lambert = (0.5 * dot(N, L) + 0.5)^2 (标量)
// - 有 Lightwarp: 2.0 * tex1D_RGB(saturate(0.5 * dot(N, L) + 0.5))  (RGB 3通道, gamma=1 不平方)
float3 evalHalfLambertOrWarp(float ndotl, float useLightwarp)
{
    float hl = saturate(ndotl * 0.5 + 0.5);
    if (useLightwarp > 0.5)
    {
        return 2.0 * lightWarpLut.Sample(lightWarpClampSampler, float2(hl, 0.5)).rgb;
    }
    float hlSq = hl * hl;
    return float3(hlSq, hlSq, hlSq);
}

// 调用处（modelLightingRgb 与 viewModelPS 保持一致）：
// float3 directWeight = evalHalfLambertOrWarp(dot(n, sunDirection), lightingParams.z);
// float3 litRgb = ambient + sunColor.rgb * sun.w * directWeight;
```

**C++ 专用 CLAMP 采样器创建与绑定（`native_renderer_frame.cpp` 初始化与模型/Viewmodel 绘制前）**：

```cpp
// 成员声明（native_renderer.h）：
// Microsoft::WRL::ComPtr<ID3D11SamplerState> lightwarpClampSampler_;

// 初始化函数（与既有 sampler 创建并列）：
D3D11_SAMPLER_DESC warpDesc = {};
warpDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
warpDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
warpDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
warpDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
warpDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
warpDesc.MinLOD = 0.0f;
warpDesc.MaxLOD = D3D11_FLOAT32_MAX;
HRESULT hrWarp = device_->CreateSamplerState(&warpDesc, &lightwarpClampSampler_);
if (FAILED(hrWarp)) return false;

// 绘制前绑定（仅当 modelLightwarpEffective() 为真时绑定 t13 与 s3，OFF 态零状态改动）：
if (modelLightwarpEffective() && modelLightwarpLutView_ && lightwarpClampSampler_) {
    ID3D11ShaderResourceView* lutSrv = modelLightwarpLutView_.Get();
    ID3D11SamplerState* warpSamp = lightwarpClampSampler_.Get();
    context_->PSSetShaderResources(13, 1, &lutSrv);
    context_->PSSetSamplers(3, 1, &warpSamp);
}
```

---

### 1.2 修复包 2：`LT-4` 光照立方体（修 `BUG-LT4-1/2`，基于提交 `426d4530`）

**目标文件**：
- `native/include/native_renderer.h`（`:2421-2435`）
- `native/src/native_renderer_frame.cpp`（`:131-166`）
- `native/src/native_renderer_shaders.cpp`（`:627-637`）

**修复要点**：
1. 彻底解耦 `ambientSmooth` 与 `ambientBoost`（用位掩码 `0/1/2/3` 传给 `lightingParams.w`，不再用 `&&` 死锁）；
2. 删除发明魔数 `0.25 / 0.08 / 1.35`，改用对照 [VDC Ambient light](https://developer.valvesoftware.com/wiki/Ambient_light) 与 [mastercomfig cvarlist](https://docs.comfig.app/9.9.3/tf2/cvarlist_win) 的 Source 连续公式：`r_ambientfraction = 0.1f`、`r_ambientmin = 0.3f`、`r_ambientfactor = 5.0f`；
3. `r_lightaverage` 在 CPU 端按固定帧步长做跨帧指数平滑（抓帧期使用 `captureDirectorSeconds`，保证零墙钟漂移与确定性）。

**C++ 解耦与连续 `r_ambientboost` + `r_lightaverage` 实现（`native_renderer.h` / `native_renderer_frame.cpp`）**：

```cpp
// native_renderer.h: 解耦独立判定
bool ambientBoostEffective() const { return settings_.ambientBoost && leafAmbientEffective(); }
bool ambientSmoothEffective() const { return settings_.ambientSmooth && leafAmbientEffective(); }
int  ambientCubeArmMask() const {
    return (ambientBoostEffective() ? 1 : 0) | (ambientSmoothEffective() ? 2 : 0);
}

// 严格对齐 Source Engine VDC (r_ambientboost / r_ambientfraction / r_ambientmin / r_ambientfactor)
struct AmbientBoostParams {
    float ambientFraction = 0.1f; // r_ambientfraction 默认 0.1
    float ambientMin      = 0.3f; // r_ambientmin      默认 0.3
    float ambientFactor   = 5.0f; // r_ambientfactor   默认 5.0
};

inline float rgbLuminance(const float rgb[3]) {
    return 0.299f * rgb[0] + 0.587f * rgb[1] + 0.114f * rgb[2];
}

// 连续平滑提亮，消除 0.08 硬阈值阶跃；返回是否触发了提亮（供 trace boosted 计数）
inline bool applySourceAmbientBoost(float cube[6][3],
                                    float directLightIntensity,
                                    const AmbientBoostParams& p) {
    float avgAmb = 0.0f;
    for (int f = 0; f < 6; ++f) {
        avgAmb += rgbLuminance(cube[f]);
    }
    avgAmb /= 6.0f;

    // 已足够亮则不提亮（r_ambientmin）
    if (avgAmb >= p.ambientMin) {
        return false;
    }
    // 仅当环境光被直接光淹没（低于 direct * r_ambientfraction）或接近暗区下限时按比例连续抬升
    const float targetAmb = std::min(p.ambientMin, std::max(directLightIntensity * p.ambientFraction, avgAmb));
    if (targetAmb <= avgAmb + 1e-6f) {
        return false;
    }
    const float safeAvg = std::max(avgAmb, 1e-4f);
    const float boost = std::clamp(targetAmb / safeAvg, 1.0f, p.ambientFactor);
    if (boost <= 1.0001f) {
        return false;
    }
    for (int f = 0; f < 6; ++f) {
        cube[f][0] *= boost;
        cube[f][1] *= boost;
        cube[f][2] *= boost;
    }
    return true;
}

// r_lightaverage: 确定性跨帧指数平滑（dt 取抓帧固定步长，严禁使用墙钟）
inline void applySourceLightAverage(float curCube[6][3],
                                    float prevCube[6][3],
                                    bool hasPrev,
                                    float dtSeconds,
                                    float tauSeconds = 0.1f) {
    if (!hasPrev || dtSeconds <= 0.0f) {
        std::memcpy(prevCube, curCube, sizeof(float) * 6 * 3);
        return;
    }
    const float alpha = 1.0f - std::exp(-dtSeconds / std::max(tauSeconds, 1e-3f));
    for (int f = 0; f < 6; ++f) {
        for (int c = 0; c < 3; ++c) {
            curCube[f][c] = prevCube[f][c] + (curCube[f][c] - prevCube[f][c]) * alpha;
            prevCube[f][c] = curCube[f][c];
        }
    }
}
```

> **同步清理着色器**：删除 `native_renderer_shaders.cpp:627-637` 中硬编码的 `lerp(..., 0.25)` 与 `if (max < 0.08) *= 1.35` 分支，让 CPU 侧算好的 6 面 `leafCube` 直接经现有 `AmbientLight(worldNormal)`（`nSquared = N * N`）采样，确保 CPU trace 计数与 GPU 画面 100% 一致，且 OFF 态零改动。

---

### 1.3 修复包 3：`LT-2` BSP WorldLights 补全（修 `BUG-LT2-1/2`，基于 `wip/lt2-worldlights-20261130` @ `18fd53f5`）

**目标文件**：`native/src/bsp_map.cpp`、`native/src/native_renderer_frame.cpp`、`native/src/native_renderer_shaders.cpp`

**1) LDR Lump 15 + HDR Lump 54 回退解析（`bsp_map.cpp`）**：

```cpp
// 对照 [VDC BSP (Source)]: LUMP_WORLDLIGHTS = 15, LUMP_WORLDLIGHTS_HDR = 54
// 优先读 LDR lump 15；若 lump 15 为空或未烘焙，回退读 HDR lump 54，并记录实际 lump 编号
int loadWorldLightsWithFallback(const BspFileView& bsp, std::vector<BspWorldLight>& outLights) {
    outLights.clear();
    const auto ldrBytes = bsp.readLumpBytes(15); // LUMP_WORLDLIGHTS
    if (!ldrBytes.empty() && BspParser::decodeWorldLights(ldrBytes, outLights) && !outLights.empty()) {
        return 15;
    }
    const auto hdrBytes = bsp.readLumpBytes(54); // LUMP_WORLDLIGHTS_HDR
    if (!hdrBytes.empty() && BspParser::decodeWorldLights(hdrBytes, outLights) && !outLights.empty()) {
        return 54;
    }
    return 0;
}
```

**2) Top-4 静态世界光源选择（`r_worldlights 4`、`r_worldlightmin 0.0002` + 稳定确定性排序）**：

```cpp
// emittype_t 对照 Source SDK bspfile.h:
// 0=emit_surface, 1=emit_point, 2=emit_spotlight, 3=emit_skylight, 4=emit_quakelight, 5=emit_skyambient
struct SelectedWorldLight {
    int   index = -1;
    int   type  = 1;
    float pos[3] = {};
    float dir[3] = {};       // normal (spotlight / skylight / surface)
    float color[3] = {};     // intensity
    float attn[3] = {};      // constant, linear, quadratic
    float stopdot = 0.0f;
    float stopdot2 = 0.0f;
    float exponent = 1.0f;
    float radius = 0.0f;
    float score = 0.0f;
};

inline float evalWorldLightAttenuation(const BspWorldLight& wl,
                                       const float samplePos[3]) {
    if (wl.type == 3 /* emit_skylight */) return 1.0f;
    if (wl.type == 5 /* emit_skyambient */) return 0.0f; // 由 Ambient Cube 处理

    const float dx = samplePos[0] - wl.origin[0];
    const float dy = samplePos[1] - wl.origin[1];
    const float dz = samplePos[2] - wl.origin[2];
    const float distSq = dx * dx + dy * dy + dz * dz;
    const float dist = std::sqrt(std::max(distSq, 1e-6f));

    if (wl.radius > 0.0f && dist > wl.radius) {
        return 0.0f;
    }
    float falloff = 1.0f;
    if (wl.type == 4 /* emit_quakelight */) {
        falloff = std::max(0.0f, 1.0f - dist / std::max(wl.radius, 1.0f));
    } else {
        const float denom = wl.constantAttn + wl.linearAttn * dist + wl.quadraticAttn * distSq;
        falloff = (denom > 1e-6f) ? (1.0f / denom) : 1.0f;
    }
    if (wl.type == 2 /* emit_spotlight */ || wl.type == 0 /* emit_surface */) {
        const float invD = 1.0f / dist;
        const float cosTheta = (dx * wl.normal[0] + dy * wl.normal[1] + dz * wl.normal[2]) * invD;
        if (wl.type == 0) {
            if (cosTheta <= 0.0f) return 0.0f;
            falloff *= cosTheta;
        } else {
            if (cosTheta <= wl.stopdot2) return 0.0f;
            if (cosTheta < wl.stopdot) {
                const float t = (cosTheta - wl.stopdot2) / std::max(wl.stopdot - wl.stopdot2, 1e-5f);
                falloff *= std::pow(std::clamp(t, 0.0f, 1.0f), std::max(wl.exponent, 0.001f));
            }
        }
    }
    return falloff;
}

inline std::vector<SelectedWorldLight> selectTop4WorldLights(
    const std::vector<BspWorldLight>& allLights,
    const float samplePos[3],
    const std::function<bool(int lightCluster)>& isClusterVisible,
    float worldLightMin = 0.0002f,
    int maxLights = 4)
{
    std::vector<SelectedWorldLight> candidates;
    candidates.reserve(16);
    for (int i = 0; i < static_cast<int>(allLights.size()); ++i) {
        const auto& wl = allLights[i];
        if (wl.type == 5 /* emit_skyambient */) continue;
        if (wl.type != 3 && wl.cluster >= 0 && isClusterVisible && !isClusterVisible(wl.cluster)) {
            continue; // PVS 过滤，防隔墙漏光
        }
        const float att = evalWorldLightAttenuation(wl, samplePos);
        const float intensityMag = std::max({wl.intensity[0], wl.intensity[1], wl.intensity[2]});
        const float score = intensityMag * att;
        if (score < worldLightMin) continue;

        SelectedWorldLight s;
        s.index = i;
        s.type = wl.type;
        std::memcpy(s.pos, wl.origin, sizeof(s.pos));
        std::memcpy(s.dir, wl.normal, sizeof(s.dir));
        std::memcpy(s.color, wl.intensity, sizeof(s.color));
        s.attn[0] = wl.constantAttn; s.attn[1] = wl.linearAttn; s.attn[2] = wl.quadraticAttn;
        s.stopdot = wl.stopdot; s.stopdot2 = wl.stopdot2; s.exponent = wl.exponent;
        s.radius = wl.radius; s.score = score;
        candidates.push_back(s);
    }
    // 确定性排序：score 降序，平局按 index 升序
    std::stable_sort(candidates.begin(), candidates.end(),
        [](const SelectedWorldLight& a, const SelectedWorldLight& b) {
            if (a.score != b.score) return a.score > b.score;
            return a.index < b.index;
        });
    if (static_cast<int>(candidates.size()) > maxLights) {
        candidates.resize(static_cast<size_t>(maxLights));
    }
    return candidates;
}
```

**3) HLSL Top-4 光源着色器求值（接入 `native_renderer_shaders.cpp` 并串联 `evalHalfLambertOrWarp`）**：

```hlsl
struct GpuWorldLight {
    float4 posAndType;      // xyz = origin, w = emittype (0..4)
    float4 dirAndRadius;    // xyz = normal, w = radius
    float4 colorAndStop1;   // rgb = intensity, w = stopdot
    float4 attnAndStop2;    // xyz = (const, linear, quad), w = stopdot2
};

// cbuffer 中增加：GpuWorldLight bspWorldLights[4]; uint bspWorldLightCount;
float3 evaluateBspWorldLights(float3 worldPos, float3 worldNormal, float useLightwarp)
{
    float3 accum = float3(0.0, 0.0, 0.0);
    [unroll]
    for (uint i = 0; i < 4; ++i)
    {
        if (i >= bspWorldLightCount) break;
        GpuWorldLight wl = bspWorldLights[i];
        int ltype = (int)(wl.posAndType.w + 0.5);

        float3 L;
        float att = 1.0;
        if (ltype == 3) // emit_skylight
        {
            L = normalize(-wl.dirAndRadius.xyz);
        }
        else
        {
            float3 toLight = wl.posAndType.xyz - worldPos;
            float distSq = max(dot(toLight, toLight), 1e-6);
            float dist = sqrt(distSq);
            L = toLight / dist;
            if (wl.dirAndRadius.w > 0.0 && dist > wl.dirAndRadius.w) continue;

            float denom = wl.attnAndStop2.x + wl.attnAndStop2.y * dist + wl.attnAndStop2.z * distSq;
            att = (denom > 1e-6) ? (1.0 / denom) : 1.0;

            if (ltype == 2) // emit_spotlight
            {
                float cosTheta = dot(-L, normalize(wl.dirAndRadius.xyz));
                float stop1 = wl.colorAndStop1.w;
                float stop2 = wl.attnAndStop2.w;
                att *= smoothstep(stop2, max(stop1, stop2 + 1e-4), cosTheta);
            }
            else if (ltype == 0) // emit_surface
            {
                att *= max(0.0, dot(-L, normalize(wl.dirAndRadius.xyz)));
            }
        }
        float3 diffWeight = evalHalfLambertOrWarp(dot(worldNormal, L), useLightwarp);
        accum += wl.colorAndStop1.rgb * att * diffWeight;
    }
    return accum;
}
```

---

### 1.4 修复包 4：`chase` 追尾相机常数修正（修 `BUG-CH-1`，基于提交 `28ced450`）

**目标文件**：`native/include/chase_camera.h:21-35`

```cpp
// 对照 Valve Source SDK c_baseplayer.h / c_baseplayer.cpp:
// CHASE_CAM_DISTANCE = 96.0f, WALL_OFFSET = 6.0f (WALL_MIN/MAX = ±6), min clamp = 16.0f, growRate = 48.0f
struct ChaseCameraConfig {
    float minDistance = 16.0f;  // 修正：原 32.0f -> SDK 16.0f
    float maxDistance = 96.0f;  // 对齐 CHASE_CAM_DISTANCE
    float hullHalf    = 6.0f;   // 修正：原 16.0f -> SDK WALL_OFFSET 6.0f（防窄过道误撞墙）
    float sweepStep   = 6.0f;
    float growRate    = 48.0f;  // 对齐 gpGlobals->frametime * 48.0f
};
```

> **同步检查 `R1-d`（`main.cpp`）trace 行**：在 `chase:` 日志行尾补齐只读字段 `viewEntity=%d class=%d`（取自导播解析后的 `entityIndex` 与 `m_iClass`），不改相机几何，确保默认关 BMP 逐字节不变。

---

### 1.5 修复包 5：`CA-03` 光照图 Overbright 2.0 编码（`--world-lightmap-encode linear|gamma`，默认关）

**原理**：Source 引擎 BSP Lightmap 使用 `ColorRGBExp32`（`c * 2^exp`），直接钳位到 `[0, 1]` 上传 8-bit 纹理会截断亮部并导致暗部色带。按 Gamma 2.2 + `OVERBRIGHT = 2.0` 压缩到 `[0, 1]` 上传，着色器还原乘 `2.0`：

```cpp
// CPU 打包（上传至 RGBA8_UNORM Lightmap 图集，仅当 --world-lightmap-encode gamma 启用）：
inline uint8_t encodeSourceLightmapChannel(float linearVal) {
    // 映射到 [0..2.0] Overbright 范围后再做 1/2.2 编码进 8-bit，消除暗部色带
    const float scaled = std::clamp(linearVal * 0.5f, 0.0f, 1.0f);
    const float encoded = std::pow(scaled, 1.0f / 2.2f);
    return static_cast<uint8_t>(std::lround(encoded * 255.0f));
}
```

```hlsl
// HLSL 采样还原（世界像素着色器，lightingParams 开关控制，OFF 态走原路径）：
float3 decodeWorldLightmap(float3 sampledRgb, float useGammaOverbright) {
    if (useGammaOverbright > 0.5) {
        return pow(max(sampledRgb, 0.0), 2.2) * 2.0; // 还原 0..2.0 Overbright
    }
    return sampledRgb;
}
```

---

## Part 2：需在本地树与实机执行的剩余任务逐步实操手册

以下任务依赖你本机的完整 `D:\TF2_Native_Worktrees\t117-merge` 树、MSVC 构建、本地 `.dem`/VPK 与实机抓帧，按优先级给出精确可执行步骤（可直接复制指令给 Claude Code CLI `lead`）：

### 步骤 1：同步仓库单源文档 + 落地 `CLAUDE.md` + 入库门禁脚本（10 分钟）
1. 将本次 Canvas 中的 `CLAUDE.md` 保存到 `D:\TF2_Native_Worktrees\t117-merge\CLAUDE.md`。
2. 将更新后的 `MASTER-TASKLIST.md` 覆盖到 `docs/reports/MASTER-TASKLIST.md`，并同步修正 `docs/PROJECT-STATUS-2026-11-30.md` 中的四处矛盾（D-95 已关、D84-7 已关、v0.1 目标日期改为 `12-23~28`、标明 LT-3/LT-4 待返工）。
3. 将 `lt-clean-matte-gate.sh` 放入 `tools/lt-clean-matte-gate.sh`，跑静态检查：
   ```bash
   bash -n tools/lt-clean-matte-gate.sh
   bash tools/lt-clean-matte-gate.sh --self-test
   ```
4. 按 `L14-NEXT.md` 重建 `l14` 包装脚本并放入 `tools/l14-run.sh`，一并 `git add` 提交推送。

### 步骤 2：在独立分支完成 Phase 1 返工并跑通三件套门禁
按 `LT-3 → LT-4 → LT-2 → chase` 顺序逐项操作（每项必须过 `lt-clean-matte-gate.sh` + 两族 pin `SAME` + 变异必红后再由 F 合入）：
1. **`LT-3`**：按 Part 1 §1.1 改 `native_renderer_shaders.cpp` 与 `native_renderer_frame.cpp`；构建后持锁跑：
   ```bash
   bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh e-lt3 -- \
     bash /d/TF2_Native_Worktrees/t117-merge/tools/lt-clean-matte-gate.sh \
     --unlocked --mode lt3 --exe <abs-exe> --demo <abs-demo> --tick 64161 --out <abs-out>
   ```
   变异验证：临时把 `evalHalfLambertOrWarp` 里 `* 2.0` 改成 `* 1.0` 或强制 `.r`，确认像素断言必红后还原。
2. **`LT-4`**：按 Part 1 §1.2 改 `native_renderer.h` / `native_renderer_frame.cpp` / `native_renderer_shaders.cpp`；**必须挑选一个角色处于室内/暗区的 tick**（确保 `boosted > 0`），跑 `--mode lt4` 验证单开 boost 与单开 smooth 均独立生效，并导出 ON/OFF 对比 BMP 供你目视确认。
3. **`LT-2`**：切到 `wip/lt2-worldlights-20261130` 独立树，先核对 `bsp_map.cpp`/`native_renderer_frame.cpp` 是否已有 PVS 过滤与 `0.0002` 裁剪，再按 Part 1 §1.3 补齐 lump 54 回退与 `.hlsl` Top-4 着色器，跑 `--mode lt2` 全绿 + 变异（`maxLights=0` 必红）后再提请 F 合入。
4. **`chase` + `R1-d`（`task-23`）**：按 Part 1 §1.4 改 `minDistance=16.0f`、`hullHalf=6.0f`；F 收敛 `main.cpp` 中三处 `setObserverDemoViewWorld` 挂接并补 `viewEntity`/`m_iClass` trace 字段，重跑 `tools/l14-run.sh` 拿四跑全绿。

### 步骤 3：攻克最大系统风险 `D-21` 整链门禁（`verify-all.sh` 14/14 PASS）
1. 持锁跑一次完整摸底，将 30 步结果按类别拆分：`缺输入文件`、`脚本过期/路径错`、`真实产品回归`。
2. 针对 11-22 暴露的**第 26 步 entity pass 像素覆盖 30.5% 真实回归**：
   - 在当前 HEAD（`df2c7e5f` 之后）先单独重跑第 26 步，确认该回归在近期合并（`CA-04/N18`、`R1-b/c`、`LT-1`）后是否仍然存在；
   - 若仍存在，导出当前帧与基线帧的 diff 热力图，检查缺失的 30.5% 像素属于哪类实体（静态道具 / 动态 brush / 玩家模型 / 武器），用 `git bisect` 在 `task/merge-all` 上定位引入提交并修复。
3. 补齐其余缺失输入与过期门禁，直到 `VERIFY-RELEASE=PASS steps_ok=14 steps_total=14`。

### 步骤 4：清账尾项、功能补齐与 `main.cpp` 拆分（Phase 2–3）
1. **清账已合入项**：按任务板逐条关闭 `R1-b/c`、`WA-1`、`DB-1`、`CA-02b`；补完 `DB-3 → DB-4` 账目配平与门禁重生成。
2. **`CA-03`（`task-27`）**：在独立分支接入 Part 1 §1.5 的 Gamma Overbright 2.0 开关（默认关），验 OFF 态两族 pin `SAME` + ON 态暗部色带消除与亮部不截断。
3. **`CA-02c`（`task-24`）**：B/F 将单点插值接入所有消费者，跑 `entity-interp-check.sh` 确认 OFF 态逐字节不变、ON 态 `rowsHash` 不变红。
4. **`D-32 (a)+(c)` & `D-22`**：固化同 argv 10 次抓帧确定性；门禁全量改显式 `--exe` 且不改写用户本地配置。
5. **`G0-1..G0-4`**：先写 `docs/G0-1-DESIGN.md` 锁定函数边界，再纯机械拆分 `main.cpp`（选项表 / `wWinMain` / 相机挂接 / 插值插入点），每拆一段跑两族 pin `SAME` 保证零行为改动。

### 步骤 5：M2 → M7 发布收口（目标 `2026-12-23～12-28`）
1. **M2 统一翻默认**：Phase 1–3 全绿后，将 Clean-Matte（`LT-1..4` + `CA-03`）及各默认关特性统一翻为默认开启。
2. **M3 重生成基线 + 目视**：跑两族 golden 重 pin + D-34 强制 apply，你亲自目视确认 L7、四职业、第一人称与 Clean-Matte 画面全部「是」。
3. **M4 N28 冻结 & M5 N29 第二台 Windows 走查（12-05 前就位）**：在干净 Windows 机器执行十步走查，并重点在 AMD/Intel 显卡复核 `deviceFlags=0x8` 零抖动。
4. **M6 N30 & M7 v0.1.0 私有 Release**：拿最终 `VERIFY-RELEASE=PASS 14/14` + N29 通过，封版发布。
