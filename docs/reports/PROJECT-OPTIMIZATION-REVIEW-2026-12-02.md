# 全项目优化复查（2026-12-02 17:23，只读实测）

> 本文件由本轮对 `D:/TF2_Native_Delivery` 与 `D:/TF2_Native_Worktrees/t117-merge`（分支 `task/merge-all`）的只读实测汇总。
> 不是新任务单，不进入 MASTER-TASKLIST 的 Phase 排期；需要哪一条立项，由所有者在 MASTER-TASKLIST 或新任务单里另行排入。
> 实测方式：`folder_list`/`ripgrep`/`file_read` 直接读目录与文件，不执行任何命令、不改动任何文件。

## 1. 两套同名 `lockrun.sh` 同时存在（最高优先级）

- `D:/TF2_Native_Worktrees/t117-merge/tools/lockrun.sh`（33 行）锁的是本地 `$PWD/.scratch/verify-all.lock`，还会检查 `native/tests/fixtures evidence` 两个路径在运行前后是否被意外改动（D40/D49）。
- `MASTER-TASKLIST.md` §1「硬规则」写的唯一锁是 `bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh <owner> -- <cmd>`，由驱动层持锁，子脚本统一带 `--unlocked`。
- 两份实现同名、锁目录不同。任何子智能体一旦误用仓库本地那一份，就会绕开驱动层的锁，重演这个项目已经吃过多次亏的那类问题（hostlock 死锁、verify-all 自锁）。
- 建议：删除 `t117-merge/tools/lockrun.sh`，或把它改成转发到 `proven/tools/lockrun.sh` 的一行 shim，不要并存两份实现。

## 2. 文档治理的整改没有真正执行

- `D:/TF2_Native_Delivery/handoff/` 目录现存 32 个条目，其中 `MASTER-TASKLIST.md` 与 `PROJECT-STATUS-2026-11-30.md` 正是 `BUG-DOC-1` 点名要求废止双写的两个文件；`MASTER-TASKLIST.md` 第0.1节的硬规则也写着"严禁从仓库外 `handoff/` 拷旧文件覆盖主库"。目前这两个文件仍然原样留在 `handoff/` 下，裁决写了"应废止"，但没有被删除。
- 同时 `t117-merge/docs/` 根目录下约 198 个文件，`docs/reports/` 下另有 90 个文件；本周（11-29 前后）新增的 `CURRENT-BLOCKERS-2026-11-29.md`、`ISSUES-AND-PLANS-2026-11-29.md`、`PHASE2-3-APPROVED-SCOPE-2026-12-01.md`、`PHASE2-SCOPE-RULINGS-2026-12-01-1519.md` 等标题相近，内容和 `MASTER-TASKLIST.md` 有重叠，每一轮都在造一个新的"本轮状态入口"。
- 建议：真正删除 `handoff/` 里已裁定废止的双写文件；把 `docs/reports/` 中已被 `MASTER-TASKLIST.md` 吸收、超过一定天数的报告归档到一个 `archive/` 子目录，不与当前状态文档混放。

## 3. `main.cpp` 持续变大，单点落刀人正在变成吞吐瓶颈

- 实测 `native/src/main.cpp` 当前 20,454 行，比 2026-11-22 交接时记录的 17,578 行又涨了约 2,900 行，尽管 G0-1 到 G0-4 四项拆分任务都已合入。
- "F 是唯一合入人与唯一 `main.cpp` 落刀人"这条硬规则本身是对的——防止多代理并发改同一文件冲突。但 2026-12-02 11:54 一次性批了 DB-1/DB-4/D-26/D-29 四条独立线，每条都要接 `main.cpp`，全部压在 F 一人身上，会让 F 从"质量关卡"变成"吞吐量天花板"。
- D-26 这条线已经开始用接口化方式缓解：先产出一个独立补丁文件（`native/patches/d26-main-cpp-wiring.patch`），F 只做应用与冲突裁决，不用重新设计每条线怎么接。
- 建议：把这个模式推广到所有需要接 `main.cpp` 的 Phase 3 任务，而不是等 F 空出来再逐条手写。

## 4. `tools/gate-lib.sh` 的正确写法推广率很低

- `tools/gate-lib.sh`（142 行，存放还原/比对等正确实现）在全仓库仅被约 10 个脚本引用；根目录 gate 脚本约 161 个 `.sh` + 57 个 `.py`。
- 2026-11-22 修复的"`cp -p` 不 touch 导致 nmake 不重编""进程替换被 WinuxCmd 垫片读成 0 字节"等问题，大部分旧脚本仍各自实现，没有切到公共正确实现，新脚本大概率会重犯同样的错——这类错误这个项目已经不止一次发生。
- 建议：把"新 gate 脚本必须 `source tools/gate-lib.sh`"做成 `tools/gate_lint.py` 里的一条静态规则，而不是依赖人记住。

## 5. 工作树膨胀是实时发生的，正在逼近磁盘上限

- 复查过程中（本轮对话内）`D:/TF2_Native_Worktrees` 下新增了 `t87-db1a1`、`t88-db4b`、`t89-d26ckpt` 三个工作树——对应的正是刚裁决通过的 DB-1 A 类修复、DB-4b、D-26 放宽到 Checkpoint 三条线。
- 当前工作树数量 44（编号已到 t89，中间号段因历史任务关闭已清理）；`MASTER-TASKLIST.md` §1 记录单棵约 250 MB、D 盘约 26 GB 可用。满打满算 44 棵约 11 GB，但 DB-4b（渲染器改动，会触发重建）与 D-26 Checkpoint 都是历史上的大改动量级，继续按当前速度新开工作树，可能在 12-05 第二台 Windows 机器就位之前就先撞到本机磁盘上限。
- 建议：现在清理已 CLOSED 任务对应的旧工作树（如 LT-1/2/3/4、CA-03、chase 对应的 `t44-lt4-r2`、`t46-lt2-r2`、`t47-lt3-r2`、`t48-lt4-r3`、`t49-chase-r2`、`t50-lt2-r3`、`t52-ca02c`、`t53-ca03` 等），不要等到撞上限才处理。

## 6. `verify-all` 全链 214 分钟，"只跑红项"是绕过而非修复

- 30 步全链一次 214 分钟（2026-12-01 实测），这是所有者此前要求"只跑红项"的根本原因，做法本身没问题。
- 但这意味着任何需要整链确认的时刻（例如 M6 发布收口）都要重新付出这个成本，而且分批合入期间没有一个"跑子集但覆盖本轮所有改动面"的中间档可用。
- 建议：把"针对一批合入列出其接触文件、跑定向子集门禁"这个模式固化成一个脚本，而不是每次临时判断该覆盖哪些步骤。本轮待裁决的第5条（verify-release 子集方案）即是这个模式的一次性应用，值得固化为可复用工具。

## 7. GPL/Valve 合规边界完全靠人工 diff review，无自动化防线

- 硬规则第1条"无出处直接拒审、禁止复制 Valve/GPL 代码"的执行方式目前完全依赖 Claude Code CLI 与 lead 人工核对 `[S]`/`[DA]` 出处注释，没有发现任何自动化的"本段代码与参考仓库文本相似度"检测工具。
- 对于一个目标是公开发布、且依赖 GPL/非商业 SDK 许可边界站住脚的项目，这是目前唯一完全没有工具化的合规环节；一旦人工审查有疏漏，影响是法律层面的，不是功能回归层面的。
- 建议：3A 公开解封前，至少对 `main.cpp`、`gameplay_effects.cpp` 等关键渲染文件，跑一次对 `_refs/TeamFortress2/tf2_src` 的逐行相似度扫描，留一份书面证据，而不是只靠评审时的记忆。

---

**范围说明**：本次复查覆盖目录结构、文档数量与重复度、代码规模趋势、门禁基础设施复用率、磁盘与工作树增长趋势、验证链成本、合规流程自动化程度七个维度，均为可直接核实的客观实测，不含对具体功能缺陷（DB-1/DB-4/D-21 等）的复判——那些已有各自的裁决文档。
