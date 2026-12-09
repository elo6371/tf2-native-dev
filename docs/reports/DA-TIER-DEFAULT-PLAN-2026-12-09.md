# DA 画质档设为默认 + 清除无出处光照常数（计划 v1，2026-12-09，总负责人）

> 所有者 2026-12-09 16:33 指示：**先跟 Demo Analyser（[DA]）的画质档做，并设为默认**；世界着色器里无出处的数值**要修**（覆盖研究稿 `FULL-LIGHTING-RESTORATION-PLAN-2026-12-09.md` 里"默认档不动"那一句）。完整光影档（source-full）保留为后续更高档，本计划不做。
> 每条附 `[DA]`（`C:/Users/Administrator/Desktop/TF2-Demo-Analyser-build-4/Demo Analysis/source/src/player/`）或本仓 `file:line`。按依赖排就绪队列，不设开工时间。

## 1. DA 画质档到底是什么（逐行核过）

| 项 | DA 做法 | 出处 |
|---|---|---|
| 光照图解码 | RGBE：`rgb * 2^exp / 255`，线性值，不截断 | `map.rs:600-607`，`map.rs:914-931` |
| 光照图页 | 先用 LDR（lump 8），没有才用 HDR（lump 53） | `map.rs:941-944` |
| 光照图存储 | `RGB16F` 浮点贴图 | `renderer.rs:818-830` |
| 世界着色 | 底图 `pow(2.2)` 转线性 × `$color` × 光照图 → `1-exp(-x·2.2)` 曝光 → `pow(1/2.2)` 输出 | `renderer.rs:33-56` |
| 双层混合 / 透明 | `$basetexture2` 按顶点权重混合；`$alphatest` 默认 0.5；`$translucent`/`$additive`/`$alpha`；`Unlit*`/sprite 不受光 | `renderer.rs:47-49`，`map.rs:691-712` |
| 水 | 不做反射，`$fogcolor` 着色，不透明度 0.65 | `map.rs:697-708` |
| 静态道具 | 地图烘焙顶点光 `pow(stored*2, 2.2)`；没有烘焙光时用环境立方体 + 太阳 | `renderer.rs:83-95` |
| 人物/武器 | 环境立方体（按法线平方加权六面）+ 太阳 × N·L × 是否见天 | `renderer.rs:142-153` |
| 环境立方体来源 | 所在叶子里最近的一个采样；采样值 ×255；找不到时用 0.35 灰 | `map.rs:1138-1167`，`map.rs:527-538`，`map.rs:1185` |
| 太阳 | `light_environment` 的角度与 `_light`（颜色 `^2.2` × 亮度/255）；从人物位置向太阳射线，打到天空才算受光 | `map.rs:1189-1215`，`map.rs:540-546` |
| 输出质量 | 4×MSAA、各向异性 ≤8、三线性 mipmap、贴图上限 2048 | `renderer.rs:12,390`，`renderer.rs:796-798`，`renderer.rs:365`，`assets.rs:8` |
| **没有的** | 凹凸、高光、环境反射、Phong、边缘光、世界光点光源、lightwarp、雾、HDR、Bloom、阴影、动态光 | `renderer.rs` 全部着色器 |

注意：曝光 `1-exp(-x·2.2)`、默认灰 0.35、水 0.65 是 **DA 自己定的**，Valve 源码里没有。按所有者指示以 `[DA]` 为出处采用；做出来像 DA，不等于像 TF2 原版。

## 2. 要清掉的本仓无出处常数（`[S]` 与 `[DA]` 都没有）

| 常数 | 位置 | 何时生效 |
|---|---|---|
| `0.62 + 0.38*N·L` | `native_renderer_shaders.cpp:736,844,872,899,1070` | Standard 档（`dynamicLighting=true`，`native_renderer_settings.cpp:34`） |
| 高光 `0.12*pow(N·H,32)` | `native_renderer_shaders.cpp:908` | Standard 档（`specular=true`，`:37`） |
| 环境反射混合 `0.22` | `native_renderer_shaders.cpp:727,730` | Standard 档且材质有 `$envmap`（`native_renderer_world_material.cpp:64`） |
| 法线混合 `tangentNormal*0.5` | `native_renderer_shaders.cpp:1648,1662` | 模型带法线贴图时 |
| 写死的光方向 `(0.35,-0.45,0.82)` | `native_renderer_frame.cpp:1060,1660` | 上面几项的方向来源 |
| 世界光归一化 `亮度/1000`、`(1-d/r)^2` | `native_renderer_shaders.cpp:742-746` 注释 | LT-2 开启时；与 MASTER 记录的 `1/(c+l·d+q·d²)` 是否一致 **UNVERIFIED**，需先读实现 |
| 无光照图面的整图补偿 `clamp(均值/128, 0.15, 2.0)` | `bsp_map.cpp:2164-2170`，`native_renderer_world.cpp:227,1429` | 没有光照图的世界面 |

另：桌面验收包 `settings.ini` 是 `preset=0`，即 **Performance 档**（`native_renderer.h:62-66`）。该档下前三项不生效，Standard 档下都生效。DA 档落地后两档的光照公式统一，不再按档位分叉。

## 3. 工作项（就绪队列）

- **DA-0 档位骨架**：新增 `--lighting-preset da`，设为默认；`clean-matte`、`default`（旧公式）保留为可选档，便于对照与回退。
- **DA-1 世界着色**：按 §1 世界一行改写：底图转线性、光照图 `RGB16F` 线性无截断、`1-exp(-x·2.2)`、`pow(1/2.2)`；删掉 §2 前五项在该档下的分支。CA-03 的 Gamma×2 编码在该档不用（DA 直接用浮点光照图）。
- **DA-2 材质**：核对 `$basetexture2`、`$alphatest` 默认 0.5、`$translucent`/`$additive`/`$alpha`、Unlit 不受光、水按 §1；与现有实现逐项对表，只改不一致的。
- **DA-3 静态道具**：烘焙顶点光 `pow(stored*2,2.2)`；无烘焙时退到环境立方体 + 太阳。本仓是否已读 prop 顶点光：**UNVERIFIED**，先查。
- **DA-4 人物/武器**：环境立方体取叶子最近采样（×255）、太阳取 `light_environment`、见天射线判定；LT-2/LT-3/LT-4 在本档关闭（§5 裁决）。
- **DA-5 输出质量**：4×MSAA、各向异性 8、三线性、贴图上限 2048。MSAA 对帧率有影响，必须带 60/120 FPS 的同条件测量（`PROJECT-STATUS-2026-12-09.md` 帧间隔表）。
- **DA-6 默认翻转与重新基线**：默认画面一定会变，两族 pin（alpha/beta）必须带归因重钉；按规定先把对照图贴到对话里给所有者目视，全"是"才提交。

依赖：DA-0 → DA-1、DA-2、DA-3、DA-4 并行 → DA-5 → DA-6。

## 4. 验收
1. 每项：`da` 档读数与 `[DA]` 公式逐项对应的 trace + 固定 tick 像素断言 + 至少一个变异必红（如曝光 2.2→1.0、默认灰 0.35→0、见天判定恒真）。
2. `clean-matte` 与旧档作为对照档，各自 pin 不变。
3. 默认翻转（DA-6）必须走重钉 + 目视，不能静默改基线。

## 5. 所有者裁决（2026-12-09 16:37）
- **LT-2 世界光 / LT-3 lightwarp / LT-4 环境光提亮与平滑：在 DA 档中关闭，做纯 DA 效果。**
- 三项代码不删，仍可在 `clean-matte` 与 `default` 档使用（各自 pin 不变）。
- 对 DA-4 的影响：人物/武器只剩"环境立方体最近采样 ×255 + `light_environment` 太阳 × N·L × 见天"一条路径（`[DA] renderer.rs:142-153`、`map.rs:527-546`），不走 lightwarp 查表、不叠世界光、不做 `r_ambientboost`/`r_lightaverage`。
- 验收追加：DA 档 trace 必须显示三项均未生效（LT-2 `cap=0`、LT-3 lightwarp 关、LT-4 `arm=0`）；变异：在 DA 档强制打开任一项，DA 档像素断言必须变红。

## 6. 局限
- 未跑任何画面；"会变多少"没有像素读数。
- 本文件由总负责人写入工作树，未提交；需 F 纳入版本控制。
