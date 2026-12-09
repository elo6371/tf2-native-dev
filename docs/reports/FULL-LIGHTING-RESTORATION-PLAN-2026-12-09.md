# TF2 完整光影还原计划（研究稿 v1，2026-12-09，总负责人）

> 状态：**研究稿，未排期、未批准**。按硬规则（先查参照再写计划），本稿每条均附 `[S]`（`D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src`）或本仓 `file:line`；未亲自核到行号的一律标 `UNVERIFIED`，不得据此直接写代码。
> 计划形式：按依赖的就绪队列，**不设开工时间**；完成即拉下一项。

## 0. 结论先行

1. 现在的画面是 `LT-1` 定义的 **Clean-Matte 竞技干净档**（`MASTER-TASKLIST.md` §4.2）：静态光照图 + 环境立方体 + 4 盏世界光 + lightwarp；**明确关闭** bump、specular、phong、rimlight、动态光、阴影、HDR、bloom、color correction。所以"完整光影"不是修 bug，而是**新做一个档位**。
2. `[DA]`（Demo Analyser）只实现了 光照图 + 环境立方体 + 太阳 + 指数曝光（`player/renderer.rs` 的 `WORLD_FRAGMENT`/`MODEL_VERTEX`），**不是完整光影的参照**。本计划唯一权威是 `[S]` 的 `materialsystem/stdshaders`、`engine`、`game/client`。
3. 世界着色器里现有 4 处**无出处常数**，完整档绝不能复用（见 §2 L0-1）。
4. 建议：新增 `--lighting-preset source-full`（默认关），与 `clean-matte` 并存；默认用哪个档由所有者在 M2 决定。
5. **2026-12-09 16:33 所有者更正**：默认改为 DA 画质档，无出处常数在默认路径也要清除（不再"默认档不动"）；见 `DA-TIER-DEFAULT-PLAN-2026-12-09.md`。本稿的 source-full 档顺延为后续更高档。

## 1. 现状盘点（本仓实测）

| 能力 | 现状 | 位置 |
|---|---|---|
| 光照图 LDR/HDR 两页 | 都解码；lump 53 可选 | `native/src/bsp_map.cpp:330-345` |
| 光照图编码 | `CA-03` Gamma×OVERBRIGHT 2.0（默认关） | MASTER §3 |
| 世界光 Top-4 / 环境立方体 / lightwarp | 已有（LT-2/LT-4/LT-3） | MASTER §3 |
| 世界 bump | 只有切线空间法线 + 自造 N·L，**无 bumped lightmap** | `native_renderer_shaders.cpp:716-719, 899` |
| 世界 envmap | 有立方体采样，但混合系数自造 `0.22` | `native_renderer_shaders.cpp:724-731` |
| 世界 specular | 自造 `0.12*pow(N·H,32)` | `native_renderer_shaders.cpp:905-911` |
| 模型 phong / selfillum | **仅第一人称视图模型路径**有；第三人称身体/武器没有 | `native_renderer_shaders.cpp:1673-1715`，`viewmodel_material.cpp:431-533` |
| 模型 bump | 自造 `tangentNormal*0.5` 混合 | `native_renderer_shaders.cpp:1648, 1662` |
| rimlight | 未实现（`main.cpp:8044` 注释明确"不画"） | `main.cpp:8044` |
| 动态光 dlight / 阴影 / tonemap 控制器 / color correction | **完全没有**（本仓零命中 `shadow_control`、`env_tonemap_controller`、`color_correction`） | 全仓 grep |
| 环境立方体贴图样本 | lump 42 已读 | `bsp_map.cpp:374`，`world_material.cpp:1307,1796` |

## 2. 工作项（按依赖排的就绪队列）

### L0 前置（其余全部依赖）
- **L0-1 清理无出处常数，只在完整档绕开**：`0.62+0.38*N·L`（`native_renderer_shaders.cpp:736,844,872,899,1070`）、`0.12*pow(...,32)`（`:908`）、envmap `lerp(...,0.22)`（`:727,730`）、`tangentNormal*0.5`（`:1648,1662`）。**clean-matte 与默认关态不动**（两族 pin 必须 SAME），完整档改走 `[S]` 公式。
- **L0-2 新档位开关** `--lighting-preset source-full`，沿用 `LT-1` 的开关骨架；OFF 逐字节不变。
- **L0-3 线性光与输出缩放**：`[S] common_ps_fxc.h:49-53`（`cLightScale`：`LINEAR_LIGHT_SCALE / LIGHT_MAP_SCALE / ENV_MAP_SCALE / GAMMA_LIGHT_SCALE`）、`:62` `HDR_INPUT_MAP_SCALE 16`、`:326-354` `FinalOutput`（按 tonemap 类型缩放 → 雾 → `SRGBOutput`）。完整档所有着色器统一走这一出口。

### W 世界（依赖 L0）
- **W1 Bumped lightmap（最大的画质差）**：带 `SURF_BUMPLIGHT`（`[S] public/bspflags.h:93`，"三张光照图"）的面每面 1+3 页；基向量 `[S] common_fxc.h:35-45`（`bumpBasis`）；采样 `[S] lightmappedgeneric_ps2_3_x.h:225-241`（三次 `LightMapSample`）；`$ssbump` 分支 `:217-218`。本仓目前一页都没按此用。
- **W2 Envmap 按原公式**：`[S] lightmappedgeneric_ps2_3_x.h:528-544`——菲涅尔 `pow(1-N·V,5)` 再按 `g_FresnelReflection` 缩放，`ENV_MAP_SCALE`、`$envmaptint`、`$envmapcontrast`（平方插值）、`$envmapsaturation`（灰度插值），最后乘菲涅尔。立方体来源 `LUMP_CUBEMAPS=42`（`[S] public/bspfile.h:334`，本仓已读）。
- **W3 动态光照到世界**：`r_maxdlights 32`（`[S] engine/gl_lightmap.cpp:43`）、`R_AddDynamicLights`（`:437-449`）、`r_dynamic 1`（`[S] engine/matsys_interface.cpp:108`）。光源三类：①录像里联网的 `TE_DynamicLight`（`[S] game/client/c_te_dynamiclight.cpp:86`）——可直接回放；②枪口闪光 elight（`[S] game/client/c_baseanimating.cpp:3521`）——由开火事件在客户端生成；③燃烧 `c_fire_smoke.cpp:389`。
- **W4 水面反射/折射**：`stdshaders` 下 `Water*` 共 30 个文件，行号 `UNVERIFIED`；放在 W1-W3 之后。

### M 人物与武器（依赖 L0；与 W 并行）
- **M1 Phong 扩到第三人称**：参数读取 `[S] skin_dx9_helper.cpp:162-274`（phongexponent）、`:810-914`（fresnel ranges / phongboost）；着色 `[S] common_vertexlitgeneric_dx9.h:167`（`SpecularAndRimTerms`）、`:201-229`（`Fresnel`）、`:321`（`PixelShaderDoSpecularLighting`）；常量 `[S] skin_ps20b.fxc:92`（`g_FresnelRanges`）。复用视图模型已有实现，不另写一份。
- **M2 Rimlight**：`[S] skin_dx9_helper.cpp:841-850`（`$rimlight`/指数/boost）、`skin_ps20b.fxc:91,362`（`g_fRimBoost`）、`common_vertexlitgeneric_dx9.h:170-194,247-256`（rim 指数）；全局开关 `r_rimlight`（`skin_dx9_helper.cpp:26`）。TF2 人物观感的关键项。
- **M3 法线贴图正规化**：去掉 `tangentNormal*0.5`，按 `PixelShaderDoLightingLinear`（`[S] common_vertexlitgeneric_dx9.h:259`）的切线空间做法；half-lambert/lightwarp 分支已在 `:86-136`。
- **M4 动态光照到模型**：`[S] studiorender/r_studiolight.cpp:149`（`R_WorldLightDistanceFalloff`）、`:476-534`（`ComputeLight`）；依赖 W3 的光源表。

### S 阴影（依赖 M1）
- **S1 投影贴图阴影**：`r_shadows 1`（`[S] engine/shadowmgr.cpp:110`）、`r_shadowrendertotexture`（`[S] game/client/clientshadowmgr.cpp:91`，代码默认 0）、阴影类型 `:855-857, 2217-2238`；方向/颜色取地图 `shadow_control` 实体（`[S] game/client/c_shadowcontrol.cpp:31-39`）。TF2 实际配置档是否默认开 RTT 阴影：`UNVERIFIED`（需查 `dxsupport.cfg`，不在本源码树已核范围）。
- **S2 手电筒/投影灯阴影**：TF2 玩法不用，建议列为永久不做（待所有者确认）。

### P 后处理（依赖 L0-3；W1 之后效果才对）
- **P1 HDR + 自动曝光**：`mat_hdr_level` 默认 2（`[S] engine/matsys_interface.cpp:196`）；本仓 lump 53 已解码（`bsp_map.cpp:331-345`）。曝光 `[S] game/client/viewpostprocess.cpp:47-54`（`mat_dynamic_tonemapping`、`mat_autoexposure_max` 等），总入口 `DoEnginePostProcessing`（`:2215`）；地图覆盖 `env_tonemap_controller`（`[S] game/client/c_env_tonemap_controller.cpp:8-38`）。
- **P2 Bloom**：`mat_bloomscale 1`（`viewpostprocess.cpp:40`），着色器 `[S] stdshaders/Bloom_ps2x.fxc`、`bloomadd_ps2x.fxc`（行号 `UNVERIFIED`）。
- **P3 Color correction**：`mat_colorcorrection` 引擎默认 0（`[S] engine/colorcorrectionpanel.cpp:48`），地图 `color_correction` 实体读查找表（`[S] game/client/c_colorcorrection.cpp:42-57, 91-135`）。

## 3. 依赖图（就绪顺序）

```
L0-1 ─┬─ L0-2 ─┬─ L0-3 ─┬─ W1 ─ W2 ─┬─ P1 ─ P2 ─ P3
      │        │        │           └─ W4
      │        │        ├─ M1 ─ M2 ─ M3 ─ S1
      │        │        └─ W3 ─ M4
```
L0 三项串行；之后 W 线、M 线、W3 三条并行；P 线等 W1 落地再开（否则曝光按错误的世界亮度算）。

## 4. 每项验收（沿用三件套，不放宽）
1. **OFF 态**：默认档与 `clean-matte` 两族 pin 必须 SAME（alpha/beta）。
2. **ON 态**：每项给出与 `[S]` 公式逐项对应的 trace 读数 + 固定 tick 像素断言（禁止"截图看着差不多"）。
3. **变异必红**：每项至少一个变异（如菲涅尔指数 5→1、bump 基向量交换、rim 指数清零）让门禁变红。
4. **目视**：涉及观感的项按 `【待目视】` 格式贴图到对话里，全"是"才提交。

## 5. 需要所有者拍板（3 项）
1. **档位定位**：`source-full` 与 `clean-matte` 并存（建议），还是直接替换？M2 默认用哪个？
2. **真值来源**：11-27 18:54 裁决"不加真 TF2 参考截图"。完整光影（HDR/bloom/阴影）只靠 `[S]` 公式核对不出整体观感，建议改为允许从同一录像同一 tick 抓真 TF2 截图做参照（不进仓、不分发）。
3. **版本归属**：本线原列 v0.2"高配光照"（MASTER §6）。v0.1 目标 12-23~12-28 余量有限，建议 v0.1 只做 L0 + W1 + M1/M2，其余留 v0.2。

## 6. 局限
- 未在本稿中实测任何画面，所有"影响大小"判断来自源码结构，不是像素读数。
- `UNVERIFIED` 项：W4 水面行号、P2 bloom 着色器行号、S1 TF2 实际配置是否默认开 RTT 阴影。
- 本文件由总负责人写入工作树，未提交；需 F 下一窗口纳入版本控制。
