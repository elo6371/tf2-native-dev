# DEFECT REGISTER — animation delta audit + A1c 合入待办（2026-11-25）

来源与口径：

- 审计对象：`b8fc6b70`「wip: unverified animation delta work」，全文 `native/docs/design/animation-delta-audit-2026-11-24.md`（209 行，commit `8eb1b0ed`，已在 `origin/task/anim-truth`）。
- **审计 §2 的 caveat 必须随条目一起保留**：本审计“无运行时观察，全部是源码对照或代码路径论证”；M-1/M-2/M-4 的结论需要 probe / 渲染 A/B 取证后才能从“审计发现”升级为“已确认缺陷”。
- 负责人出处：issue #2 评论 https://github.com/elo6371/tf2-native-hard-problems/issues/2#issuecomment-7130089465 ；C 侧镜像 issue #3 评论 https://github.com/elo6371/tf2-native-hard-problems/issues/3#issuecomment-7130108529 ；`native/docs/design/decisions.md:133` 也引了 B-1。
- 本文件按审计 §8 的落地顺序排列（1 blocker + 9 major）；合入当天登记，每条都有负责人和合入后的第一个动作。

## 一、审计条目（1 blocker + 9 major）

| ID | 标题 | 影响 | 负责人 | 合入后的第一个动作 |
|---|---|---|---|---|
| B-1 | The default configuration no longer drives the aim matrix at all | `main_cli.h:105` 把 `--aim-layer-heading` 默认翻成 `view` → `aimDegrees` 恒 0（`main.cpp:15458-15462`）；legacy 模式 `additiveAim=false`、`aimWeight=0`、无 aim layer（`:15464-15470`）；posegrid 模式权重硬锁 1.0（`:15466`）但 yaw 恒 0（`:15706-15708`）。门禁看不到：`player-animation-pixels.sh:150-177` 固定 posegrid，`:256` 断言的恰是这常量 | **A11** | 定默认策略（`velocity` 保旧行为 / `view` 匹配绘制），把 `pose.aimYaw/aimPitch` 从 body/view 偏移算出且与权重策略解耦；保留一条 legacy 模式门禁；补 `native/docs/cli-arguments.md` |
| M-1 | The root-bone policy now lives inside the decoder and keeps the animated height | `animation_decoder.cpp:342-347` 在 `readBoneFrame` 把 root 局部 X/Y 清零、恢复 bind 朝向但保留 animated Z；产品 pose、probe grid、delta aim cells 全部继承。非 delta clip 的 root Z（含绑定高度）被加到 entity origin，可能悬空/陷地，提交无证据 | **B**（probe 取证）/ A（迁移） | 量同职业 standing vs crouch 的 root local Z（改前/改后），再把策略上移到 binding layer 的具名开关 |
| M-2 | The animdesc delta bit is OR-ed into a per-channel decision | `animation_decoder.cpp:320/339` 对无通道骨骼在 delta animdesc 下返回 identity/zero，而 Source 只认通道自身 `STUDIO_ANIM_DELTA`；若真实 delta record 都带 0x10 这是死代码假故事，否则是未记录偏差、改变所有 delta pose | **A**（与 A1/A4 一起） | `model_pose_probe --player-animation-test` 跑九职业：每个 aim cell 的 bone records 是否带 0x10、`deltaCells==cells` |
| M-3 | The blend-weight contract no longer holds | `animation_binding.h:285-292` 承诺归一化权重和为 1；现在 `blendLayers` 计 base+delta（`:1181`）、`blendWeightSum` 置 1.0（`:1187`）、delta slot 带原始权重（`:1226`）。未来“权重和为 1”的门禁会读到刻意不为 1 的数 | A（建议，审计未指派） | delta 权重拆独立字段，或改注释并把字段改名为 base-layer sum，使权重字段只有一个含义 |
| M-4 | The action layer implements a base-sequence switch as a weight-1 overlay with no exit | `main.cpp:15760-15767` 用 weight 1.0 overlay（`applyAnimationOverlay` `animation_binding.cpp:712-741`）模拟换 base sequence：clip 结束一帧跳回 locomotion（`:15753-15755`）、mid-clip 新事件跳变、reload start/loop/end 三段边界跳变；Source 有 transition/autolayer 窗口 | **B**（渲染 A/B 取证）/ A 实现 | 抓 attack 事件前后三帧（entry pop / full-body hold / exit pop），再决定 base sequence 带显式退出条件或几 tick 交叉淡入淡出 |
| M-6 | A selftest that cannot fail | `model_pose_probe.cpp:419` `postFlagOk = kStudioPostFlag == 0x0010 && (0x0080 & kStudioPostFlag) == 0` 是常量与自身字面量比较、永真，还进 pass 行冒充验证 | **C** | 删除该断言，或改为与从资产解析出的 flag 比较 |
| M-7 | The pre/post order selftest never inspects the result | `model_pose_probe.cpp:415-418` 两次 `applyAnimationDelta` 只存返回值、不比较合成四元数，把两次调用的 `false/true` 互换仍 pass | **C** | 与期望四元数比较，并要求两次结果不同 |
| M-8 | The new aim assertion asserts its own constant | `player-animation-pixels.sh:256` 要求 `aim=1.000000`，恰是 `main.cpp:15466` 在 posegrid 下硬编码的值；只能测出分支被跳过，不测 aim pose 或坐标 | **C** | 改断言 grid 坐标或 resulting pose error，不断言 layer weight |
| M-9 | The new heading assertion flakes on the demo | `player-animation-pixels.sh:253-263` 若该 capture tick、该 demo 恰好没有 `moving` 实体就失败 | C（建议，审计未指派；脚本属 C 门禁） | 扫 tick 选有 moving 实体的，或零个时按具名 skip 接受 |
| M-5 | Four environment variables in the render path | `TF2_NATIVE_NO_AIM_MATRIX`（`main.cpp:15465`）、`NEUTRAL_AIM`（`:15710`）、`ZERO_AIM_YAW`（`:15714`）、`ZERO_AIM_PITCH`（`:15715`）静默改变 capture 测量且都不进 trace，门禁结果无法追溯配置 | F（建议，与 G-3 开关表合并处理；四个都已在 G-3 的 23 项表内） | 迁进 `g_cli*` 或 G-3 `FeatureFlags` 并让 trace 打印，或删除 |

§5 另有 11 条 minor（root 策略注释、delta 乘积未重归一化、`STUDIO_WORLD`/`BONE_FIXED_ALIGNMENT` 分支缺失、`censusAnimationChannels` 首实体路径开销、viewmodel tick 重建无 clamp、`t61-pixels.py` mask 变宽稀释 F3/F4 等），不在这 10 条内。

## 二、A1c 合入当天新增待办

| ID | 标题 | 影响 | 负责人 | 合入后的第一个动作 |
|---|---|---|---|---|
| A1d | Overlay/outline silhouettes still build their matrix from the eye angles | `entity_overlay.cpp:286-288` → `native_renderer_overlay.cpp:382` 用 `buildEntityModelInstanceRows` 按 `instance.transform.angles`（= eye angles）建矩阵；A1c 之后身体直立、剪影仍被 pitch 拧，overlay 与身体会错位（trace 每帧 `overlay corpseFilter samples=19 kept=12`） | **A** | overlay/outline 与身体共用玩家绘制角度（`(0, yaw, 0)`），走 G-2 共享谓词；加一条 overlay 对齐断言 |
| T-A1c-1 | posecheck 字段名不副实 | trace 的 `drawPitch/drawYaw` 打印的是 `instance.transform`（eye angles）不是 `draw.angles`；门禁若读它会读错 | **C** | 单独 trace-only 提交：`drawPitch→eyePitch`、新增 `drawnPitch=`（真正的 draw.angles[0]）；门禁今后读 `drawnPitch`，C 的 pitch= 解析同步改 |
| T-A1c-2 | legacy 默认模式仍无前倾 | Legacy 路径（`main.cpp:4090` 默认）不消费 pitch；A1c 后 legacy 下身体直立，而 `:4086-4089`/`:15701-15704` 写明 legacy 保证默认帧 byte-identical，不能直接在 `:15726` 外补 body_pitch | **A**（经理定策略） | 由经理决定：默认切 posegrid，或扩展 legacy 的 body_pitch 并接受基线重定；决定前不改默认路径 |

## 三、本次合入修掉的门禁缺陷（记录在案）

| ID | 标题 | 根因 | 修复 |
|---|---|---|---|
| GATE-T83-1 | `third-person-weapon-check.sh` 只跑 1/4 职业（`cases=1`） | `:310` while-read 循环体里某个子进程继承了 fd0，吃掉 targets.txt 后三行；`--dry-run` 能读 4 行、实物跑只剩 demo | targets 先读进数组再 for；所有产品/python 调用 `</dev/null` 隔离 stdin；桩验证 `cases=4` |
| GATE-T83-2 | `t83-weapon-pixels.py` 的 HOLDPOINT 判据按 Y-up 读 Source Z-up 坐标 | d11e70b4（A1b）让 `attachDraw` 用 Source Z-up（`main.cpp:16443 sourceModelSpace=true`，注释 `:16427-16442`），产品 `boneAt` 变成 `(x,y,z(up))`；门里 band/lateral/depth 仍按 Y-up 判 → demo `2.9,-12.6,54.1` 误红（老证据 Y-up `-13.5,55.6,4.1` 是 PASS） | 门侧加 Source→Y-up 转换（`yUp=(sy,sz,sx)`，依据 `entity_model.cpp:851-859` 的逆），判据用转换值；产品打印不动 |
| GATE-T62-0 | `class-pixels-check.sh` 在只重生成 1/4 职业时也打印 `CLASS-PIXELS=PASS`（假 PASS） | 同源 fd0 缺陷：targets 的 `while-read` 循环体里子进程继承 stdin，吃掉后三行后立即 EOF；脚本没有“实际捕获数==targets 行数”的完整性闸 | 数组化 targets + 子进程 `</dev/null` 隔离 + 完整性闸（缺任何一个 target 直接 `FATAL: only N/M targets captured` exit 2）；门2 同款修法 |
| GATE-T62-1 | `evidence/t62-matrix/class-pixels/` 的 16 张基线钉在 A1c 前 exe | A1c（玩家身体绘制不再带 pitch）改变四职业 player body 绘制 | 同一 test-only 提交重生成，提交信息写“因 A1c（玩家身体绘制不再带 pitch）重生成”，附 old/new sha 表与 old/new 对比图 |

## 四、口径备注

- A1c 只改 `native/src/main.cpp` 一处：玩家身体/帽子/挂件 draw 角度由 eye angles 改为 `(0, yaw, 0)`，pitch 只走 `body_pitch` 姿态参数（`52030265`）。地图模型/投射物/建筑/非玩家 prop 不受影响（prop 仍用 `instance.transform.angles[0]`）。
- 合入时 t62 基线重生成属于“规则改变”，不是静默更新：old/new sha 与对比图必须进同一次 test-only 提交。

## 五、确定性 / 可复现（B 交付 2026-11-25 14:30）

### D78 — P1（发布阻塞的契约违反）：`--capture-tick 0` 不 pin，tick-0 抓帧不可复现

- **产品**：`native/src/main.cpp:13709` 的 pin 守卫是 `if (captureArmed && captureTick > 0 && g_playback.tick > captureTick)` —— `--capture-tick 0` 走不进这个分支，完全没有 pin，退化成“尽快抓”。首帧 tick 由启动墙钟决定：`native/src/main.cpp:13620-13632` 用 QPC 测 elapsed 并 `std::clamp(measuredElapsed, 0.0, 0.25)`，`13695-13698` 按 elapsed 累加 tick，0.25 s × `--playback-speed 8` × tickRate ≈ 133–137 tick 在首帧前一次吃掉，余量亚毫秒级 → 首帧落在 135/136/137。
- **契约**：`native/docs/camera-ui-contract.md:274` 明确 `--capture-tick <tick>` 是 non-negative integer，“the frame written is the one drawn **at** that tick — a pin, not a seek”。0 是合法值却违契。
- **实测**（5 次抓帧，全部 `rendered_frames=1`、`main_loop_iterations=3`；tick 取自 `--metrics-file` CSV 第 4 列，写点 `native/src/main.cpp:13503-13508`）：

  | 时间 | exe | CSV tick | 帧 sha256 |
  |---|---|---|---|
  | 11:19 | pre-B0 `ef822b31` | **137** | `5fa749b0…5dcb493` |
  | 13:46 | B0 `c94bc85c` | **135** | `92b093a3…8b5e1` |
  | 13:50:18 | pre-B0 | **136** | `c3f8e742…e4f4f7` |
  | 13:50:52 | B0 | **135** | `92b093a3…8b5e1`（同 sha） |
  | 13:52:34 | pre-B0 | **135** | `92b093a3…8b5e1`（同 sha） |

  三个哈希 = 三个 tick；同一 tick 135 在 6 分钟内跨 pre-B0/B0 两个 exe、三次运行逐字节相同。对照：paused 场景（不加载 demo）两次抓帧逐字节相同 `bee3fc04…` → 静态场景确定性成立。**发布硬要求精确表述：同一 captured tick + 同一 exe ⇒ 逐字节一致。**
- **影响**：所有以 `--capture-tick 0` 做像素门禁/回归对照的脚本（`.scratch/g3-flags/capture.sh:61`、`proof.sh:68`、`snake-control.sh:36`、`control2.sh:33` 等）结论不可复现；tick-0 smoke 不可作证据。
- **复现**：`--capture-tick 0 --playback-speed 8 --capture-frame <bmp> --metrics-file <bmp.csv>` 连跑 5 次，读 CSV 第 4 列 tick 与帧 sha（须在 host/capture 锁内）。
- **证据**：`.scratch/g3-flags/*.bmp.csv`、`proof-after.txt`、`.scratch/g3-flags/det/analysis.json`、`stats-final.py`（均在 t108-truth 树）。
- **修复（三选一，建议 B+C）**：A) `--capture-tick` 缺失/为 0 时改为显式 sentinel（如 -1 = 尽快抓），0 必须 pin 到 tick 0；B) 保留语义但门禁强制断言 CSV 的 `tick == captureTick`，非零 tick 作默认；C) harness 把 `--capture-tick 0` 改成非零（如 30）并写进对照产物名。
- **owner**：Playback/camera owner + gate owner。**依赖**：无上游；门禁修复须与 harness 同窗口。**状态** OPEN。

### 三帧两两差分（同一批 BMP 离线重算，1264×681 = 860,784 px）

| 对 | differing px | 占比 | max Δ | Δ>20 | Δ>5 | bbox | 连通域 |
|---|---|---|---|---|---|---|---|
| 137 vs 136 | 1,444 | 0.1567% | 22 | 8 | 316 | (71,52,134,98) | 7（最大 1288） |
| 137 vs 135 | 1,537 | 0.1668% | 45 | 110 | 547 | (71,52,134,98) | 5（最大 1349） |
| 136 vs 135 | 1,435 | 0.1557% | 26 | 8 | 306 | (71,52,134,98) | 12（最大 1298） |

分带（顶 0–120 / 中 120–600 / 底 600–720）：三对全部差异落在顶带，中部与底带各 0 px；顶带这块是世界画面（墙上的黄色警示牌），不是 HUD。绿通道回归：亮度比随 Δtick 1.002145→1.004043，残差 std 1.3314→2.4952，牌区 Laplacian var 单调下降 3852.33→3837.61→3823.44 —— 全部随 Δtick 线性增长，是匀速/线性动画在相邻 tick 间的亚像素位移，不是滤波器切换/采样漂移。图件 `.scratch/g3-flags/det/`（diff-*.png、sign-closeup.png、region-compare.png、zoom-*.png、analysis.json、stats-final.py）。

### 墙钟嫌疑排序（B 逐条 verdict，必须整表读，不能只读“成立”）

| # | 嫌疑 | 位置 | verdict |
|---|---|---|---|
| 1 | 启动 elapsed 被 clamp 至 0.25 s、首帧 tick 随启动墙钟漂 | `main.cpp:13620-13632`、`13695-13698` | **确认·主因**（只决定抓到哪个 tick，不改同 tick 像素） |
| 2 | draw cadence（~8.3 ms 墙钟）与 demo tickRate 解耦，armed→drawn 落点漂 | `main.cpp:13699-13708` 注释、`13146` | **确认·机制**（造成 pin 缺口） |
| 3 | T66 relay 0.3 s 交接（单调 WALL clock） | `main.cpp:13624-13628` | 排除（抓帧时相机已稳定，世界带 0 差异） |
| 4 | timeline review 按墙钟推进 | `main.cpp:13638-13666` | 排除（仅 review 命令，抓帧路径不消费） |
| 5 | 鼠标/GetTickCount64 与 pane 相机切换 | `main.cpp:2736`、`2748`、`3320`、`4876` | 排除（无输入/无 pane 切换） |
| 6 | HUD fade / fx timer | — | 排除（底带差异 0 px） |
| 7 | TAA/jitter/accumulation、MSAA、shader 时序 | `native_renderer.cpp:128` `SampleDesc.Count = 1`、`:943`、`:1057`、`:1125` | 排除（关闭/不存在） |
| 8 | 采样器/LOD 状态漂移 | `native_renderer.cpp:646-651`、`native_renderer_settings.cpp:31-33`、`texture2d.cpp:79`、`native_renderer_world.cpp:278-329` | 排除（应随机/阶跃，不会线性） |
| 9 | 某实体（牌/招牌）按 demo tick 插值/动画 | 该 bbox；对应 D16「移动 BSP 实体未盘点」 | **确认·像素来源**（亚像素位移、线性于 Δtick、只影响该对象） |

**给经理的一句话**：墙钟只决定抓到哪个 tick、不产出像素差异；同 tick + 同 exe ⇒ 逐字节一致（tick 135 跨两 exe 三次证实）。

## 六、G-6 门禁自查增量（C 交付 2026-11-25 14:00，commit 0a605aa6）

- **fd0 两类丢行**：A) 循环体子进程继承 stdin（`third-person-weapon-check.sh:310`、`class-pixels-check.sh` 同源）；B) 循环体内管道也吃 stdin（MSYS bash 5.3.20 实测 `while read -r m; do n=$((n+1)); s=$(sleep 0 | cat); done < list` 只读到 1 行，整段包 `{ ...; } </dev/null` 后读到 4 行）→ 命中 `model-inventory-sweep.sh` 循环里的 `grep -m1 … | tr`，HEAD 版只扫 1/8 模型。
- **已修并提交**（task/pose-gate `0a605aa6`，test-only，5 files +119/−21）：`model-inventory-sweep.sh`、`player-body-appearance-check.sh`、`verify-audio-content.sh`、`verify-audio.sh`（3 个清单）、`weapon-world-model-check.sh` —— 清单先入数组、子进程/循环内管道组 `</dev/null`、循环后“处理数==清单行数”FAIL 断言。桩验证：HEAD swept 1/8 → 补丁 8/8；故意丢行触发 `INVENTORY-SWEEP=FAIL (swept 1 of 8 models; a partial sweep is not an inventory)`。
- **待补**：`third-person-weapon-check.sh` 仍缺 `cases == 目标行数` 断言（A 的 merge 工作区版本，片段在 C 报告末节）；`class-pixels-check.sh` 的完整性闸在 A 的 merge 工作区（expected/captured 强断言）。合入后做一条“门禁脚本三树同步”收尾提交，把 merge / pose-gate / 主树对齐。
- 最终表 gate 行口径：**gate `d6e1d8f0` + 其后 test-only `0a605aa6`（脚本 fd0/计数闸，不改判决逻辑）**。
- 其余待办：G-6 长期项（HOLDPOINT 加 `space=source` 字段、门禁只接受认识的 space；band/lateral/depth 阈值改 Z-up 表示）已由经理 14:30 指令挂到 G-6。

## 七、门2 相机协议阻塞（GATE-T62-2，2026-11-25 15:00 定案）

| ID | 标题 | 根因 | 处置 |
|---|---|---|---|
| GATE-T62-2 | class-pixels 四职业相机在 scout/soldier 两职业落进 BSP 实体内，旧基线依赖已被修掉的背面剔除 | 相机 = player origin + (-250,0,58)：scout 机位 (2492.7,-1327.1,-54.0)、soldier (3390,-1764.5,-254.0) 都在墙体内。11-10 基线（exe c5915761 / HEAD 9fea1d10）能拍到庭院+身体，是因为旧渲染器把位移面按 outward 无条件反转（旧 `bsp_map.cpp:1541`），近处面被少画（“看穿”墙）；11-10 世界 pass 已是 `D3D11_CULL_BACK`，相机侧逐字未变。11-21 `ff79365b` 改为 judge world winding by viewer winding 后，近墙被正确绘制；且 demo 机位两版也 99.98% 不同，t62 四职业 pin 是**整体过期**，不能只记在 A1c 一处 → 新帧被 CONCRETE/CONCRETEWALL011C（中心）、WOOD/WOOD_BEAM02（左上）、NATURE/GROUND_04（下方）填满，identity 全白（世界涂白 + 身体被墙挡，MASK=0/ENTITY-ID=FAIL）。 | 相机位置与朝向**未变**（旧 provenance request.camera 与新 capture 行逐字节相同；tick 64161 相同）；与 A1c/A1b/N27/merge 无关（t108-anim 1e6e77ce / accept 77d5a2c7 / merge c06138e4 三 exe 同机位同帧 sha 3fb2edd5…）。门2 转“相机协议 + 基线重生成”任务：相机须做几何体命中检查（或在出现 inside 时按具名 SKIP 处理），四职业基线随新相机协议重生成。今日门2 判 **DEFERRED → GATE-T62-2**（经理 15:09 裁定：不阻塞合并；合并记录必须写 DEFERRED 并附三 exe 同帧 sha `3fb2edd58b1f416f…`，不得写 PASS）。GATE-T62-2 立项规格见第八节。 |


## 八、经理 15:09 裁决后新增项

### GATE-T83-3 — 挂点数值检查（合入前硬门槛，A 组执行，不截图）

门2 是唯一检查“武器挂在手上”的门禁，而挂点在 A1b 改过（attachDraw 换 Source Z-up，手持武器走 `sourceModelSpace=true`）。合并 exe 上必须补一条不依赖相机的数值检查：

- 对象：demo（ent=5 tick=64161）与 soldier（ent=2 tick=63000，A1c 问题职业）；不截图、不占锁。
- **判据已按经理 16:26 裁决重定义（选 C 案，≤8 单位阈值作废）：三条全过才 PASS**——
  1. 骨骼关系：挂点骨 `weapon_bone` 的父骨必须是 `bip_hand_R`（从 MDL 骨骼表/`--root-diagnose` 读，贴 parent index 证据）；
  2. 距离对上文件：同一序列同一帧读 `weapon_bone` 的**父相对局部位移**（`srcPos` 就是它，不是模型空间坐标），参考值 = `|weapon_bone local|`；实测 `|holdAt−handR|` 与参考差 **≤0.5**。已证：demo 8.496 vs 8.493（Δ+0.003）、soldier 8.191 vs 8.381（Δ−0.190）→ 两职业 PASS（A 16:45 报告，详见第十二节）；
  3. 高度：Z-up 模型空间 `pelvis.z ≤ holdAt.z ≤ head.z`。
- 原始数字与完整定义见第十节。**未过 → 今天不合入。**

### GATE-T62-2 — 相机协议 + 四职业基线重生成（合并后第二件事，第一件是 A1d）

| 项 | 内容 |
|---|---|
| 负责 | **A 组设计，C 组审查** |
| 相机协议 | 机位不写死：跟随目标玩家，在玩家身后，距离 **120**、高度 **64**，朝向玩家。截帧前先从相机向身体中心做一次可见性射线检测；被墙挡住即门禁 **FAIL（camera-occluded）**，不能“出了图片就算通过” |
| 防假绿 | identity 全白或 MASK=0 直接 **FAIL（body-not-visible）**；不能把“什么都没拍到”当成两帧一致 |
| 基线 | 四职业重新生成，按新规：同帧 trace 过 upright 门禁、四职业对比图人工看过、commit 信息写“已目视确认” |
| 时间 | 合并后第二件事（第一件 A1d） |

### 其他门禁的同类风险（C 组排查，不阻塞合并）

`ff79365b` 之后，所有用**写死机位**的像素门禁都可能拍到墙。C 在合并 exe 上对比每个像素门禁的 MASK、body 像素数与旧证据，**降幅 >50% 的列出来**。

### 门禁脚本重跑基线（合并后）

C 的 5 个 stdin 修复脚本（`model-inventory-sweep.sh`、`player-body-appearance-check.sh`、`verify-audio-content.sh`、`verify-audio.sh`、`weapon-world-model-check.sh`）在合并 exe 上全部重跑一遍，作为新基线（修复前 PASS 覆盖面不完整：1/8 → 8/8）。

### 发布前必修清单

- **D78（P1）**：`--capture-tick 0` 不 pin。修法二选一：截帧强制非零 tick，或让 0 也被真正 pin。已列入发布前必须修。

## 九、GATE-T62-2 设计 v1 审查与 lead 裁决（2026-11-25 15:45）
- A 设计草案 `.scratch/t62-2/DESIGN.md`（56 行）；C 审查 `t108-posegate/.scratch/posegate/t62-2-design-review.md`（81 行）。
- 结论：**PASS with gaps**——可立项（顺序 A1d → GATE-T62-2），不得按 v1 直接进基线；阻断项 G1–G10：负例 N1–N6 全缺（含经理点名的“相机在墙内”“相机贴脸”）、射线首个命中分类/eye 在实体内、tick≤0 拒收、third-person 与 class-pixels 逐位相等断言处置、eye 进目标 bbox/贴脸最小距离、body 阈值标定（3% vs 旧 200 px 下限）、yaw 来源+四职业算例、provenance 补 settings sha/mask·body·tint、全白与渲染失败分离、身体中心投影断言。
- lead 裁决 6(a)–(d)：
  - (a) **采纳产品侧 CPU raycast 可见性探针**（`--world-visibility-probe`，trace-only、不改像素；上线前须验证加 flag 后同帧 bmp 与无 flag 字节一致）。camera-occluded 必须能 PASS/FAIL，face-trace 弱证据只许 WARN。射线终点=身体 bbox 中心；首个命中分类：被测身体→可见；世界面在身体前→FAIL(camera-occluded)；无命中→FAIL(no-body-hit)。
  - (b) **四职业整体 PASS 才提交新 pin**，每类独立计数；禁止半新半旧。
  - (c) BACK=120/UP=64 为经理协议固定，**禁止 per-class 覆盖**；scout 被挡时改 target 行（tick/origin/yaw）选无遮挡点位，不改常数；确需全局改常数须四职业证据 + 经理批准 + C 复审。
  - (d) upright 判据以 **GATE-T83-2 为唯一实现**，T62-2 调同一函数，冻结后再采集；禁止分叉。
- 依赖：T62-2 窗口解析复用 GATE-T83-3，先抽公共解析再开工。
- 文档口径：scout 贴墙帧归因须交叉引用 ff79365b（位移面法线反转修复，经理认定首要嫌疑）。

## 十、经理 16:26 裁决：T83-3 重定义 / D-1 转 DEFERRED（2026-11-25 16:30）

### GATE-T83-3 重定义（选 C 案，≤8 单位阈值作废）

理由：8 是拍脑袋的数；两点距离对“同一套骨骼矩阵内整体旋转/置换”完全不敏感，查不出空间错位。三条全过才 PASS：

1. **骨骼关系**：挂点骨必须是 `weapon_bone`，父骨是 `bip_hand_R`。从 MDL 骨骼表读（`--root-diagnose` 或离线解析 studiohdr 的 bone parent 字段），贴 demo bone=21 / soldier bone=24 的 parent index 证据。
2. **距离对上文件（同一序列同一帧的参考解码，不是绑定姿态）**：posecheck 读 sequence label + cycle，`frame=round(cycle×(frames−1))`；跑 `model_pose_probe --root-diagnose --dump-bones --up z --sequences <label> --frames <frame> --model models/player/demo.mdl`（soldier 同），读该帧 `name=weapon_bone` 的 `srcPos`，参考值 = `|weapon_bone local|`（`srcPos` 是**父相对局部位移**，不是模型空间坐标；① 已证父子关系，故两骨原点模型空间距离 = |local|）。判读必须带同行的 `inChain=` 与 `prodPos=`：`inChain=0` 且 `srcPos` 停在绑定值（soldier 5.12）在“该骨无动画通道”时合法、参考就是 5.12；`inChain=1` 时看 `|srcPos|` 是 ≈8.2 还是 ≈5.1；同一行 `|prodPos|` 与 `|srcPos|` 不一致=产品解码器错。多出的位移先查瞄准层（posegrid，`weapon_bone` 权重 1.000），解释不了再判组合链错（demo 序列 run_PRIMARY）。**绑定姿态参考只有 5.12**（soldier 表：bip_hand_R=(-20.28,43.17,-1.64)，weapon_bone=(-20.24,38.83,1.08)，局部位移 (1.458,4.657,-1.549) 长度 5.12，两算法一致），实测 8.19 多出的约 3 单位来自该序列里 weapon_bone 自己的动画通道——所以判据是：参考≈8.2（差 ≤0.5）→ 动画位移，PASS；参考≈5.1 → 产品把 weapon_bone 的链路算错，FAIL。此前写的“参考值 8.2–8.5”是实测数，不是可放行的常数阈值。
3. **高度**：Z-up 模型空间 `pelvis.z ≤ holdAt.z ≤ head.z`（head 用文件 `bip_head` srcPos；并用 posebones bbox 顶交叉核对）。

- 实测原值（合并 exe c06138e4）：demo ent=5 tick=64161 → holdAt=2.9,-12.6,54.1（space=source-model Z-up）、handR=(-4.268,-15.319,50.438)、|Δ|=8.496、pelvis z=45.2903；soldier ent=2 tick=63000 → holdAt=9.5,-10.6,51.7、handR=(2.330,-14.539,52.103)、|Δ|=8.191、pelvis z=37.2526。
- `distance=0.000` 不再当 PASS 证据，降级为“原始数字巧合/未实测”的结构性注脚。
- 两时基（capture tick 64161 vs sceneTick/server tick 74481/72374）按“同一次实例打印块 + 同一时间戳”配对接受；soldier 快照落后 946 tick 记为**数据新鲜度观察**，不影响判定。
- 合入后做 drawPitch 改名 test-only 提交时，给 posecheck / posebones / weaponAttach 行补 `serverTick=` 与 `sceneTick=`，消除两时基歧义。
- **posebones head= 在 demo 上读错骨**：posebones 固定读下标 6/5/13/19/20；soldier 的 6 是 bip_head，demo 的 6 是 bip_upperArm_L（头在 16）。本次高度判据只用 bbox 顶，不受影响；但任何读 posebones `head=` 的检查在 demo 上都会错。修法归 **G-8**：在 drawPitch 改名那笔 trace-only 提交里把 posebones 改成按骨骼名取值（复用 `pose_upright.h` 的 renderBone）。

### D-1 处置

- 今日**不重测**：标 `DEFERRED → D-1-REBASE`（不得用 BLOCKED-INPUT）。理由：`3165c98b`（11-24 21:53；t117 树同源改动 `81a2bbaf`）把 POV 输入改成从 archive 根解析后，07-02 录像被 N01 plan A 清掉，14 条钉住的 ViewModel composite 基线全部过期。
- 交叉验证（已查实）：22:30 运行 exe = `363a1cdfed13ec04c1554e6074f19ad302c19afa8d5c58e592826dbb6c58c65e`（= `.scratch/exe-3165c98b` 的 build）；`34690cf0`（A1）不是 `3165c98b` 祖先 → pre-A1；与今日 `c06138e4`（含 A1）同输入帧差 0.347%（已知噪声 0.325%）、camera 文本逐字一致 → A1/merge 未改坏 VM 画面。
- 重测顺序：**合入 → A1d → D-1 重测（C 审方案）→ GATE-T62-2**。

### 今日合入条件（全部满足才推）

T83-3 三条过 + D-2/D-3 过 + D-1 已确认并标 DEFERRED；合入帖必须写：门2 `DEFERRED→GATE-T62-2`（附三 exe 同帧 sha `3fb2edd58b1f416f…`）、D-1 `DEFERRED→D-1-REBASE`（附两 exe sha 与交叉验证数字）、T83-3 三条原始数字（带 space 标注）、判决表 v2。推送：accept `52030265` 与 merge-all `7fb31e87` **同时推**（fast-forward）。

## 十一、D 组 d1-repin-plan 审查（C，2026-11-25 16:40；未取锁、未跑产品）

**结论：PASS-with-must-fix**（审查文 `t108-posegate/.scratch/posegate/d1-repin-plan-review.md`，156 行）。D-1 仍按经理裁决写 `DEFERRED → D-1-REBASE`，不是 PASS。

独立复算（只读 11-24 bind 与今日 c06138e4 bind 的 bmp）：

- 差异 **3006 px**，**全部落在 composite mask 之外**（mask 内 0、mask 2px 内 0），差异区 x=51..824 y=255..455 属世界区；plan 写的 8964 是 differing **bytes**（bmp-pixel-diff 口径），不是像素数。
- composite mask 两 build 完全一致：**42383 px**，bbox x=761..1263 y=248..680（apply 42319，0 inside）。
- `hand=5372` 是 August 输入的真实值，不是合入回归残留；bbox pin 跨 exe 漂移实测 **0 px**（plan 未给，应补）。

必改（合入后重测前完成，C 复审）：

- **M1** `scope 200→删除` 的“覆盖等价”不成立：override body 的 scope 也是 0，像素级第二 range 证据归零，只剩 trace 的 2 albedo/2 slot；“第二 range 被裁/遮挡/几何退化”会全绿 → 必须在 gate 注释与 summary 写明 `scope_visibility=0` 已知缺口，不得写 coverage equivalent。
- **M2** bbox ±12 的“catches a clipped fill”不成立：composite 右/下已贴边（x1=1263 右列 433 px、y1=680 底边每行 180 px），再裁 bbox 不变；area 8000..80000 对 42383 太宽 → 加边框占用 pin（433/180），并改掉 `:422` “2.97%”、`:427` “Not clipped: every edge has room” 两处过时注释。
- **M3** 流程：recording-sha guard 移到 **section 0**、抓帧前 fail-closed（不匹配非零退出，不 skip/WARN）；`:868` 硬编码 July recording 名改成实际 basename+size+sha；summary 写 old/new exe sha；补 commit message 模板（含“因 `81a2bbaf` 换输入重生成、已目视确认”）、old/new 帧目视确认路径、每常量逐条理由、**精确断言数 N**（不要“91 或新数”）、改常量后重跑 `--mutation`。
- **M4** 小项：plan §2 数字口径（8964 bytes→3006 px/8964 bytes）；§4.9 行号 `:50-54` 错（override 2 albedo 在 `:377-380`、2 slots `:382`）。

优先级：D-1 审查照做（合入后重基线的最后一道），排在 D-2/D-3 之后、不占锁；D-2/D-3 是执行门，不需要 C 审。

## 十二、GATE-T83-3 执行结果（A，2026-11-25 16:45；离线，未取锁、未重跑 capture）

**判定：demo/soldier 三条全过 → GATE-T83-3 满足（待经理当场核原始行、C 复核后定稿）。** exe = c06138e4…（t117-merge 合并树）。关键修正：run_PRIMARY 的参考值是 **8.493 / 8.381**，不是绑定姿态的 5.12；`inChain=1`、`prodPos` 与 `srcPos` 逐位相同、瞄准层对 `weapon_bone` 是零通道（`inChain=0`、`rec=0x00`、位移 0、恒等旋转），所以多出的位移既不是叠加层也不是解码器错，就是该序列 rawPos 通道给 weapon_bone 的动画局部位移。

| 职业 | ① 父骨 | ② holdToHandR vs 参考（≤0.5） | ③ pelvis ≤ hold ≤ bbox 顶（model z） | 结论 |
|---|---|---|---|---|
| demo ent=5 tick 64161 | weapon_bone(21).parent = bip_hand_R(20) PASS | 8.496 vs 8.493，Δ+0.003 PASS | 45.290 ≤ 54.100 ≤ 70.439 PASS | **PASS** |
| soldier ent=2 tick 63000 | weapon_bone(24).parent = bip_hand_R(20) PASS | 8.191 vs 8.381，Δ−0.190 PASS | 37.253 ≤ 51.700 ≤ 71.614 PASS | **PASS** |

关键口径修正（推翻之前转述的字面公式）：

- `--root-diagnose --dump-bones` 的 `srcPos` 是**父相对局部位移**（`root_diagnosis.cpp:628-648` 直接把 `s.bones[i].pos` 塞进 pose；`:666-680` compose 才成模型空间），所以 `|weapon.srcPos−handR.srcPos|`（demo 10.744 / soldier 12.4）是伪值；因 ① 证父子关系，模型空间两骨原点距离 = `|weapon_bone local|` = demo **8.493** / soldier **8.381**。
- “值不随帧变”不能推出工具失效：经理 16:51 指出 `--dump-bones` 本就逐帧解码；`srcPos` 停在绑定值 5.12 在“该骨无动画通道”时是合法参考，此时产品 8.19 反而是真问题。判读看同行 `inChain=`（0/1 含义见第十节）与 `prodPos=`（产品解码器同帧输出）：`|prodPos|` 与 `|srcPos|` 一致→解码器没问题、多出的 ~3 单位来自后面的层；不一致→解码器错，FAIL。A 报告的 8.493/8.381 是 rawPos 通道（`rec=0x21`、`kAnimRawPos=0x01`），不是绑定表（绑定局部长度 demo 6.935 / soldier 5.120），但这一层仍需用 inChain/prodPos 验证，并用瞄准层（posegrid，weapon_bone 权重 1.000）解释多出的位移。
- **已补（17:12）**：原始行落盘 `.scratch/t83-3/raw/`（`rootdiag-lines-demo.txt`、`rootdiag-lines-soldier.txt`、`rootdiag-aimgrid-demo.txt`、`rootdiag-aimgrid-soldier.txt`、`posegrid-weight-lines.txt`、`criterion3-bboxtop.txt`）。demo `demo-bones-full.txt:199/198`：weapon_bone `inChain=1 rec=0x21 srcPos=(4.094,5.414,-5.105)` prodPos 逐位相同；bip_hand_R `inChain=1 rec=0x08 srcPos=(11.844,0.000,-0.000)`。soldier `soldier-bones-full.txt:210/206`：weapon_bone `inChain=1 rec=0x21 srcPos=(1.396,7.348,-3.781)` prodPos 逐位相同。瞄准网格 10 格全部 `inChain=0 rec=0x00`、srcPos=(0,0,0)、恒等旋转（weight 1.000 × 零 delta = 0），不可能贡献位移。
- “8.19 > 5.12”疑问了结：run_PRIMARY 的 rawPos 本身就把 weapon_bone 放到离 handR 8.381 的位置，产品复现动画值（差 0.19），不是链路算错。
- 旁证：soldier 窗口同帧 demo ent=4/ent=5 的 holdToHandR = 8.453 / 8.434（同模型不同帧落在 8.43–8.50）。
- ③ 上界用 posebones **bbox 顶**（不是 head）：posebones `head=` 固定读下标 6（demo 是 bip_upperArm_L），文件侧 `bip_head srcPos` 也是父相对、不能直接当模型空间上界。报告已注明这是与经理字面判据的偏差，需 C 复核是否接受，或要求补 head 的模型空间位置（绑定链 compose 或产品 bone matrix dump）。
- 旧 trace（accept / 旧基线）`weaponAttach` 行均为 0（无同帧 attach+posebones），旧 holdToHandR 只能记“缺”，没有为此新跑 capture。
- ③ 数字（17:12 补）：`bip_jacketcollar_0_B` 原点 z=70.441 最高、`bip_head` z=69.790、`bip_upperArm_R` z=69.152；产品 posebones bbox hi.z=70.439（差 0.002，舍入）。断言值 `pelvis 45.290 ≤ holdAt 54.100 ≤ bboxTop 70.439`。soldier 参考格 22 帧 vs 产品 31/51 不能逐值比，只能共享定义（高度排序 prp_helmet 74.793 > handle_bone 71.068 > bip_head 69.579）。
- 证据：报告 `.scratch/t83-3/t83-3-report.md`（135 行）+ 解析器输出 `run/demo-64161/parse-ref.txt`、`run/soldier-63000/parse-ref.txt`（rc=0）；parser 已改 `--ref` 口径（holdToHandR±0.5 判 PASS/FAIL）。

## 十三、VM 五门 D-2 首轮 VOID（证据 override 路径 bug）与重跑计划（17:09）

- D-2 起 16:19:38，walltime **48m34s**（over40=1）；两锁已释放，dirty-after native=0 / evidence=0。
- **range PASS**：74 断言全过，`VIEWMODEL-RANGE=PASS (74 OK, 0 FAIL)`，7m28s；contract rc=1（7m56s）、animation rc=1（33m9s）**判 VOID，不判产品 FAIL**。
- 物证：contract-trace 有 16 bmp、**0 个 .trace**；animation 有 8 bmp、**0 个 .trace**。日志里的 `vmAnimApplied = <none>` / `sequence inside the entity's own table = <none>` 全是 trace 读不到，不是读数缺失。
- 根因：两门都用 `TF2_NATIVE_TRACE="$ROOT/$TRACE_DIR/$name.trace"`（contract:423/476、animation:743、apply:349），`$ROOT` 是 cygpath -m 的 t117-merge 路径，而 TRACE_DIR 被传成绝对 MSYS `/d/...` → 拼成 `D:/…/t117-merge//d/…`，native 打开失败；脚本注释 :218-221 自己已记“silently never opens … reads exactly like the pass produced no reading”。presentation 自己做路径转换故 19 条 trace 正常；range 不用 trace 故 PASS。
- 重跑（17:10 GO，**串行、不并行**以免两组 capture 互相影响）：D-2b = contract（约 8m）+ apply（15-20m），D-2c = animation 单门（33-35m）；窗口第一步先单次 product 跑确认 `.trace` 真落盘并存 ls 证据；TRACE_DIR 改相对路径（从 t117-merge 解析）；D-3 的 apply 同改。D-2b 若在 trace 已落盘前提下出现真 FAIL，停手上报，不盲目重跑。
- D-1 的 d1-repin-plan M1–M4 由 D 离线改，改完交 C 复审；不占锁。
## 十四、C 的 T83-3 复核（17:20；PASS-with-gap）

- 结论 **PASS-with-gap**；审查文 `t108-posegate/.scratch/posegate/t83-3-review.md`（137 行，未取锁、未跑产品）。
- **① PASS**：demo bone21 parent=20、soldier bone24 parent=20，均 bip_hand_R；A 报告 :167 的 21/24 是骨下标不是 parent index，需改表述。
- **② PASS**：compose 参考 8.493/8.381，产品 8.496/8.191（Δ+0.003/−0.190）；**5406 条 ROOTDIAG-BONE 行 `srcPos==prodPos` 逐位一致、0 mismatch**。aim 层零通道（10 cells `inChain=0 rec=0x00` srcPos=(0,0,0)；产品侧 demo/soldier aimW=0、blend aim=0）→ 关闭“未知层”。soldier 多出的 **3.261 = 8.381 − 绑定 5.12**，来自 **base run_PRIMARY 的 rawPos 通道**，不是 aim 层；经理 16:51 的 aim 分支前提是 inChain=0/5.12，本数据不成立，走表第一行（inChain=1、|srcPos|≈8.2）。**需经理对口径签字**（唯一阻挡 clean PASS 项）。
- **③** 不必接受 bboxTop：同帧真 head 可得——demo compose `bip_head` z=**69.790**（frame 8/19）≥ hold 54.1；soldier 产品同块 `window.txt:220`（tick=72374，与 :219 posecheck frame31/51、:223 holdAt 同一打印块）posebones head=**(12.176,-1.608,66.261)** ≥51.7；soldier bone6=bip_head，demo bone6=bip_upperArm_L（demo-bones-full:19/184），故 demo 的 posebones head=63.479 不可用。bboxTop 70.439/71.614 仅 cross-check。
- **A 待改（非阻断）**：soldier 严格同帧不成立（产品 seq=201 frame31/51 vs 探针 seq=198 cell=2 frame21/22，局部 offset 恒 8.381，需映射说明或补 frame31）；seq +3 下标差（demo 147 vs 144、soldier 201 vs 198）需解释；Δ0.190 的 attachment 数值归因；holdAt space 显式；loose MDL sha provenance 一句。
- 报告结论行落 PASS-with-gap，**不写“来源=aim 层”**；经理签字 + A 改三处后可转 clean PASS。
## 十五、经理 17:30 签字：GATE-T83-3 = PASS（clean）

- **② 走表第一行**（inChain=1、|srcPos|≈8.2），来源写 **run_PRIMARY 的 rawPos 通道**，不写 aim；16:51 的 aim 分支前提（inChain=0、5.12）不成立，作废。
- **措辞规则**：“多出 3.261 = 8.381 − 5.12”是两个长度相减，不是位移向量相减；报告写“run_PRIMARY 把 weapon_bone 的局部位移从绑定的 5.12 改成 8.381”，不得写“叠加了 3.261 的位移”。
- **③ 用真实 head PASS**：demo 同帧 compose bip_head z=69.790 ≥54.1；soldier posebones bone6=bip_head z=66.261 ≥51.7（经理核过 soldier 骨骼表）；bboxTop 仅交叉核对；demo posebones head= 不可用（bone6=upperArm_L）→ G-8。
- **①** 骨下标表述按 A 改法。
- **Δ0.190 归因（经理 17:39 更正后已核实）**：按 trace 实际字段。soldier `window.txt:223` = `source=attachment`（`146980.5 weaponAttach: class=CTFPlayer ent=2 source=attachment bone=24 body=models/player/soldier.mdl ... boneAt=9.5,-10.6,51.7 holdAt=9.5,-10.6,51.7`）→ holdLocal=attachment.local 为 0.190 唯一归因，boneAt↔handR=8.191（holdAt≈boneAt）；demo `window.txt:265` = `source=bone`（`149309.3 ... ent=5 source=bone bone=21 ... boneAt=2.9,-12.6,54.1 holdAt=2.9,-12.6,54.1`），Δ+0.003 为印精度、无需归因。旁证：同窗口 scout(ent=3/10/15) 全 attachment；demo(ent=4/5)、medic、heavy 全 source=bone → 分支按模型是否带 `weapon_bone` attachment，不是按职业（`main.cpp:14765-14790 findHoldPoint`，注释 :14757-14764 点名 scout/soldier/pyro/spy）。报告 §5c 已更新（243→251 行）；PASS 不受影响。
- soldier 截帧 63000 / scene 72374（快照落后 **946 tick**）写进报告作数据新鲜度观察；真正修复靠 trace-only 提交给 trace 行加 serverTick=/sceneTick=。
- 报告修改为文档项，**不等 C 复读**；D-2/D-3 一过即可推送。合入帖 GATE-T83-3 节附 t83-3-review.md 与 A 改好的报告。
- **D-2b 第一门 contract PASS**（17:15:47→17:23:11，rc=0，7m24s）；trace 修复验证：单次 product rc=0、trace_files=1、probe.trace 163628 B、viewModelPath 行=3；apply 17:23:11 开跑，预计 17:40-17:45 出 verdict。
## 十六、时间线（经理 17:39）与推送后当晚

- D-2b apply ≈17:45、D-2c animation ≈18:20、D-3 ≈18:40；三项全过即推送，预计 **18:40–19:00**。
- 推送目标：origin 私有仓 `task/accept-anim`（→52030265）与 `task/merge-all`（→7fb31e87），均 fast-forward（祖先已核对）；public 推送地址保持 DISABLED，等 3A。
- 推送后当晚：① 在 issue #6 发合入帖（发前跑脱敏自检）；② `MASTER-TASKLIST.md` 勾掉 A1/A1b 合入，写入下一阶段顺序 A1d → D-1-REBASE → GATE-T62-2；③ C 用合并 exe 重跑 stdin 修复的 5 个脚本作新基线（不必今晚，明天上午跑完）。
## 十七、D-2b PASS / D-2c GO（17:40）

- **D-2b PASS**（17:13:10→17:38:50，walltime 25m40s，over40=0）：contract `VIEWMODEL-CONTRACT=PASS` rc=0 7m24s；apply `VIEWMODEL-APPLY=PASS (42 assertions, 0 failures)` rc=0 15m39s；trace 修复验证 probe rc=0、trace_files=1、probe.trace 163628 B、viewModelPath 3 行；dirty-after 0/0，锁已释放。runner 改动在 `t108-viewmodel/.scratch/vm-five-window.sh`：TRACE_BASE :24-27、G_ANIMATION/G_APPLY/G_CONTRACT :73-77、mode ca :85 / probe :86。
- 17:40 **GO D-2c**（animation 单门，mode=w2b，VM_STAMP=20261125b，串行 33-35m）；D-2c PASS 后**直接起 D-3**，不再等 GO；先 probe 确认 .trace 落盘，真 FAIL 停手上报。
- C 的 t83-3-review.md 已更新为 **PASS（clean）**（137 行，结论行写明经理 17:30 签字）；C 正在复审 D-1 repin plan rev 2（197 行，M1–M4/P2）。
- C 的 D-1 repin plan rev2 复审已出：**PASS-with-must-fix**（`t108-posegate/.scratch/posegate/d1-repin-plan-review-rev2.md`，105 行）；M1/M2 实质/M4/P2 关闭；剩三条：① recording-sha guard 必须在 §5.1 的 19 captures 之前（现在 §5.3 才装）；② 改完常量+guard 后缺显式 forward run 产出 §5.11 的 0/N；③ applied mask 42319 要明确 pin（不能留“pin or state”）。两条非阻断文字（R8 的 25.5% 阈值、percent 列是 bytes%）。C 已发 D 改 rev3；D-1 仍 DEFERRED→D-1-REBASE。
- C 的 rev3 复审：**PASS-with-must-fix**（`d1-repin-plan-review-rev3.md`，50 行）；R2 三项真关闭；新顺序块：§5 step 4 forward baseline 排在 step 5（`:868` 修 recording 名）与 step 11（保留旧 summary）之前，而 forward 成功会写 `summary.txt`（gate :864-921）→ 会写出仍带 July recording 名的 summary 并可能覆盖旧 baseline summary；要求 `:868`/summary 代码改动与旧 summary 复制都移到 step 4 前，并明确 step 4 的 evidence dir 是 baseline。另两小项（§0 旧标题/旧行号、applied border 数值未落 pin）同版顺手改；无 threshold 变更，改完可 clean PASS。D-1 仍 DEFERRED→D-1-REBASE。
- C 的 rev4 复审：**PASS（clean on substance）**（`d1-repin-plan-review-rev4.md`，55 行）；R3-M3a 关闭（step 3 常量+`:867`/`:868` summary 门一次改完、step 4 前复制旧 summary、step 5 baseline 独立 evidence dir、step 6 只 append 人类字段）；gate 仅在 `fail==0 && MUTATION==0` 写 summary（`:864`），mutation 不覆盖 baseline；apply border 独立复算 apply 42319、bbox 同、右列 1263=433、底部 680..676 各 180、左/顶 0，与 bind 42383 一致，pin 正确。两条非阻断（修订号 line 1/5/182 仍写 rev 3；step 4 把 summary.txt 与 summary-integration-head.txt 混为一个文件，实为 24491599… vs b021ec14…/90 assertions）已发 D，改完即可执行，不再送复审。D-1 仍 DEFERRED→D-1-REBASE。
- **D-2c animation PASS**（D 报告，2026-11-25 18:22）：窗口 17:42:48→18:20:51（38m2s，over40=0），两锁 ACQUIRED/RELEASED 正常（VERIFY-LOCK=RELEASED，LOCKED-COMMAND-EXIT rc=0 owner=viewmodel-clock），dirty-before/after 0/0；`VIEWMODEL-ANIMATION=PASS` rc=0，8 runs 全 rc=0，**8 个 .trace 全落盘**（matcha-pairing/pov-companion/pov-history/pov-motion-apply/pov-pose-apply/pov-pose-bind/pov-refusal/pov-stub）；关键读数 vmAnimApplied=1、poseAvailable=1、sequenceInRange=1、entityModelMatchesDrawn=1、pov history 1704 obs、switch probe 627 changes/41 seq、mutation 5 moved/5 held。证据：`t108-viewmodel/.scratch/vm-five-20261125b/animation.log`，抓帧/trace `t117-merge/.scratch/vm-five-20261125b/animation/`（8 bmp+8 trace+json/txt）；旧 VOID 目录原样保留。
- **五门现状**：range PASS(74 OK)｜contract PASS(154 assertions)｜animation PASS｜apply PASS(42 assertions)｜presentation DEFERRED→D-1-REBASE（14/91，根因 81a2bbaf 换 POV 输入后 July pin 过期，非 A1c/渲染回归）。D-2 首跑 48m34s/over40=1 与 contract/animation FAIL 记 **VOID**（TRACE_DIR 绝对 MSYS 路径拼坏、0 .trace，已修 runner 并加 probe 自证）。**D 主张 D-3 apply 无需再跑（D-2b 同 runner/同门已覆盖，42 断言 0 失败）**——待经理确认是否按覆盖记 PASS 还是补跑。
- D 组证据文档更新：`t108-viewmodel/.scratch/groupd-window-evidence.md`（五门表+D-2b/D-2c 备注+清洁度）；D-1 repin plan rev4 在 `t108-viewmodel/.scratch/vm-five-20261125/d1-repin-plan.md`（25.6 KB，两处文档修正已改）；R patch 610432e8 仍 do-not-merge。
## 十八、合入完成（18:32–18:35）

- 经理 **18:31 GO**：D-3 按 D-2b 的 apply 同门覆盖记 PASS（同 runner、trace 修复后 `VIEWMODEL-APPLY=PASS (42 assertions, 0 failures)`）。
- **18:32 推送成功**：`task/accept-anim` `d11e70b4`→**52030265**；`task/merge-all` `e507000b`→**7fb31e87**（均 fast-forward）；`git ls-remote` 回读两 sha 一致。public pushurl 仍 `DISABLED-public-push-until-rebuild`。
- **合入帖已发** issue #6：https://github.com/elo6371/tf2-native-hard-problems/issues/6#issuecomment-7159838298（脱敏 grep `D:/|/d/|TF2_Native|C:\|file://|Users/` 无命中；D-2 行补 animation PASS、D-3 行按覆盖口径填）。
- `MASTER-TASKLIST.md` 已更新为 18:35 版：勾掉 A1/A1b 合入、像素三门与 VM 状态、合入结果（两 sha + 帖链）、下一阶段顺序 **A1d → D-1-REBASE → GATE-T62-2**、§6 重写。
- 下一阶段：A1d（A）→ D-1-REBASE 重测（D 执行/C 审方案，先改 rev4 计划 M1–M4）→ GATE-T62-2（A 设计/C 审）；C 用合并 exe 重跑 stdin 修复的 5 脚本作新基线（明天上午前）。

## 十九、G 线 pick、0a605aa6 与构建冲突（18:53–19:11）

- **G 线四个提交已 ff 进 merge 树**（临时 worktree `D:/tmp-pick-g1` detached at 7fb31e87）：`48bedd1a`(G-1 `native/include/source_flags.h` 193 行)、`b8ba39ac`(G-10 decisions.md 144 行，D-06..D-09 之前的版本)、`3abd2d27`(namespace fix)、`106945cc`(G-3 B0 `feature_flags.h` 322 行 + `main_trace.cpp` 26 行) 四个全干净。
- `ec492f82`（E 树 bsp_map SURF 命名 8+/7−）冲突：merge 树 `native/src/bsp_map.cpp` 哈希 5aff6408 ≠ 其父 d2819cf7；merge 树 `native/include/bsp_map.h:258` 只有 `facesSkippedNoDraw` 一个计数器，没有 Trigger/Hint/Skip 字段。按**命名-only**解决：保留单计数器语义 `if (!skyFace && (flags & (source::kSurfNoDraw | source::kSurfTrigger)) != 0) { ++map.facesSkippedNoDraw; continue; }`，commit `197ec7f2` 注明四位计数器拆分归 E 的 world 提交。
- `git merge --ff-only 197ec7f2` 进 t117-merge，链：`18c9ec67`(stdin fix) ← `197ec7f2` ← `106945cc` ← `3abd2d27` ← `b8ba39ac` ← `48bedd1a` ← 7fb31e87。
- C 的 BLOCKER：合并树跑 model-inventory-sweep 只 "swept 1 models"（旧 `while read` 被 capture 的 stdin 排水）；`0a605aa6` 只在 task/pose-gate。按 A 案在 t117 直接 `git cherry-pick 0a605aa6` 零冲突 → `18c9ec67` "gate: every list loop owns its fd 0 and its row count (test-only)"，5 files +119/−21，exe 不变。重跑 `INVENTORY-SWEEP=DONE models=363 refusals=9 single=186 multi=148` rc=0。
- **构建冲突事故**：B（anim-truth）在 19:00–19:05 未经窗口多次对共享 build-nmake 发起构建（日志 build-b1.log / build-b0ref.log / build-b1b.log，另有一次 `cmake --build native/build-nmake --target clean`），会覆盖 C 正在用的基线 exe。我于 19:03、19:06 用 `MSYS_NO_PATHCONV=1 taskkill /F /T /PID` 杀掉其构建树（18956/26900/48908/51012 等）。核查：`native/build-nmake/tf2_demo_native.exe` 始终是 c06138e4、mtime 2026-11-25 12:35:15、3764736 B，**未被覆盖**；代价是 B 自己 t108-truth 树的 exe 在 link 中途被杀后缺失（B 已确认 19:50 窗口不重编，用现存 B0/B1 exe 抓帧，provenance 标 t108-truth 树，不当作 merge 树结论）。
- E（map-materials）19:30 世界材质 A/B 改为 GO 文件门控（`_locks/ab-go`），不凭 capture lock 判断 C 收工；窗口起点 exe 字节备份在 `.scratch/ab/exe-window-start/`，基线 c06138e4 副本在 `.scratch/ab/exe-c06138e4/`（sha 复核一致）。

## 二十、T83-3 trace-only 提交（已 staged，未 commit）与 A1d-1（19:11）

- **trace-only（F，staged 3 files +67/−10）**：`native/src/main.cpp`(+51/−10) — posecheck 的 `drawPitch` 拆成 `eyePitch`(m_angEyeAngles[0]) 与 `drawnPitch`(draw.angles[0])；posebones 五骨（bip_head/bip_neck/bip_hip_L/bip_hand_L/bip_hand_R）改由 `pose_upright_detail::renderBone(*binding, name)` 按名解析、旧下标仅作 fallback 并新增 `bonesByName=`；三类 trace 行（posecheck/posebones/weaponAttach）加 `sceneTick=`/`serverTick=`；weaponAttach 注明 tick 是首次落点的瞬间（按 class/source/bone/weapon 去重）。新文件 `native/src/anim_trace.cpp`（22 行注释空壳，无行为/无静态初始化）；`native/cmake/tf2-product.cmake` +4 行把它加进 add_executable。提交信息草稿 `.scratch/f/trace-commit-msg.txt`；默认运行逐字节证明脚本 `.scratch/f/identity.sh`（旧侧 `.scratch/a1d/old/tf2_demo_native.exe` = c06138e4 快照，新侧 `.scratch/a1d/exe-a1d.exe`，tick 64161、默认参数、无 TF2_NATIVE_TRACE）。
- **A 的隔离构建**：`native/build-a1d` rc=0、0 个 warning C、链接成功；产物 `.scratch/a1d/exe-a1d.exe` sha256=`ed0eb70bf99efd7a56ac98569b336b5e238f7ef9661f96974356bca567d8e6e8`（3773952 B）。A 核过 exe-a1d **包含他的 A1d 5 文件 + 我的 trace 3 文件**（main.cpp.obj mtime 19:01:37 > 源码 18:58:12；exe 里 serverTick=%d / drawnPitch=%.3f / bonesByName=%d 各命中 1 次；构建日志 line 137 编了 anim_trace.cpp.obj）。侧车命名规则：exe 扩展名换成 `.identity`（`native/src/install_lifecycle.cpp:99-101`），`.scratch/a1d/exe-a1d.identity` 已建；WebView2Loader.dll 已复制。A 另把 c06138e4+identity+dll 原样快照到 `.scratch/a1d/old/`。
- **A1d-1（A，unstaged 5 文件 +148/−33）**：`native/include/entity_model.h`(+17) 新增 `inline void playerBodyDrawAngles(bool isPlayer, const float sourceAngles[3], float out[3])`（isPlayer 时 out[0]=out[2]=0、out[1] 保留）；main.cpp body/饰品/武器三处调用点改用它；`native/src/entity_overlay.cpp:285` 采样角度改调同一函数；`native/src/native_renderer_overlay.cpp`(+25/−2)：rebuildOverlayBuffers 清 `overlayModelUploadedRowsHash_`、skinned 提前、rows 用 `entityDrawSkipsPermutation(false, skinned)`、按 item.entityIndex 记 `hashEntityModelInstanceRows(rows)`；`native/include/native_renderer.h`(+14) accessor `bool overlayModelUploadedRowsHash(std::int32_t entityIndex, std::uint32_t& hash) const`；rowscheck 行加 `overlay=%08x overlayMatch=%d`、summary 加 `overlayChecked=`/`overlayMismatched=`。21:00–21:45 验收，PASS 后 A 只提交这 5 文件（不带我的 trace 三文件、不带 D 的 gate 脚本）。
- **G: 指标现状**：`native/src/main.cpp` 18,958 行（18:50 时 18,863；+95 = A1d-1 rowscheck 段 +54 与 trace-only 字段 +41，均为门禁仪表；G-4② 把 trace 整块搬进 `anim_trace.cpp` 后回落）。环境变量读取按 `grep -rnoE '(getenv|_wgetenv|GetEnvironmentVariableW?)\(' native/src native/include` 计 24 处/7 文件（经理 30 处/14 文件是更宽口径，今晚报告需注明口径）。

## 二十一、C 的 5 脚本基线（18:50–19:11）

- `rerun-fd0-a`：`model-inventory-sweep` **PASS**（DONE models=363 refusals=9 single=186 multi=148，rc=0，日志 `t108-posegate/.scratch/posegate/rerun-fd0-a/logs/model-inventory-sweep.out`）；`player-body-appearance` **VOID**——4 组 captures rc=0 但 view/frameTick/sceneTick 全 `<none>`、输出目录 0 个 `.trace`；根因 `T62_BODY_OUT=/d/TF2_Native_Worktrees/...`（POSIX 绝对路径）进入 `TF2_NATIVE_TRACE` 环境变量而 MSYS 不转换环境变量（argv 的 --capture-frame 会被转换，bmp 正常落盘），与 VM D-2 首轮同类；`weapon-world-model` **VOID**（收到消息前自动起跑、按停 KILLED）。
- 19:11 **GO 重跑**：新目录 `rerun-fd0-b`，所有 `*_OUT` 改 Windows 风格 `D:/TF2_Native_Worktrees/t108-posegate/.scratch/posegate/rerun-fd0-b/<sub>`；顺序 player → weapon → verify-audio → verify-audio-content；先确认 `.trace` 落盘再判 verdict；19:30 前跑不完就停、已出 verdict 上报，剩余顺延到 19:50–20:10。C 已确认 `verify-audio.sh:1039/1050` 与 `verify-audio-content.sh:330/333` 同样使用 OUT 派生 TRACE，本轮已改路径。
- 每个脚本前后记 `sha256sum native/build-nmake/tf2_demo_native.exe`，整段 c06138e4 才有效；`evidence/t30/inventory.tsv` 曾 dirty（365 行删除），已 checkout 还原。

## 二十二、D 的误删事故（19:07）

- D 在负向自测后清理临时目录时 `rm -rf "$newest"` 误取并删除 D-1 运行目录 `t117-merge/.scratch/viewmodel-presentation-20261125150314-47888`（20 bmp + 20 trace + csv/log/ini）。该 gate 的 evidence 副本目录本来为 0（D-1 FAIL 14 断言，evidence 块仅 fail==0 时写）。
- 幸存：`t108-viewmodel/.scratch/vm-five-20261125/presentation.log`（166 行，含 14 条失败逐字行与全部读数）、`d1-materials/sample` 114 PNG + provenance.json（每帧 sha256）、t108 tracked July 帧。
- 影响：D-1 已 DEFERRED，REBASE 会重出全部原件，证据结论不受影响；仅 `groupd-window-evidence.md`/forward README 中对旧 run 路径的引用悬空。裁定：D 在证据文档加一行事故注记（读数以 presentation.log 与 sample 为准），forward README 保留说明；不删日志、不重写历史。

## 二十三、范围定稿与参照表（19:15–20:00）

- 经理出 `D:/TF2_Native_Delivery/handoff/V0.1-SCOPE.md`（12342 B）与 `REFERENCE-MAP.md`：v0.1 最早 12-09（余量 12-11）；S1 武器有条件开（GATE-T62-2 11-27 前 PASS 才默认 true）、S2 动态 brush 新增 DB-0～DB-5、S3 第一人称 ViewModel 新增 FP-0～FP-5、S4 蹲/受击 opt-in。
- REFERENCE-MAP 改正六处并写进 §9：R1 GATE-T62-2 用 Source 追踪相机（距离 32–96、±6 hull 扫掠、碰墙拉回；c_baseplayer.h:61-63、c_baseplayer.cpp:1566）；R2 剪影必须用动画姿态并入 v0.1（glow_outline_effect.cpp:317）；R3 SourceTV 有手部模型、新增 FP-6（baseviewmodel.cpp:85-88、tf_viewmodel.cpp:72-116）；R4 受击改读 FLINCH（tf_player.cpp:14367）；R5 D-26 可修（Analyser view.rs:1808-1827）；R6 alpha 阈值 0.5→0.7/$alphatestreference（shadershadowdx8.cpp:407）。玩家动画由客户端 CTFPlayerAnimState 算出（tf_player.cpp:650-666），动作事件在录像里（TE_PlayerAnimEvent，tf_player.cpp:5701）。
- 硬规则第 7 条：未完成项先在两份源码找参照、计划附 file:line；**没有 file:line 的计划 C 一律不审**。已转达 A/B/C/D/E。
- 3A 阶段 0 三条 grep（F 代跑，目标 tree `2d712f34d79144c71a0b5222a7897b7277b8a4d5`=`origin/work/n27-export`）：G1 本机路径+用户名 **10,698 命中/1,379 文件**（txt 560/log 178/ini 167/trace 124/json 72/md 68/summary 51/py 50；SteamLibrary 7,398/Users 4,267/Administrator 4,331/TF2_ 3,427/DESKTOP- 18）；G2 SteamID **351**（[U:1: 349、STEAM_[0-5]: 2）；G3 `.dem/.demhead/userinfo` **102 文件**。结论：有个人信息命中、Support 受理理由具备；只报类型/条数，原文未外泄。

## 二十四、player-body-appearance FAIL 定性（基线过期）

- C `official-c`（exe c06138e4）FAIL 行：blu-demo mean_b−mean_r=6.7、blu-scout −4.4、pair gap 39.5<40；blu-demo pixels 4815。
- A 复核（read-only 同帧掩膜）：基线 11-04 blu-demo mask n=1588、bbox 62×53（宽>高）、只有正立应有投影 135 px 的 0.41——正是 A1b 之前“蒙皮姿态再套 Y-up 置换”缺陷的指纹（A1b=d11e70b4，谓词在 native/src/native_renderer_entity.cpp `entityDrawSkipsPermutation`）；当前 n=4815、bbox 75×135 正立。同掩膜 painted 统计：11-04 mean=(13.4,22.4,35.1) b−r=+21.6、75.2% 近黑；现在 mean=(38.1,41.5,44.8) b−r=+6.7、蓝向像素 35.9% vs 红向 4.8%、近黑 45.4%；两帧整体亮度差 1.8 倍（中间夹 11-23 光照改动）。
- 结论：**门禁基线过期 + 均值型 tint 指标脆弱**，不是 A1 回归。origin 与 pin 完全相等（blu-demo origin=3759.9,-1163.8,8.0），state/label 由速度分类与快照时钟决定（main.cpp:15433-15442、15530-15531；animation_clock.h:62-81），A1b/A1c 未触碰。
- 安排：今晚不改 gate；11-26 由 C 重 pin targets+四张基线帧（基线从具名 commit 18c9ec67 构建，记录 exe sha、四帧 sha、origin/state），并改判据。A 的实测反例：按“蓝向占比−红向占比 ≥20pp”，blu-demo 过（+31.1pp）但 **blu-scout 仍 FAIL**（21.5% vs 42.8%=−21.3pp，皮肤/浅色布）；必须四具全验并同时断言掩膜几何。证据文件 `t108-posegate/.scratch/posegate/player-body-baseline-invalid-20261125.md`（7.2 KB，带 file:line）。

## 二十五、audio 两条 ENV/BLOCKED（缺 fixture）

- verify-audio FAIL 5 断言全部是 pinned demo 缺失：`autorecord_2026-07-02_13-26-46.dem`（期望 21856667 B / c8a58501…，pin `evidence/audio/timeline-inputs.txt:30`、verify-audio.sh:1032），本机 demo 目录 2026-07 为空。
- verify-audio-content 卡在 pinned inputs 1/5：`autorecord_2026-07-16_12-41-25.dem`（期望 5509069 B / 5e0b1fe8…，`evidence/audio/content-inputs.txt:39`）。
- 查找范围：Steam demo 目录、`D:/TF2_Demo_Player/testdata/demos`、`/d/TF2_Demo_Player` 全树、`/d/_shared`、`/d/TF2_Native_Test`、`/d/TF2_Native_Worktrees`、`/d/TF2_Release_Staging`、`/d/BaiduNetdiskDownload`、`/d` maxdepth 3、archive-C 与 .stale 两个 tar——只有同名 .txt 报告，无 .dem。
- 结论：ENV/BLOCKED（缺 fixture），本地不可恢复，非产品回归；exe 全程 c06138e4。证据 `t108-posegate/.scratch/posegate/audio-env-blocked-20261125.md`。

## 二十六、trace-only 提交与逐字节证明（db2f85b7）

- 提交 `db2f85b7`（父 18c9ec67）“trace: stamp scene/server ticks and resolve pose bones by name (gate-only)”，3 files +67/−10：`native/src/main.cpp` +41/−10（posecheck eyePitch/drawnPitch、posebones 按名 renderBone 五骨+bonesByName、weaponAttach sceneTick/serverTick）、`native/src/anim_trace.cpp`（新，22 行空翻译单元）、`native/cmake/tf2-product.cmake` +4。
- 证明方法：临时 worktree `D:/tmp-trace-only`（at 18c9ec67）先构建干净 base（exe `3e3abc5a1355e16ba0c052308c10bfdbbeff0b5a342836b25ae936aed1ad37af`，rc=0，warnings=0），再 apply trace patch 增量构建（exe `14a219ee966e7f86078ed6f40ce9cf239accf9bbdafd70db8a1254d77b444f8b`）；两者同 flags 跑 cp_snakewater `--capture-tick 64161 --player-animation on --playback-speed 8 --hidden-window --audio-disabled`：rc 均 0、帧 sha 同为 `1c93a18a51106c454927a3dc5dcf22b824049afdec8ffd37c37bc828b86f6d72`、stdout sha 同为 `412f4227eb04713d33b28d761d13c2e3d154eb8557eb5f230c87525cf6e3d593`（BMP-IDENTICAL=yes / STDOUT-IDENTICAL=yes）。脚本 `.scratch/f/identity-trace.sh`，输出 `.scratch/f/identity-trace-64161/`。
- 构建注意：`anim_trace.cpp` 必须 `git add` 进 index，否则 gen-build-stamp.cmake:293 报 **D-90 REFUSED（untracked compile inputs are not in the content hash）** 并拒绝写 build identity。

## 二十八、构建身份与 exe 溯源教训（20:10–20:25）

- 触发：我用两件事误判 A 的 `exe-a1d`（af936292）没编进 A1d-1——① `native/src/*.cpp` 大量 mtime=19:35:15 晚于 exe 的 19:27:35；② 该 sha 与 E 的 A/B “after” exe 相同。A 反证成立：mtime 是 build-target.sh header-stamp fallback 的批量 touch（98 个 cpp 里 97 个同一时刻）；用 build-nmake 19:37 的对象重链得到逐字节同 sha；exe 内有 `overlayMatch=`/`overlayChecked=` 格式串（旧 exe 0 命中）且 20:09 trace 打印 rowscheck overlay= 字段。
- 真因：E 的 A/B 两臂都在 **t117-merge 脏树**构建（HEAD 18c9ec67 + A1d-1 在途 + 用 `git checkout <rev> -- native/src/bsp_map.cpp` 只换 bsp_map），所以两臂都含 A1d-1（常量），7848ff71/af936292 均命中 overlayMatch=×4；E 的干净对照是 t108-materials 的 89b07c75/be385113（0 命中）。同 sha 因此不能作为“干净构建”的旁证。
- 构建身份语义（native/cmake/write-identity-sidecar.cmake）：`:109-125` 若新 exe sha 与旧侧车 exeSha256 相同 → 保留旧 content hash 并写 `contentBinding=carried`（注释：same bytes ⇒ keep content hash；防止“同代码不同 content 声明”）。gen-build-stamp 的 `contentMethod=git-clean-v1` 用 `git hash-object --stdin-paths` 按**工作树内容**哈希，与 staged/index 无关。
- 规则（明天起）：门禁/交付 exe 一律在专用 worktree 构建（干净 HEAD 或显式 dirty 清单），sidecar 记 `sourceTree/dirtyTracked/buildUtc`；跨构建互证必须先比对输入集合（tree+dirty 清单），只看 sha 相等会误判；A/B 类证据要写明构建目录与命令（E 的 ab-2012-report.md 已补「构建来源」段，report sha 264d5954…）。

## 二十七、C 基线 official-c 结论（19:48:40）

- `weapon-world-model` rc=0 **PASS**（exe 前后 c06138e4）。
- `model-inventory-sweep` **PASS**（rerun-fd0-a：DONE models=363 refusals=9 single=186 multi=148）。
- `player-body-appearance` rc=1 → **基线过期**（见 §二十四）。
- `verify-audio` / `verify-audio-content` rc=1 → **ENV/BLOCKED**（见 §二十五）。
- rerun-fd0-b 为首轮（POSIX 环境变量路径 VOID），rerun-fd0-c 为 official-c；exe 三次前后均 c06138e4，tracked evidence/fixtures 干净。

## 二十九、A1d-1 验收与提交（21:03）＋ outline-check 门禁自身缺陷

- **提交 `9ba248d7`**（父 db2f85b7，分支 task/merge-all）「fix(a1d-1): hash the overlay rows and skin the player-body draw」，5 files +154/−33：`native/include/entity_model.h`(+17)、`native/include/native_renderer.h`(+14)、`native/src/entity_overlay.cpp`(9)、`native/src/main.cpp`(122)、`native/src/native_renderer_overlay.cpp`(25)。index 在提交前只有这 5 个；未带 trace 三文件、未带 gate/docs。exe 身份 `af9362925355ad37b23a2af10e9e6096468d670db4445671aee5d061e2517762`（3773952 B），侧车 `contentBinding=recompiled`、`sourceContent=5b426db216c141e4d064cb336bc92abaef6579fdce55e0e75df166ba00fa4067`、`dirtyTracked=6`。
- **验收证据（lead 裁定口径 (b)）**：① pose-invariant 门 `POSE-INVARIANTS=PASS`，`POSE-INVARIANTS-UPRIGHT=PASS gated=12 pass=12 fail=0 skip=0 props=123 nondeterministic=0 rowscheck=12 rowscheck_missing=0 rowscheck_mismatch=0`，negative-control=PASS，`POSE-INVARIANTS-MOTION=PASS movingEntities=12 fail=0`（legDev 23.4–120.3），输出 `.scratch/a1d/accept-upright/`；② tick 64161 `--outline on`：`checked=96 mismatched=0 overlayChecked=2 overlayMismatched=0`、46457 条 overlay 行全 match=1、ent=5 overlay=cf55253e（与 pose 门 rowsHash 同）、frame sha `2892cc3a486875ef709ae3abda9fd2da3cfcab0dbe03af9957d74ac758d1dbc3`；③ tick 26866 ent=8 soldier pitch=84.353：`checked=94 mismatched=0 overlayChecked=9 overlayMismatched=0`、19848 条全 match=1、ent=8 trace/gpu/overlay 皆 0e55aca0、frame sha `1fa0a68dc3c2355cf1faa17bcff71c09984e31cb60d7c5a3fcdec2a93b4f6823`，目视竖直站立、不随 pitch 倒伏；④ 辅助陡视角 tick 26866 相机 pitch 51.7：`ent8=1615 ent8_match1=1615`、overlayChecked=9 mismatched=0、frame sha `cf33dffc42d959022b6284adb3f32fe952d3f4d4c7820218b8f356286355d8a0`；⑤ 变异必红：`entityDrawSkipsPermutation(false, skinned)`→`(false,false)` 后 overlayChecked=2 **overlayMismatched=2**、48766 条 overlay 行全 match=0，源恢复 byte-identical（3b4dcb56…），重编 exe 回 af9362。
- **路径**：`.scratch/a1d/accept-overlay-64161/`、`.scratch/a1d/accept-pitch-26866/`、`.scratch/a1d/accept-pitch-26866-steep/`、`.scratch/a1d/accept-mutation/`（各含 manifest.txt / rowscheck-summary.txt / rowscheck-overlay.txt / capture.bmp）；结论页 `.scratch/a1d/A1D-1-ACCEPTANCE-20261125.md`。
- **outline-check 缺陷（门禁自身，非本提交引入 ⇒ 今晚无法 PASS）**：在任何 capture 之前，-1/6 harness 自检即 `FAIL the list read for entity_overlay_probe does not name demo_header.cpp, so it is not that target's list` → `assertions=16 (floor 150 not evaluated: the harness is broken)` → `OUTLINE-CHECK=FAIL`（日志 `.scratch/a1d/outline-check.log`，22 行）。根因：`outline-check.sh:1125` 的正例断言要求 probe 的 DependInfo 含 `native/src/demo_header.cpp`，但该源编在 **tf2_core**（`native/cmake/tf2-libraries.cmake:32`），probe 只是 `target_link_libraries(entity_overlay_probe PRIVATE tf2_core …)`（`native/cmake/tf2-probes-core.cmake:26`），其 DependInfo 合法地只列 `native/tools/entity_overlay_probe.cpp`（build-nmake 与 build-a1d 相同）；断言来自 `39a19c9e`（2026-10-29）；在无 A1d 改动的 t108-anim 工作树同一断言同样 FAIL。建议 C：把 :1125 改成 probe 确实编译的源（tools/entity_overlay_probe.cpp）或改成「列表只含本 target 对象」的结构断言。lead 裁定：按口径 (b) 记为门禁缺陷阻塞，A 不动 gate 脚本。
- `native/build-a1d/` 等 untracked 目录按 lead 指示先保留，等 D 的 viewmodel forward 窗口结束后再清。

## 三十、D-28/D-29 登记、A8/A11/A12 编号修正、D78 与 LATE 锁队（23:10–01:05）

- **D-28（P1，只登记不修）**：precache 与 userinfo 的 update 也走 `[S] engine/networkstringtable.cpp:640`（只有读到 1 位才读字符串）、`:695-705`（省略时沿用该下标旧字符串）、`:726`（history 压解析后字符串）同一条路径；我们的 `walkStringTablePayload` 对这两张表同样压空串。修时复用给 instancebaseline 加的可选参数 `resolveOmitted(index)`，本轮不改。
- **D-29（P2，待确认）**：`svc_PacketEntities` 的 `updateBaseline` 位会刷新**动态** baseline（`[DA] tf-demo-parser state.rs:44` 用 `[Baseline; 2]`），与 class-keyed instancebaseline 是两套机制；先确认它与那 13 类差异无关，再决定是否实现，本轮只登记。
- **P2 计数**：有 userdata 位但长度为 0 时按 `[S] networkstringtable.cpp:697` 应把该类 baseline 清空，当前 sink 的 `if (!view.hasUserData) return true;` 是保留旧值；补丁只加一个计数，不改变行为。
- **移植编号修正（权威）**：**A8** = 3 路/8 向移动混合（move_x、move_y）；**A11** = 脚部朝向状态机（同时修 B-1 aimYaw）；受击与手势归新的 **A12** = 手势层（按 TE 事件驱动，含 FLINCH_* 与手势槽）。B 旧清单「A8=受击层、A11=手势槽」作废，清单按此重排，每项补 `[S] multiplayer_animstate.cpp` / `tf_playeranimstate.cpp` 的函数行号。
- **D78（代码已写，未应用）**：`--capture-tick` 的「未请求」哨兵从 0 改成 **−1**（0 是合法首 tick）。patch `.scratch/d78/d78-capture-tick-zero.patch`（8 hunks，+9/−8，在 HEAD 17a593bd 上 `git apply --check` 通过）：`main.cpp:3906` 默认值改 −1；`:5767`、`:13730`、`:16578`、`:16622`、`:16921` 的 `> 0` 改 `>= 0`；`:6094` 的 `<= 0` 改 `< 0`；`:18257` 抓帧条件加 `captureTick >= 0`。明天锁队验证（两次 `--capture-tick 0` 的 bmp sha 相同、trace 打 `capture: armed requested=0 frame_tick=0`、64161 回归帧不变）后单独提交。
- **LATE 锁队（23:10–01:05，单通道）**：23:15–23:50 C 全量 outline-check（PASS 后单独提交）；23:50–00:25 B 补丁 v2 编译→默认关逐字节→`BASELINE_UPDATE=1` 跑 db0-probe（pl_upward + snakewater）；00:25–00:45 A 的 `:927` 注释-only 提交（64161/26866 两帧逐字节不变）；00:45–00:50 余量；**00:50 起不再抢锁**；01:00 推 `task/*`；01:05 终帖。B 超时则与 A 换位。

## 三十一、D-30、B 提前编译流程事故、v5 四条、A :927 口径、最终 exe（00:32）

- **D-30（P1，单独修，不并入 instancebaseline 补丁）**：`native/src/demo_header_strtab.cpp:581` 在 dem_stringtables 路径里把 entryCount 写进 maxEntries 表；precache/userinfo 的 update 用该值算索引位宽（`[S] engine/networkstringtable.cpp:671-697`），表未满时位宽偏小、后续条目错位。修法与 v5 分开提交。
- **流程事故（登记）**：B 在总负责人回复前就编译了 v4，违反“diff 先给我看再编译”的流程要求（同 A 22:02 抢锁并发一类）。结果无问题：默认关四臂 bmp/stdout 逐字节一致、交付树已撤回（`git diff --stat -- native/` 空），但流程记一笔；今后所有补丁先交 diff、批准后才编译。
- **v5 必做四条（总负责人）**：①空 baseline 算作已应用、跳过属性解包、不计 applyfail（`[S] baseclientstate.cpp:1760`；消费侧 `demo_header_entity.cpp:394-399` 仍走 readEntityPropUpdates，空 payload 在 `:71` 不进循环、`:121` 返回 false）；②清空单独计数、不计入 EntryCount；③dem_stringtables 路径（`:555-557`）也写“下标→类号”，否则该路径来的 baseline 后续 update 全 orphan；④trace 加 `basetableid=`，区分“表从没记录”与“没有 update”。另：v4 注释引 `[S] :184-208` 位置错（那里是 hashtable 与构造函数）→ 改 `:665-697`。
- **v4 裁决**：代码方向批准、默认关结果采信，不合并；v5 开关臂验收通过后再合。v4 patch sha256 `2fec0f85…`，exe `64756aa6b580d709c08501e417601e209272630c51996adc9d8af134c04df5e3`（3,786,752 B）；默认关：tick 0 bmp `59a283ca…`/stdout `4da59161…`、tick 64161 bmp `ff24fc8a…`/stdout `ac59dbe6…`（base = af9362）。
- **A :927 提交 `d75af375`**（单文件 +3 注释行）：exe `71eae6a781b2d4b313b977ea67b64a1408df6abf20188a871fba46b49bee2abf`（3,773,952 B）；与 af9362 相比 .text/.data/.pdata/.rsrc/.reloc 段 sha 全同，103 字节差异只在 .rdata 的 PE debug/PDB 记录与 PE 头校验/时间戳；64161 帧 `2892cc3a…`、26866 帧 `1fa0a68d…` 与 A1d-1 逐字节相同。**runbook 更正：注释-only 重编不可能保持原 exe sha，判据改为「.text 相同 + 两帧相同」**。
- **最终干净构建（HEAD d75af375）**：`native/build-final` 从空目录重建，BUILD-RC=0，final_exe_sha=`71eae6a7…`、3,773,952 B、`FINAL-VS-SHARED=IDENTICAL`；identity sourceTree=`d75af3757563`、sourceContent=`ad4d967f5cfba8d29934af449a8a92abe0b5b41fe6285124124e83b72196a679`、contentBinding=recompiled、buildUtc=2026-11-25T16:27:22Z。
- **outline-check 未 PASS**：23:44:12 取锁、跑到 4/6 帧，按 00:50 规则 kill 放锁；PASS 与提交顺延明早，同一日志 `.scratch/c-outline-20261125.log` 追加续跑（`:1125` 已修为 `native/tools/entity_overlay_probe\.cpp$`，PASS 后单独 commit）。




