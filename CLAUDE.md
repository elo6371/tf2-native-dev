# TF2 Native — Claude Code CLI 协作与编排铁律

本文件由 Claude Code CLI 在每次会话启动时自动加载，优先级高于一切默认习惯。

## 1. 单源真相与启动自检（动手前 30 秒完成）
1. **唯一真相**：仓库内 `docs/reports/MASTER-TASKLIST.md` 是唯一有效的总任务清单。**严禁**从仓库外 `D:/TF2_Native_Delivery/handoff/` 拷贝旧文件覆写仓库文档。
2. **先核 git 再读文档**：动手前执行 `git rev-parse --short HEAD`、`git status --short --untracked-files=no` 及锁目录检查；若文档状态与 `git log` 冲突，以 `git log` 实测提交为准并立刻同步文档，禁止照抄过时任务板。
3. **证据不放 `.scratch/`**：可复现门禁脚本与包装器必须放入 `tools/` 或 `_shared/` 并纳入版本跟踪，严禁留在 `.scratch/` 导致清理时误删。

## 2. 子智能体编排铁律
1. **只读全并行**：源码出处核对（`[S]` / `[DA]`）、diff 审计、日志归因、静态检查 → 单轮并行派发多个只读子智能体。强制限定每个子智能体只返回 **`file:line` + 结论 + 证据**，严禁长篇散文污染主上下文。
2. **写入全隔离**：每个写入子智能体独占独立 worktree + 独立分支，按文件所有权切分；**F 是唯一合入人与唯一 `main.cpp` 落刀人**，严禁多个代理并发修改 `main.cpp`。
3. **三件套缺一禁合（No Evidence, No Merge）**：任何新功能开关合入 `task/merge-all` 前，必须同时提交三项实测证据：
   - **OFF 态**：两族注册 pin 逐字节 `SAME`；
   - **ON 态**：目标分支真实触发（禁止 `NOT RUN` 或触发计数 `=0`）且像素/trace 断言 `PASS`；
   - **变异测试**：破坏核心路径时门禁必红。
   缺任意一项一律留在 `wip/*` 分支，`lead` 必须打回，严禁合入 `task/merge-all`。

## 3. 反幻觉与工程硬规则
1. **零发明常数**：任何渲染公式、物理常数、BSP lump 编号、网络协议位宽必须附 `[S]`（[ValveSoftware/source-sdk-2013](https://github.com/valvesoftware/source-sdk-2013) 或本地 `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src`）或 Valve 论文精确出处；找不到出处必须标 `UNVERIFIED` 并停手询问，严禁拍脑袋发明魔数。
2. **禁止抄代码**：只对齐算法与数据语义，严禁复制 Valve 源码或 GPL-3.0 代码。
3. **锁与路径**：构建、抓帧、变异、`cl /Zs` 一律通过驱动层持唯一锁 `bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh <owner> -- <cmd>`，被调子脚本统一带 `--unlocked`；门禁脚本用绝对路径（D-60），传给产品的环境变量路径先 `cygpath -m`（D-61）；进锁前过 `bash -n` + `tools/gate-lint.sh` + `--self-test`。
4. **抓帧与编译门槛**：每臂必带 `--window-size 1280x720` + `--quality`（禁 Performance 档），零容差，fail-closed（`colors=1` 判 INVALID），`/W4` 零新警告，带新源文件构建前必 `git add`（D-90）。
5. **两败熔断**：同一编译错误、门禁红灯或脚本异常连续失败 2 次，立即停止重试，输出根因假设并切换方案或上报所有者。

## 4. 汇报风格（务实、零废话、证据优先）
- **结构**：开篇 1 句给状态（`PASS / FAIL / BLOCKED`）→ 紧凑数据表（命令、exit code、commit SHA、关键计数/SHA）→ 末尾仅列需要所有者拍板的 1–3 个具体选项。
- **诚实标态**：没跑写 `NOT RUN`，没查到写 `UNVERIFIED`，静态分析无法确认的单独列 `待证项`，绝不把骨架或仅测默认关的代码包装成“已落地”。
- **禁客套与自夸**：不使用“已完美完成”“非常顺利”“感谢反馈”等空话，不复述无信息量的过程流水账。
