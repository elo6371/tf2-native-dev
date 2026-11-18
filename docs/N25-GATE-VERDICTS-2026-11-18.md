# N25 五个已修门禁的真实 verdict（2026-11-18）

本文件是 QA 卡 `qa-gates`（共享任务板 **task-10**）的交付物。工作树 `D:/TF2_Native_Worktrees/t105-qa`，
分支 `work/qa-gates`，基点 `f25e954f`。**不写产品代码、不改 tracked evidence/fixtures、不改 pin**：
全部运行都在一次构建的同一套二进制上完成，门禁只读产品与资产。

## 0. 选取依据：这五个门禁是哪些

N25 段（`docs/PROJECT-NEXT-TASKS-2026-11-14.md`）与 `docs/N-STATUS-2026-11-14.md` 的记录把 N25 的修复对象列为
D53/D55/D56/D59 四条缺陷，修复提交 `51e44216`「gates(fix)… D53/D55/D56/D59 门禁修复」。该提交实际改动的门禁脚本，
加上 N25 段点名「修过但还没有真实 verdict」的脚本，取交集后是下列五个（口径含糊处按「本周期确实修过且脚本存在」选取，
并在此写明）：

| # | 门禁脚本 | 对应缺陷 | 备注 |
|---|---|---|---|
| g1 | `class-pose-family-check.sh` | D53（CRLF 前置 `tr -d '\r'`）+ F2/F3 判据 | 探针-only |
| g2 | `player-animation-check.sh` | D55（`advanced=` 读取器不再静默放行） | 探针-only，带 3 条内置负控 |
| g3 | `playback-error-paths-check.sh` | D56（零断言不算通过）+ mutation judge 截断判据 | 产品门禁，自带 settings 隔离 |
| g4 | `animation-drive-states-check.sh` | D53 家族（states/legacy 对照读数） | 产品门禁，9 次产品运行 |
| g5 | `viewmodel-animation-check.sh` | D59（拒绝 `--playback-speed`）+ 钉住输入 | 产品+探针门禁 |

五个脚本都在**仓库根**（不是 `tools/`，也不是 `native/tests/`）。仓库既有约定照用，不新造 runner：
真 rc 由 `gate-verdict-wrapper.sh` 捕获，settings 隔离照 `verify-iso.sh` 的 `iso_chain_exit` /
`iso_seed_gate_settings` 做法；所有运行经 `bash tools/lockrun.sh qa-gates -- <cmd>` 串行（本次只有一套产品进程在跑）。

## 1. 构建与二进制身份

一次构建：`bash tools/lockrun.sh qa-gates -- bash build-cmake.sh` → `BUILD_RC=0`（约 5 分钟）。
构建身份 `content=36b94c7b286d35dd7884297c24e26b58d24a7813a8603a525b81fe8114aef303`
（`method=git-clean-v1`, `tree=f25e954f5537`, `dirty=0/0`）。构建日志落 `evidence/cmake-build.log`，该路径被
`.gitignore:31` 忽略，构建后 `git status --porcelain` 仍为空。

运行时记录（每个 `record.txt` 里由 `sha256sum` 现场重算，不是抄构建日志）：

```
EXE_SHA256=32bf24e027e0e7e28c97e1e11dcc845fe73b81946afe84207f3281ca1f6d68fe
PROBE_SHA256=cd774e16e3de5fc3a02a6d1add56f12917ca2efbc13ae0396f09214f5079ce7f
SETTINGS_COPY_SHA256=e44751ee407ae68e19ed404c4bfdf5616197937cdb88b6d8ace10c2d6b1603c0
SETTINGS_FIXTURE_SHA256=e44751ee407ae68e19ed404c4bfdf5616197937cdb88b6d8ace10c2d6b1603c0
VM_PROBE_SHA256=58d4c5c10d219c1981e74988a11b534d5ff06cef2634dee0620a1a30e229237c
```

| 二进制 | 大小 |
|---|---|
| `native/build-nmake/tf2_demo_native.exe` | 3,185,664 B |
| `native/build-nmake/model_pose_probe.exe` | 979,456 B |
| `native/build-nmake/viewmodel_animation_probe.exe` | 1,031,168 B |

## 2. 每次运行的记录夹具（`.scratch`，不进产品树）

`.scratch/qa-gates-2026-11-18/record.sh <tag> <label> <token> -- <cmd>` 每跑一次就做五件事：

1. 把 `native/tests/fixtures/gate-settings.ini` 复制成 `<tag>/settings.in.ini`，分别算 fixture 与副本的 sha256；
2. 运行前后各存一份 `git status --porcelain`（全树 + 只看 `native/tests/fixtures` `evidence` 的计数）；
3. 经 `bash tools/lockrun.sh qa-gates -- bash gate-verdict-wrapper.sh --log ... --token ... --label ... -- <cmd>` 取真 rc；
4. 记 `RC / ELAPSED_MS / TRACKED_BEFORE / TRACKED_AFTER / GIT_STATUS / 三条 exe sha256` 到 `<tag>/record.txt`；
5. OUT 目录内的产物另出一份 sha256 清单（`out-sha256.txt`）。

**settings 计数的口径**：五个门禁里只有 g3 接受 `--settings-file` / `--ui-settings-file`，且它自己
`mktemp -d` 造隔离目录（`playback-error-paths-check.sh:668`、每 case 在 :421 起写 `$ISOW/<case>.settings.ini`）。
g1/g2/g4/g5 都不接受 `--settings-file`：对这四门记「**设置不可隔离**」，并证明它们实际写了哪里（下文逐门给出
OUT 产物清单与 `git status` 零变化）。五个门禁对 fixture 的读取都是 0 次，所以本次记录里
fixture 与 scratch 副本的 sha256 恒等只是**记账**，不构成「喂了设置」的证据——这一点写在总表下方，避免读数被误读。

## 3. 总表

| 门禁 | verdict | rc | 脚本自报检查计数 | 耗时 | 具名负控 | 负控后恢复 | tracked 变化 |
|---|---|---|---|---|---|---|---|
| g1 `class-pose-family-check.sh` | **PASS** | 0 | `classes=9 crouchClasses=9 flinchSequences=14 sampled=40 decoded=40 failed=0` | 40.2 s | PASS→FAIL（40 个 sample 全非有限） | PASS（rc=0，37.1 s） | fixtures/evidence 0/0，`GIT_STATUS=SAME` |
| g2 `player-animation-check.sh` | **PASS** | 0 | `lines=8 bad_move=0 bad_idle=0 bad_parse=0` | 49.6 s | PASS→FAIL（`bad_parse=8`） | PASS（rc=0，45.6 s） | 0/0，SAME |
| g3 `playback-error-paths-check.sh` | 待填 | | | | | | |
| g4 `animation-drive-states-check.sh` | 待填 | | | | | | |
| g5 `viewmodel-animation-check.sh` | 待填 | | | | | | |

「检查计数」一列只抄脚本**自己打印**的计数行，不是断言调用点数量；SKIP 与断言数量都不进这一列（见 §8）。

## 4. g1 `class-pose-family-check.sh`

- 命令：
  ```
  T62_POSEFAMILY_OUT=.scratch/qa-gates-2026-11-18/g1/out \
    bash .scratch/qa-gates-2026-11-18/record.sh g1 class-pose-family POSE-FAMILIES -- \
    bash class-pose-family-check.sh
  ```
- **verdict：PASS（rc=0）**，`WRAPPER-REASON=passed`，`ELAPSED_MS=40235`。
- 读数（脚本自报）：`POSE-FAMILIES classes=9 crouchClasses=9 flinchSequences=14 sampled=40 decoded=40 failed=0`，
  末行 `POSE-FAMILIES=PASS every sampled crouch/flinch sequence decodes and at least one crouch clip moves`。
  即 9 个职业、9 个蹲姿类、14 条 flinch 序列，抽样 40 条全部解码成功、0 失败，且至少一个蹲姿 clip 真在动。
- 输入/输出哈希：`SETTINGS_FIXTURE_SHA256=SETTINGS_COPY_SHA256=e44751ee407ae68e19ed404c4bfdf5616197937cdb88b6d8ace10c2d6b1603c0`。
- 隔离结论：**设置不可隔离**——脚本不接受 `--settings-file`，它只读 MDL（`PROBE=native/build-nmake/model_pose_probe.exe`，
  `:35`；`TF` 硬编码 `:36`），不读 `gate-settings.ini`。它写的位置全部在 `T62_POSEFAMILY_OUT` 下：本次
  `g1/out` 50 个文件 / 428 KB（`demo-sequences.txt`、`demo-crouch-seq*.txt`、`demo-flinch-*.txt` 等）。
- 负控（具名，跑在 scratch 副本上）：`.scratch/qa-gates-2026-11-18/neg/g1-neg.sh` 是门禁的 scratch 副本，
  `diff` 只有一行不同（`:35` 的 `PROBE` 改指向 `neg/probe-tamper.sh`）；负控模式 `MODE=finite0` 把探针输出的
  `finite=1` 全部改成 `finite=0`（T62 F2 的缺陷形态）。
  - 负控前：rc=0 / PASS（见上）。
  - 负控后：**rc=1 / FAIL**，39 s。命名失败文本逐类出现 40 次 `FAIL <class> crouch seq <n> (...): a sampled frame was not finite`，
    计数行 `POSE-FAMILIES classes=9 crouchClasses=9 flinchSequences=14 sampled=40 decoded=0 failed=49`。
  - 恢复后：同一门禁原样重跑（`restore-g1`）rc=0 / PASS，37.1 s，计数回到 `decoded=40 failed=0`。
- 异常：g1 的失败函数只加计数、不即时退出，所以 `failed=49` 大于 `sampled=40`（每类另有 1 条类级汇总失败）——
  这是读数口径，不是重复计数 bug。

## 5. g2 `player-animation-check.sh`

- 命令：
  ```
  PLAYER_ANIMATION_OUT=.scratch/qa-gates-2026-11-18/g2/out \
    bash .scratch/qa-gates-2026-11-18/record.sh g2 player-animation PLAYER-ANIMATION-CHECK -- \
    bash player-animation-check.sh
  ```
- **verdict：PASS（rc=0）**，`ELAPSED_MS=49632`。
- 读数（脚本自报）：`lines=8 bad_move=0 bad_idle=0 bad_parse=0`，末行 `PLAYER-ANIMATION-CHECK=PASS`。
  这 8 行是 E 段的 demo tick 行，D55 的读取器（`:382-392`）把它们全部解析出来，0 行读不出 `advanced=`。
- 隔离结论：**设置不可隔离**（同上：探针-only，不读 `gate-settings.ini`），写的位置只在 `PLAYER_ANIMATION_OUT`：
  `g2/out` 13 个文件 / 68 KB（`class-*.txt`、`demo-ticks.txt` 等）。
- 负控（具名）：`.scratch/qa-gates-2026-11-18/neg/g2-neg.sh` 同为 scratch 副本，`diff` 一行不同（`:46` 的 `PROBE`）；
  负控模式 `MODE=stripadv` 用 awk 把 `animtick mode=demo` 行里的 `advanced=` 字段删掉（D55 要抓的形态）。
  - 负控前：rc=0 / PASS。
  - 负控后：**rc=1 / FAIL**，46 s。命名失败文本正是 `:395` 那条：
    `FAIL E demo printed tick lines whose advanced= field parsed = 8, expected 0`，且 `bad_parse=8 bad_move=0 bad_idle=0`——
    即失败的只有 D55 的判据，不是别的段被带红。
  - 恢复后：原样重跑（`restore-g2`）rc=0 / PASS，45.6 s，`bad_parse` 回到 0。
- 异常：g2 的 STALE-BINARY 检查（`:116-136`）依赖
  `native/build-nmake/CMakeFiles/model_pose_probe.dir/DependInfo.cmake`；本次构建后该文件存在，检查为绿。
  负控副本因为 `PROBE` 指向 scratch 脚本，会额外报 `FAIL STALE-BINARY=1 probe missing dependency list`——
  这是副本的副作用，所以负控的判据只取 `:395` 那条具名行，不把 STALE-BINARY 当成负控证据。

## 6. 负控方法说明（为什么恢复控制用「原样重跑」）

两门的负控都跑在 scratch 副本上，破坏点在 `PROBE` 一行，其余字节与产品树完全相同（`diff` 行数已记在
`.scratch/qa-gates-2026-11-18/neg/`）。恢复控制用**同一门禁脚本原样重跑**（新 OUT、同二进制），而不是把
`MODE=plain` 的透传包装当作恢复：包装脚本的透传路径会带走副本自己的 STALE-BINARY 断言，恢复后的 rc=0
只有换回产品脚本才是干净的证据。产品树里没有任何负控副本（全部在 `.scratch/qa-gates-2026-11-18/neg/`）。

## 7. 待补

- g3 / g4 / g5 三节（命令、读数、负控前后、异常）在本文件后续提交补齐。

## 8. SKIP 清单

（待补：本次没有任何门禁被 Skip；若某门因输入缺失无法执行，会在此单独列，不计入 PASS。）
