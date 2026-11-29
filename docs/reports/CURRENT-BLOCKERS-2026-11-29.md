# D-95 / D84-1..7 当前进度交接（2026-11-29 11:13 Asia/Shanghai）

> 用户要求：先更新 GitHub 让本地进度与远端同步，再列出遇到的难题由用户处理。
> 本文件为「遇到的难题」清单与当前确切状态；写作者 lead（root agent）。

## 0. 同步对象与状态（给用户的背景）
- 主工作树：`D:/TF2_Native_Worktrees/t117-merge`，分支 `task/merge-all`，HEAD=`dc20a86287dc0472b9def1ac242573be31bdb1d6`。
- GitHub remote：`git@github.com:elo6371/tf2-native-dev.git`（remote 名 `origin` 与 `dev` 同指）。`origin/task/merge-all` = `154415f6b514f4b5d2e0c451fc2f4faff05f51df`。
- 本地 `task/merge-all` **ahead 45 / behind 0** —— 45 个已提交 commit 未推送到 GitHub（自 `154415f6` 以来的整个 merge-batch1 批次）。这些 commit 是历史集成工作，与 D-95 当前改动无关。
- 当前**未提交**改动：`native/src/main.cpp`（+137/-35，D-95 camera-row + PVS eye 修复），另有 16 个 untracked 项（`.scratch*`、`evidence/` 子目录、`native/build-final/`、`native/build-w1/`、`nohup.out` 等，均非待提交源码）。
- **2026-11-29 11:14 已执行**：`git push --set-upstream origin task/merge-all` 成功（154415f6..dc20a862，exit 0），本地与 `origin/task/merge-all` 现在 **AHEAD/BEHIND=0 0**，upstream 已设为 origin/task/merge-all。未提交的 D-95 diff 仍未推送（理由见 §5）。

## 1. 难题一：owner 裁决的验收判据自相矛盾（必须用户/owner 决定）
- 所有者裁决 `D:/TF2_Native_Delivery/handoff/2026-11-28/P4-OWNER-RULING-D95.md:15`：验收 = **旧 exe（完全不含任何相关改动）与修复 exe 在同一 tick 各连跑 10 次逐字节全部相同** + D84-6 phase1 在修复 exe 上跑通；`:9` 明令「不写容差」。
- 但旧 exe 在 `--debug-camera` 把相机完全钉死时，单 tick 连跑仍 9A+1B（1-LSB 抖动，A=`11b7151890bf399a`、B=`660d36d2a3efc08e`，差 1 字节 offset 1844638 → x=557/top-down 行486/G 通道 100↔99）。即「旧 exe 10/10 自洽」这个前提在旧 exe 不改的前提下**不可能成立**。
- 用户 m06832 选「方向 A」= 修 shader 消 1-LSB + 重生成全部 golden pin + 验收改为「修复 exe 同 tick 10/10 自洽逐字节 + 相机眼与真实渲染眼一致」，去掉 old==new。该口径尚未写入 owner 裁决文件，仍未获 owner 书面确认。
- 需要用户决定：是否以方向 A 口径正式替换裁决 `:15`？若 owner 坚持 old==new，则 D-95 在当前约束下无法关闭。

## 2. 难题二：1-LSB 抖动的两个已检验假设均被否证，根因未定位
- 现象：逐帧（同一进程、同一 argv、同一 tick 也 A↔B 翻转），GPU 末段问题；与相机眼、水面、灯光、projectile、blend、几何、MSAA、temporal 均解耦。
- 已否证 H1（lsb-cause 假设）：退化三角形 helper-lane 外推 → 显式 `ddx/ddy(uv)` → `SampleGrad`。子代理 shader-lsb-fix 在独立 worktree t121-shader-lsb 把全部 6 处 `SampleGrad` 改普通 `Sample`（SHA `89c713b9…`），8 次 pin-eye 仍 7A+1B，与原缺陷逐字节相同（同一像素、同一通道）。
- 已否证 H2（**2026-11-29 11:17 由我本人严格 8+8 完成**）：aniso 单字段变体（baseline aniso=8 SHA `a7549f5d…`、aniso=1 SHA `0cb78869…`，仅 `native_renderer_settings.cpp:33` 一行 8→1）在 lockrun 下各跑 8 次同 argv pin-eye：baseline 5×A+3×B，aniso=1 **4×C+4×D（仍抖动，像素组合换新）**。⇒ 各向异性滤波单独不是根因。
- 已否证 H3（**2026-11-29 12:50 由我本人严格 8+8 完成**）：lsb-bisect 声称 dynamicLighting 是单字段根因。我在同一 exe a7549f5d… 上跑 `run-dl-8x8.sh`：ARM A baseline standard 8 次 3×`11b7151890bf399a`+5×`660d36d2a3efc08e`（抖），ARM B `EXTRA="--world-dynamic-light off"` 8 次 **4×`72ffc62132c926be`+4×`87216fe21e8fd651`（仍抖）**。像素级（top-down）：dl-off A/B 差 2 字节 (1132,62,R 48↔49)+(593,149,B 75↔74)；dl-on A/B 差 1 字节 (557,486,G 99↔100)。⇒ 关掉 dynamicLighting 只改变抖像素、不消除抖动，**lsb-bisect 的根因结论被干净实验否证**。
- 目前三个「单字段/单路径」假设全部被干净实验否证：①显式 `SampleGrad`/导数；②aniso 单字段；③dynamicLighting 开关。仍存活的只有更底层方向：D3D11 状态/深度平局/GPU 帧时序/隐式导数在非退化路径的 ULP 差异（均未在像素级证明）。1-LSB 是**普遍末段现象**（关字段后抖像素从 1 个换到 2 个、位置全变），不是某一个 shading field 的确定函数。
- 需要用户决定：①是否继续追 1-LSB 根因（需要专用二进制变体 / 更细 GPU 探针）；②是否先接受「1-LSB 残留」作为已知限制、走 B/C 方向（关 D-84 或加容差——但裁决明令禁止）；③若继续，是否授权改全局采样器/精度设置（影响所有帧、会破坏全部 golden pin）。

## 3. 难题三：PVS eye 修复方向正确但还差最后一处时序 bug（F 已定位、未落刀）
- F 子代理 f-d95-pvs 已在 `native/src/main.cpp` 写出并构建（exe SHA `4823e39910a797e878411bcdc8b96537e4ac4e8e2fb79345c55fa3301f6ecbcc`，3814400 B）：`resolveRelayPose` 纯 tick 函数 + PVS 四分支（debug / pov 带 hasOrigin 门 / follow / orbit），`source=%s` trace。
- 未钉相机 trace 探针 631 帧：PVS `source=follow` 630 帧、orbit 1 帧， erratic (0,0,0) 眼已消失（此为前版 bug）。但按「PVS 行配其后第一条 camera 行、欧氏距离 ≤1.0」判据，631 对中 **6 对超差**，全部在 spectate 目标切换/handover 帧（最大 1576.1，另有 z 差 = relay offsetZ 的 65.3）。
- 根因已定位：PVS 块在 `if (snapshotDrawable)` 内（depth 8），而 `g_spectateDirector.update(...)`（`main.cpp:18676`）在 while 循环体（depth 2），晚于 PVS 块 ⇒ 每个新 scene tick 的第一帧 PVS 仍用上一帧 target。
- 修法已设计但**未落刀**：把 follow 命令块 + 两个 `pickManual` 块 + `if (spectateSnapshotDrawable && spectateSceneTick >= 0) { g_spectateDirector.update(...) }` 整体上移到 `currentEntityStates`/`spectateSlots` 重建之后、PVS 块之前（`spectateSlots` 在 `:15061-15100` 建、`spectateDirectorHandle` 在 `:15101-15113`，PVS 块在 `:17427`，空间足够）；相机块与 `scene: camera` trace 不动。
- 需要用户决定：是否让 F 继续落这最后一刀（再改 main.cpp 一段 + 重建一次，预计 <15 分钟）？改动仅在 t117-merge/native/src/main.cpp，符合 owner「main.cpp 只由 F 落刀」。

## 4. 难题四：golden pin 重生的 blast radius（方向 A 前置）
- 若方向 A 真正落地（shader/采样改动消 1-LSB），全部 golden pin 必须重生成：605c78ea…（OFF 26866）被约 40 处引用（7 个证明脚本 `run-d85-proof.sh:72` / `run-26866-proof.sh:20` / `run-d84-3-glue-proof.sh:51` / `run-g01a-cut2-proof.sh:75` / `repin-two-families.sh:48` / `post-matrix-window.sh:48` / `run-tier-ab.sh:77`，及大量台账/裁决文档），另有 64161 族 ea5ac37e…。
- `repin-two-families.sh` 原生支持 `--expect-change` 与双族（alpha=ea5ac37e…/64161，beta=605c78ea…/26866），但重 pin 需同步改所有消费脚本与台账（~40 处）。
- 需要用户决定：由谁执行重 pin（我 / F / 专人）、在哪条分支上做、何时做（必须在 1-LSB 修复确认之后，否则白做）。

## 5. 难题五：GitHub 同步范围（本次请求的核心决策点）
- 45 个未推送 commit 全部是历史集成批次（merge-batch1），推送是 fast-forward（behind=0），**已于 11:14 推送完成并验证 0/0 同步**。
- 未提交的 D-95 diff（main.cpp 172 行）是否要单独提交？当前修复仍缺「上移 update」一刀、且未跑正式验收（1-LSB 根因也未定），提交可能固化半成品；建议至少等 F 最后一刀 + 验收夹具跑通后再提交。
- 需要用户回答：①是否 push 45 个 commit 到 `origin/task/merge-all`？②未提交 diff 是现在提交（临时分支 / 同分支 wip commit）还是等修复完整后再提交？

## 6. 其它待办（非当前阻塞，列全）
- D84-6 phase1 满 40/40 待在修复 exe 上重跑（`D84-6-PHASE1-DEFERRAL.md` 约定顺序：patch→review→rebuild→26866 golden OFF-inert→完整 phase8+phase1→D84-7）。
- R1-b（M-5）、D84-7（m00720）、v0.1 交付（m02156）仍在 open objectives。
- `git worktree prune` 待用户点头（大量 stale worktree 引用已 gone 的分支）。
- G0-1a cut2 已 PASS（07d4b51f）。

## 7. 当前产物与夹具索引
- 主源码：`D:/TF2_Native_Worktrees/t117-merge/native/src/main.cpp`（D-95 两补丁，未提交）。
- 主 exe：`D:/TF2_Native_Worktrees/t117-merge/native/build-final/tf2_demo_native.exe`（SHA `4823e399…`，PVS follow 版，未跑正式验收）。
- 方向 A 验收夹具：`D:/TF2_Native_Delivery/handoff/2026-11-28/p4-d95-accept2-check.py`（SELF_DETERMINISTIC + EYE_AGREEMENT，干跑旧数据 worst=6059.74，全 False）。
- 10×2 验收夹具：`D:/TF2_Native_Delivery/handoff/2026-11-28/p4-d95-accept.sh`（其中 `:20-24` 的 CROSS_EXE_ONE_SHA 判据有缺陷，忽略）+ `p4-d95-accept-check.py`。
- 锁：`D:/TF2_Native_Delivery/proven/tools/lockrun.sh`，当前由 aniso 8+8 job（owner=aniso-single-field）持有。
