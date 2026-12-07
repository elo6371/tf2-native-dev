# 参考实现库清单（强制优先对读）

本文件是"外部参考库"的唯一清单。**从 2026-11-21 起，本仓所有任务开工前先对读对应参考库**，交付里必须出现
"库 + 路径 + 文件 + 行号"以及它对应的本仓行号；没有对读的结论要显式写"未对读外部源码"。

## 0. 规则（violation = 退回）

1. 引用任何外部源码结论，必须写 **库 + 路径 + 文件 + 行号**，并指出它对应本仓哪一处（本仓文件 + 行号）。
2. 外部源码只能解释**语义**，不能证明"本仓现在是什么样"——本仓现状只认本仓行号与本仓文档里的字节读数。
3. 链接打不开、版本对不上（例如泄露源 branch 已删），就退回本仓 `docs/` 已有证据，并在交付里标注"未能对读外部源码"。
4. 外部库许可证与本仓不同，**一行代码都不许复制进来**；只许按语义重写。
5. 每个子任务的 prompt 里必须带上本文件路径，并要求在报告开头写"对读记录"小节。

## 0.1 游戏本体源码：对读顺序与许可边界（2026-11-22 增补）

项目定位：**仅供学习、准备开源**。开源的前提是仓里每一行都归本项目所有，所以本节比第 0 节第 4 条更严格。

| 顺序 | 库 | 用法 | 边界 |
|---|---|---|---|
| 1 | `ValveSoftware/source-sdk-2013` | **首选引用对象**。Valve 于 2025-02-18 把 TF2 客户端/服务端游戏代码并入 Source SDK，按非商业许可发布（teamfortress.com 公告与官方 wiki）。路径形如 `src/game/shared/tf/…`、`src/game/client/tf/…` | 可在文档里写库+路径+行号；代码仍不复制（本仓许可证与 SDK 许可证不同） |
| 2 | `OthmanAba/TeamFortress2` | **特别参考**：2020-04-22 泄露原版，最完整，适合核对官方 SDK 里缺的或改过的行为（路径形如 `tf2_src/game/…`） | 泄露代码**没有任何许可**。只读、只用于理解语义；**不复制、不改写成逐行对应的译文、不把文件或片段放进本仓、evidence/、docs/**。文档里只写"库 + 路径 + 行号 + 一句话语义"，并尽量同时给出第 1 行的对应位置；结论能在官方 SDK 里找到时，以官方 SDK 为引用 |
| 3 | `NicknineTheEagle/TF2-Base` | 旧版 TF2 移植到 SDK 2013 的结构参照 | 同第 1 行 |

**净室做法**（开源前必须满足）：先读外部实现 → 在 `docs/` 写出语义说明（输入、输出、边界条件、常量的来源）→ 只依据这份说明和本仓自己的读数写代码。提交说明里写"依据 docs/xxx.md 的语义说明实现"，而不是"参照 xxx.cpp"。

**未完成项与对读入口**（行号未对读，开工时补齐；路径以 SDK 为准，泄露版同名文件在 `tf2_src/game/` 下）：

| 本仓缺口 | 对读入口 | 本仓位置 |
|---|---|---|
| 玩家动画 9/12 路混合、aimmatrix（PROJECT-OVERVIEW §3.2） | `src/game/shared/tf/tf_playeranimstate.cpp`、`src/game/shared/multiplayer/multiplayer_animstate.cpp` | `native/src/main.cpp:481-505`（kIdleNeedles/kMovingNeedles） |
| N13 观察者方向（broadcaster / follow / select） | `src/game/client/hltvcamera.cpp`、`src/game/shared/shareddefs.h`（观察者模式枚举） | `placeSpectatorView native/src/main.cpp:1289` |
| N20 火焰 / 治疗束 / 流血 | `src/game/shared/tf/tf_weapon_flamethrower.cpp`、`src/game/shared/tf/tf_weapon_medigun.cpp`、`src/game/client/tf/c_tf_player.cpp`（流血粒子） | `native/src/pcf_operators.cpp`、`native/src/effects_timeline.cpp` |
| 武器本体锚点改 weapon_bone | `src/game/client/c_baseanimating.cpp`（attachment / bone merge） | `native/src/native_renderer_viewmodel.cpp:832-833` |

**本仓自身**：2026-11-22 起为 **GPL-3.0-only**（根目录 `LICENSE`、`THIRD-PARTY-NOTICES.md`）。GPL 不改变上表的边界：SDK 的非商业许可与 GPL 不兼容，泄露代码没有任何许可，所以两者都**不得以任何形式进入本仓**；本仓代码只能来自净室重写。

## 1. 游戏本体源码（语义基准）

| 参考库 | 星 | 说明 |
|---|---|---|
| [OthmanAba/TeamFortress2](https://github.com/OthmanAba/TeamFortress2) | 321 | 2020-04-22 泄露原版，最完整 |
| [sr2echa/TF2-Source-Code](https://github.com/sr2echa/TF2-Source-Code) | 80 | 同一份的镜像 |
| [lua9520/source-engine-2018-hl2_src](https://github.com/lua9520/source-engine-2018-hl2_src) | 324 | 2018 年版泄露 |
| [NicknineTheEagle/TF2-Base](https://github.com/NicknineTheEagle/TF2-Base) | 286 | **合法替代**：把老版 TF2 移植到官方开源的 `source-sdk-2013` 上 |
| [ValveSoftware/source-sdk-2013](https://github.com/ValveSoftware/source-sdk-2013) | 10140 | Valve 官方开源的同代 Source 引擎与游戏层代码（首选） |
| [ValveSoftware/Source-1-Games](https://github.com/ValveSoftware/Source-1-Games) | — | Source 1 各游戏的游戏层代码（按分支发布） |
| [ValveSoftware/halflife](https://github.com/ValveSoftware/halflife) | — | HL1 SDK，只作老式粒子/精灵对照 |

## 2. Demo 解析与播放（`.dem` 语义）

| 仓库 | 语言 | 说明 |
|---|---|---|
| [demostf/parser](https://github.com/demostf/parser) | Rust | 事实标准，demo.tf 官网在用 |
| [demostf/demo.js](https://github.com/demostf/demo.js) | TypeScript | 解析规范的另一份实现，适合对拍字段语义 |
| [PazerOP/DemoLib2](https://github.com/PazerOP/DemoLib2) | C++ | 完整重实现，最接近本仓技术栈 |
| [Nocrex/tf2-demo-player](https://github.com/Nocrex/tf2-demo-player) | Rust | 播放器语义 |
| [programmer1o1/demoscope](https://github.com/programmer1o1/demoscope) | Rust | 通用 demo 解析 + 3D 可视化 |
| [wombo14/tf2-demo-analyser](https://github.com/wombo14/tf2-demo-analyser) | Rust | **2026-11-21 新增**，`Nocrex/demo-analysis` 的分叉、基于 `MegaAntiCheat/analysis-template-rust`；**build-4 带 3D 玩家渲染**（release 资产 `Demo-Analysis-with-3D-Player.zip` 17.1 MB / `Demo-Analysis.exe` 20.8 MB，2026-11-11），是本仓"demo → 世界 + 玩家模型渲染"这条路径最直接的对读对象 |

## 3. BSP / 地图解析

| 仓库 | 语言 | 说明 |
|---|---|---|
| [Galaco/bsp](https://github.com/Galaco/bsp) | Go | 轻量 BSP 读取，适合核 lump 结构与边界 |
| [tasbox-org/source-parsers](https://github.com/tasbox-org/source-parsers) | C++ | 完整 Source 格式解析，含 BSP/VPK；**位移面（dispinfo/dispvert/power）对读首选** |
| [pySourceSDK/ValveBSP](https://github.com/pySourceSDK/ValveBSP) | Python | 便于快速比对某个 lump |

## 4. 物品 Schema / 本地化（HUD、装备显示）

| 仓库 | 说明 |
|---|---|
| [SteamTracking/GameTracking-TF2](https://github.com/SteamTracking/GameTracking-TF2) | 自动追踪每次更新，schema 与本地化字符串都在 |
| [tsuza/tf2-item-schema](https://github.com/tsuza/tf2-item-schema) | 持续更新的 item schema |

## 5. 任务 → 参考库（当前在办）

| 任务 | 对读哪个 | 具体读什么 |
|---|---|---|
| task-9 退化位移面 / 绕序 | `tasbox-org/source-parsers`、`Galaco/bsp`、`source-sdk-2013` | vbsp 侧位移三角形发射顺序与 `bumpbasis/bump_t` 约定；对照本仓 `native/src/bsp_map.cpp:1242-1300`（绕序决策）与 `:1435-1546`（cell 判据与回滚） |
| task-30 N17 相机/自身身体 | `source-sdk-2013`（`c_baseplayer`/camera）、`TF2-Base` | 第一人称相机偏移与"自身实体不进世界通道"的语义；对照本仓 `native/src/main.cpp:695-703`、`:1347-1348`、`:13072-13084`、`native/src/native_renderer_frame.cpp:607-617` |
| task-31 HUD 面板/文字 | `source-sdk-2013`（`vgui`、`hud`）、`SteamTracking/GameTracking-TF2` | `%token%` 展开与面板绘制语义；对照本仓 `native/src/main_hud.cpp`、`native/include/hud_import.h:168-226` |
| task-29 音频 | `source-sdk-2013`（`sound`、`snd_`） | 设备枚举/恢复语义；对照本仓音频层 |
| `.dem` 字段语义 | `demostf/parser`、`demostf/demo.js`、`DemoLib2` | tick 语义、`temp_entities`、`usercmd`、字符串表 |
| 3D 玩家/世界一致性 | `wombo14/tf2-demo-analyser`（build-4 的 3D 模式） | demo 驱动世界 + 玩家模型的取景/骨骼/相机约定 |

## 6. 本仓证据文件（外部库之外的第二顺位）

- `docs/WORLD-HOLES-2026-11-17.md`、`docs/WORLD-DISP-PARAM-2026-11-17.md`：世界洞/位移面历史读数（**旧 pin 已过期，读数必须重测**）
- `docs/N17-SESSION-REPORT-2026-11-17.md`、`.scratch/n30-diag/report.md`：N17 相机与目视缺陷归因
- `.scratch/hudfix/FINDINGS.md`：HUD 面板/minimap 实证
- `analysis/rule-decision.txt`、`analysis/first-hit-oracle.txt`：绕序规则的 oracle 推导

## 7. 非TF2专属候选参考库（2026-12-07新增，仅web检索元数据，尚未对读，不适用第0节"对读"规则）

**重要声明**：本节与第0-6节性质不同——第0-6节的每一条都已实际对读过源码并给出行号对应关系；本节只是通过网络检索拿到的候选仓库列表（标题+简介），**没有任何一条被实际打开读过代码**，因此不能按"库+路径+文件+行号"的格式引用，也不能用来支撑任何"本仓该怎么改"的结论。用途仅是：当某个任务方向（高斯模糊、Win32自绘UI、MDL/VPK解析）需要外部实现参考时，**先从这张清单挑候选，再按第0节规则实际对读**，而不是从零找。挑选后必须补齐许可证条款核实（本节列的许可证信息全部来自检索摘要，未核实官方声明原文）。

| 方向 | 仓库 | 语言 | 检索到的信息 | 可能用于 |
|---|---|---|---|---|
| D3D11高斯模糊 | [o-l-l-i/GaussianBlurGroupShared](https://github.com/o-l-l-i/GaussianBlurGroupShared) | HLSL compute shader | 用groupshared内存实现的高斯模糊 compute shader，直接是HLSL，D3D可用 | 任务21（小地图打开时全屏高斯模糊） |
| D3D11模糊+自绘UI（强相关） | [Disyamee/GlassUI](https://github.com/Disyamee/GlassUI) | C++/HLSL | ImGui+D3D11磨砂玻璃UI主题，多头Kawase blur实时模糊背后场景，单个Win32窗口 | 任务21（模糊算法与"覆盖屏幕"合成方式）+ 任务16（Direct2D自绘UI方向的架构参考，尽管它用ImGui不是D2D，但Win32+D3D11+半透明面板的整体架构可对读） |
| D3D11模糊+自绘UI | [zazzdepzai/liquidDX11](https://github.com/zazzdepzai/liquidDX11) | C++/HLSL | Win32+D3D11+DXGI桌面复制+HLSL做无边框窗口玻璃效果 | 同上，备选 |
| 模糊算法语义参考（非代码仓，是技术文章） | [lisyarus compute-blur blog](https://lisyarus.github.io/blog/posts/compute-blur.html) | — | 讲解compute shader高斯模糊原理 | 理解算法用，不涉及许可证问题 |
| 多通道盒式模糊近似高斯（算法语义） | [gpuweb/gpuweb discussion #2509](https://github.com/gpuweb/gpuweb/discussions/2509) | — | 3次水平+3次垂直盒式模糊近似高斯模糊，比真高斯更省 | 高斯模糊若性能吃紧可考虑换成这个近似算法 |
| Valve模型/包格式解析 | [TAServers/MDLParser](https://github.com/TAServers/MDLParser)（已并入 [TAServers/source-parsers](https://github.com/TAServers/source-parsers) monorepo） | C++ | 现代化MDL格式解析库 | 可与本仓自己的model_loader.cpp/entity_model.cpp交叉核对，不确定与现有文档第3节"tasbox-org/source-parsers"是否同一项目或不同组织，需要核实后再引用 |
| Valve包格式解析 | [TAServers/VPKParser](https://github.com/TAServers/VPKParser)（同样已并入上面的monorepo） | C++ | VPK格式解析库 | 同上 |
| VTF/VMT纹理格式 | VTFLib（检索片段标注LGPL） | C/C++ | 读写VTF/VMT图像格式的库 | 若本仓自己的VTF解码有疑似bug，可对读交叉核对；LGPL需要单独确认是否可作为"理解语义"对读对象（本仓GPL-3.0-only，LGPL库作为参考读不复制代码应该没问题，但需要F/用户确认后再正式写入对读记录） |
| Dear ImGui官方D3D11+Win32后端 | [ocornut/imgui backends/imgui_impl_dx11.cpp](https://github.com/ocornut/imgui/blob/master/backends/imgui_impl_dx11.cpp) | C++ | ImGui官方维护的D3D11渲染后端+Win32消息泵接入代码 | 若未来评估要不要用ImGui做开发期调试面板（不是最终产品UI），这是最权威的接入范例；MIT许可（众所周知但本次未核实原始LICENSE文件） |
| TF2 demo解析（Rust，与已有demostf/parser同源） | [hydrogen-mvm/demostf-parser](https://github.com/hydrogen-mvm/demostf-parser) | Rust | demostf/parser的一个fork/镜像，含detailed_summary参数的计分板输出 | 可能是demostf/parser的过时或定制fork，与文档第2节已收录的demostf/parser需要核实是否有价值差异 |

**候选清单的使用规则**：
1. 真正要对读某一条之前，先确认仓库还在线、许可证条款原文、以及它是否真的是检索摘要描述的那个项目（标题相近的仓库很多，比如"TAServers"和已收录的"tasbox-org"容易混淆，需要先确认是否同一组织/项目再决定要不要重新对读）。
2. 对读后按第0节规则把结论写回本文档第0-6节（库+路径+文件+行号+语义），本节对应行从候选表里删除或标注"已转正到第N节"。
3. 本节是活页，后续发现新候选可以继续加，但加入时同样要标注"未对读"状态，不能跳过这个标注直接当作已验证的参考。
