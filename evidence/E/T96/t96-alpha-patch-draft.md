# T96 alpha 阈值修正 — 补丁草稿（未应用）

状态：草稿，方向已获 lead 批准（20:27）。作者 E 组，2026-11-25 20:30。
**执行顺序（lead m01508 裁定）**：先等 B 10:00 逐实体表 → 填 DB-2 §0 前置证据 → 再动本补丁；第一步验证（新 exe + `TF2_NATIVE_WORLD_ALPHA_TEST_REFERENCE=0.5` 与旧 exe 逐字节相同）不通过即停。
**口径（总负责人 21:30 修正）**：目标值 = **0.7**（[S] shadershadowdx8.cpp:407）；`$alphatestreference > 0` 用材质值（lightmappedgeneric_dx9_helper.cpp:137、:409-411）。env=0.5 只作 A/B 对照臂，**不是目标值**。
依据：V0.1-SCOPE.md §9 R6、REFERENCE-MAP.md line 66（T96 行）。
结论先行：**我们的 0.5 是错的**。Source 在材质声明 `$alphatestreference` 为 0 或未声明时，有效阈值是 shadow state 的默认 **0.7（GEQUAL）**，不是 0.5，也不是 0。

## 1. Source 事实（[S] = D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src）

| 位置 | 代码 | 含义 |
|---|---|---|
| materialsystem/shaderapidx9/shadershadowdx8.cpp:407 | `AlphaFunc( SHADER_ALPHAFUNC_GEQUAL, 0.7f );` | 默认 shadow state：alpha test 打开但材质不覆盖时，比较函数 GEQUAL、参考值 **0.7** |
| materialsystem/shaderapidx9/shadershadowdx8.cpp:1691-1713 | 若 `m_AlphaTestEnable` 用材质设置的 `m_AlphaFunc/m_AlphaRef`；否则 D3DCMP_GREATEREQUAL ref 0；当 AlphaBlendEnable 且 SrcBlend=SRCALPHA/DestBlend=INVSRCALPHA 时 ref=1 | 未开 alpha test 时的兜底；混合态不是 cutout 路径，与本修正无关 |
| materialsystem/stdshaders/lightmappedgeneric_dx9_helper.cpp:137 | `InitFloatParam( info.m_nAlphaTestReference, params, 0.0f );` | `$alphatestreference` 默认 **0** |
| materialsystem/stdshaders/lightmappedgeneric_dx9_helper.cpp:408 | `EnableAlphaTest( bIsAlphaTested );` | 按材质 flag 打开/关闭 alpha test |
| materialsystem/stdshaders/lightmappedgeneric_dx9_helper.cpp:409-411 | `if ( info.m_nAlphaTestReference != -1 && params[info.m_nAlphaTestReference]->GetFloatValue() > 0.0f ) AlphaFunc( SHADER_ALPHAFUNC_GEQUAL, value );` | **只有声明值 > 0 才覆盖**；声明 0 或未声明 = 不覆盖 = 用 :407 的 0.7 |
| materialsystem/stdshaders/lightmappedgeneric_dx9_helper.cpp:292 | `bool bIsAlphaTested = IS_FLAG_SET( MATERIAL_VAR_ALPHATEST ) != 0;` | cutout 只看 `$alphatest` flag |

即：`$alphatest 1` + 无 `$alphatestreference`（或 0） → `discard if a < 0.7`；声明 >0 → 用声明值（我们的 task-34 已实现这一半，但 fallback 用了 0.5）。

## 2. 我们的现状（三处硬编码 0.5）

| 位置 | 代码 | 问题 |
|---|---|---|
| native/src/native_renderer_shaders.cpp:425-426 | `const float alphaTestReference = ((featureMask >> 20) & 1u) != 0u ? float((featureMask >> 12) & 255u) / 255.0f : 0.5f;` | 无参考值时用 **0.5**，应为 0.7 |
| native/src/native_renderer_world.cpp:911-925 | 编码端：`reference = isfinite(...) ? clamp : 0.5f; if (reference != 0.5f) { mask \|= 1 << 20; ... }` | fallback 0.5；且用"是否等于 0.5"来判定是否声明，语义错位 |
| native/include/native_renderer.h:232-236 | 注释 "(0.5 when it declares none)"、`float alphaTestReference = 0.5f;` | 默认值/注释都要改 0.7 |
| native/src/vmt_material.cpp:316-328 | 读到数字就 clamp 赋值，0 也赋值 | Source 只在 >0 时覆盖；0 应视为"未覆盖" |
| native/src/main.cpp:12469-12477 | `alphaCut = tile != nullptr && tile->alphaTest && texel[3] < 128u;` | CPU 预测阈值写死 128（0.5）；注释引用的 shader 行号 :393/:613 已过时（现 :441/:703） |
| native/src/main.cpp:8376-8377 | 注释 "Source's 0.5 when it does not" | 文案错 |

task-34 当时的取舍（world.cpp:913-919 注释）是：未声明时**故意不置位**、让 shader 保持字面量 0.5，以逐位复现旧帧。这次修正必须**放弃这个目标**（旧帧本来就是错的），换成"新字面量 0.7 + 声明值量化"。

## 3. 补丁（5 个文件，一次提交）

1. **native/include/native_renderer.h:232-236**
   - 注释改 "Source's 0.7 (shadershadowdx8.cpp:407) when it declares none or declares 0"。
   - `float alphaTestReference = 0.7f;` 新增 `bool alphaTestReferenceDeclared = false;`（区分"声明了 0.7"与"没声明"，供编码端决定是否置位）。

2. **native/src/vmt_material.cpp:316-328**
   - 仅在 `value > 0.0` 时赋值并置 `alphaTestReferenceDeclared = true`（照 helper:409-411 的 >0 条件）；声明 0/负数/非法一律保持 0.7 + declared=false。

3. **native/src/native_renderer_world.cpp:911-925**
   - fallback 改 `0.7f`；判定条件改 `if (material.alphaTestReferenceDeclared)`（不再比较 !=0.5f）；q 仍 `round(reference*255)`。
   - 注释重写：不再声称复现旧 0.5 帧；说明量化误差 ≤1/255（0.2=51/255 精确，其余 ≤0.00196），只影响 a 落在该带内的 texel。

4. **native/src/native_renderer_shaders.cpp:425-426**
   - 字面量 `0.5f` → `0.7f`；:419-424 注释同步。

5. **native/src/main.cpp**
   - :8376-8388 trace：`reference=` 保留，新增 `refSource=vmt|default-0.7|forced`、`declared=0|1`。
   - :12469-12477 CPU 预测：阈值改为 `threshold = (unsigned)std::ceil(ref * 255.0f)`（ref 取 tile 的 alphaTestReference），`texel[3] < threshold`；注释改引 shader :441/:703 并写清 ceil 的来由（a_byte/255 < ref ⇔ a_byte < ref*255，取整即 ceil）。
   - `:8095-8108` 的 `forcedAlphaTestReference` 保留，作为 A/B 控制臂。

不改：`--world-no-alpha-test`（worldAlphaTest_ 总开关）语义不变；featureMask 位布局（8/16/12..19/20）不变。

## 4. 验证（按顺序，全部要 evidence）

0. **开工前量影响面**：现有 trace `gpu: world alpha ...` 已能列出每张图声明 alphatest 的材质及其 reference；统计 reference=0.5（来自旧 fallback）与 reference 缺省的材质数，写进报告。若某图"alphatest 且未声明 reference"的材质为 0，则该图预期无变化。
1. **等价性（对照臂，不是目标值）**：新 exe 设 `TF2_NATIVE_WORLD_ALPHA_TEST_REFERENCE=0.5` 跑四帧，必须与旧 exe（当前 build）**逐字节相同** —— 证明补丁除 fallback 外没动任何东西（含量化路径）。目标值仍是 0.7（见顶部口径），0.5 只用来证明补丁本身无副作用。
2. **新默认**：同一 tick 跑四帧，与旧 exe 对比：只允许"旧亮新 sky/背景"方向的差异，且每个差异像素在该材质的 tile 上 texelA ∈ [128,178]；用 `--world-face-trace` 的 `alphaCut` 字段（新阈值）逐像素核对。差异像素数应为 0 或很小；若某图出现大块差异，说明该图大量 cutout 材质未声明 reference，属预期但仍要写清。
3. **回归**：`world-material-check.sh` 与 `brush-entity-check.sh` 通过；世界帧 sha 变化只在上述图，其余图逐字节不变。
4. 证据目录 `evidence/E/T96/`：patch.diff、四图旧/新/控制臂 sha、差异像素清单、trace 摘录。

## 5. 顺带发现（单独立项 T96b，不并入 T96）

**立项状态（20:27 lead 裁定）**：单独补丁、单独立项；明日只在文档登记，不排实现，等经理确认范围。

helper:245-247：`$selfillum` 或 `$basealphaenvmapmask` 时会 `CLEAR_FLAGS(MATERIAL_VAR_ALPHATEST)`。我们的 world 材质结构目前没有 `baseAlphaEnvMapMask`，world.cpp:907 的 `alphaCutout` 也没做这个清除。若某图存在"alphatest + selfillum"的 VMT，我们会多切一层。建议开 T96b：解析 `$basealphaenvmapmask`，`alphaCutout = alphaTest && !selfIllum && !baseAlphaEnvMapMask && worldAlphaTest_`，并配同样 A/B。T96 本体不碰，避免两个变量混在一个补丁里。

## 6. 风险与回滚

- 0.7 比 0.5 切得更多：树叶/铁丝网类边缘会略瘦，但这是 Source 的正确行为（R6）。默认帧变化需 DB-5 新 baseline 一并接受。
- 量化：bits 12..19 只有 8 位；声明值 0.7 → q=179 → 179/255=0.70196，与 0.7 的差只影响 a∈[178.5,179)/255 的采样，实测通常 0 像素；报告里必须给该 band 的像素计数。
- 回滚：env `TF2_NATIVE_WORLD_ALPHA_TEST_REFERENCE=0.5` 可逐字节回到旧帧（验证项 1 已保证），不需要回退代码。
