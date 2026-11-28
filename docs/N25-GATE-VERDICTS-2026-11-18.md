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

**settings 口径**：五门里三张产品门禁（g3/g4/g5）都接受 `--settings-file` / `--ui-settings-file`，但隔离程度不同（明细表见 §13）：

- g3：`playback-error-paths-check.sh:668` `ISO_DIR=$(mktemp -d)` + `:669` `trap 'rm -rf'` 清理、`:670` `ISOW=$(cygpath -m "$ISO_DIR")`，
  每 case 在 `:421-422` 用 `$ISOW/<case>.settings.ini` / .ui.ini → **位置隔离**，但**不从 fixture 播种**（文件由产品首次写入）。
- g4：`animation-drive-states-check.sh:90` `mktemp -d`、`:96` `iso_seed_gate_settings`（从 tracked fixture 复制并断言字节）、`:180` 起传参 → **位置隔离 + fixture 种子**。
- g5：`viewmodel-animation-check.sh:225` `mktemp -d`、`:233` `iso_chain_exit`、`:724` 传参，但**没有** `iso_seed_gate_settings` → **位置隔离，未播种**。
- g1/g2：探针-only，脚本不接受任何 settings 参数（`grep -c settings native/tools/model_pose_probe.cpp` = 0）→ 记「**设置不可隔离**」，
  含义是「没有 settings 面」，不是「有面但没隔离」；它们实际只写自己的 OUT（下文逐门列出产物清单与 `git status` 零变化）。

五个门禁里只有 g4 会读 tracked fixture（经 `iso_seed_gate_settings`），g1/g2/g3/g5 的读取次数是 0。所以本次记录里
fixture 与 scratch 副本的 sha256 恒等只是**记账**，不构成「喂了设置」的证据——避免把这一行读成隔离已生效。

## 3. 总表

| 门禁 | verdict | rc | 脚本自报检查计数 | 耗时 | 具名负控 | 负控后恢复 | tracked 变化 |
|---|---|---|---|---|---|---|---|
| g1 `class-pose-family-check.sh` | **PASS** | 0 | `classes=9 crouchClasses=9 flinchSequences=14 sampled=40 decoded=40 failed=0` | 40.2 s | PASS→FAIL（40 个 sample 全非有限） | PASS（rc=0，37.1 s） | fixtures/evidence 0/0，`GIT_STATUS=SAME` |
| g2 `player-animation-check.sh` | **PASS** | 0 | `lines=8 bad_move=0 bad_idle=0 bad_parse=0` | 49.6 s | 内置 3 条（`wrong-tf-root`/`wrong-model`/`nonexistent-sequence`）全 OK + 另加 `MODE=stripadv` PASS→FAIL（`bad_parse=8`） | PASS（rc=0，45.6 s） | 0/0，SAME |
| g3 `playback-error-paths-check.sh` | **PASS** | 0 | `GATE tag=green cases=6 pass=35 red=0 seconds=541` | 541.8 s | PASS→FAIL（`--only NOSUCH`：`cases=0 pass=0 red=1`，具名 `no case (zero assertions is not a pass)`）；PASS→FAIL（`TF2_EXE=model_pose_probe.exe`） | 门禁未被改动（负控走环境变量），基线 PASS 即恢复读数（§7） | 0/0，SAME |
| g4 `animation-drive-states-check.sh` | **PASS** | 0 | `READINGS=PASS`（A 3 条 / B 5 条 / C 5 条）+ `SUMMARY failures=0 controls=4/4` | 3504.4 s（真实）/ 1009.1 s（`--controls-only`） | 内置四条负控 4/4 各自具名 FAIL（§8） | 四条负控跑完后 `--controls-only` 重评仍 `READINGS=PASS`、`controls=4/4` | 0/0，SAME |
| g5 `viewmodel-animation-check.sh` | **FAIL** | 1 | `pinned recordings verified = 1, expected 2`（pin 段早退，§1–§7 未执行；辅助读数见 §9：stdin-safe 副本七段全过，不计入） | 806 ms（首跑）/ 580 ms（复跑） | PASS（基线读数）→FAIL：篡改 pin → `FAIL pinned recording autorecord_...dem has hash 14b4943a8d7e8666..., pinned 04b4943a8d7e8666...`（rc=1，608 ms）；`--playback-speed 2` → `FATAL: --playback-speed is refused by this gate (D59)`（rc=2，391 ms） | 原门禁原样重跑（`g5-recheck`）回到同一基线 `1, expected 2`，rc=1 | 0/0，SAME |

「检查计数」一列只抄脚本**自己打印**的计数行，不是断言调用点数量；SKIP 与断言数量都不进这一列（SKIP 见 §12）。
g5 的 FAIL 是**门禁自身的缺陷**（F-STDIN-1）导致的早退，不是产品回归：同一套二进制下只加 `0</dev/null` 的副本七段全过（§9 辅助读数）。这一句只作归因说明，verdict 仍是 FAIL。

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
- 本门**自带三条负控**，默认不跳过，同一次运行里跑过（`:161-166` 的 `wrong-tf-root` / `wrong-model` / `nonexistent-sequence`）：
  `gate.log:4-7` 是 `=== 1/6 negative controls: each must fail with its named reason ===` 段，三条都是
  `OK   <label> failed rc=2 with 'FAIL player-animation-test reason=...'`——即 g2 的 PASS 本身已含「三条内置负控各自具名失败」。
  下面那条 `MODE=stripadv` 是我另加的**门禁级**负控（打 D55 的 `advanced=` 判据），与内置三条不是一回事。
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

## 7. g3 `playback-error-paths-check.sh`

- 命令（**OUT 必须用仓库相对路径**，原因见 §10 的 F-PATH-1）：
  ```
  PLAYBACK_OUT=.scratch/qa-gates-2026-11-18/g3rel/out \
    bash .scratch/qa-gates-2026-11-18/record.sh g3 playback-error-paths PLAYBACK-ERROR-PATHS -- \
    bash playback-error-paths-check.sh
  ```
- **verdict：PASS（rc=0）**，`ELAPSED_MS=541811`（541.8 s），`WRAPPER-VERDICT=PLAYBACK-ERROR-PATHS=PASS`，
  脚本自报末行 `GATE tag=green cases=6 pass=35 red=0 seconds=541` / `GATE-RESULT=PASS`。
- 读数：`cases=6 pass=35 red=0`。逐 case 由 `out/results.tsv` 记录：
  `A1-missing-demo rc=2`、`A2-default-map rc=0 9s`、`B-freefly-paused rc=0 47s`、`C-forward-seek rc=0 133s`、
  `D-start-paused rc=0 126s`、`E-baseline rc=0 131s`。35 条检查里包含此前在绝对路径运行下变红的
  `D-first` / `D-dup` / `E-timeline`（`events_seen=186`、`scheduled=4615`）。
- settings 隔离：**位置隔离**（`:668` `mktemp -d`、`:669` `trap 'rm -rf'`、`:670` `ISOW=$(cygpath -m "$ISO_DIR")`，
  每 case 在 `:421-422` 写 `--settings-file "$ISOW/$NAME.settings.ini"` / `--ui-settings-file "$ISOW/$NAME.ui.ini"`），
  但**不从 tracked fixture 播种**（这两份 ini 由产品首次写入）。本次 `SETTINGS_FIXTURE_SHA256=SETTINGS_COPY_SHA256=e44751ee...`，tracked 0/0。
- 负控（两条，均在**未修改**的门禁上做最小破坏，破坏面从环境变量进）：
  1. 零断言：`PLAYBACK_OUT=... --only NOSUCH` → **rc=1**，445 ms，具名
     `RED   GATE-CASES  -- --only NOSUCH selected no case (zero assertions is not a pass)`，
     计数 `cases=0 pass=0 red=1`，`GATE-RESULT=FAIL`。即 D56 修的那条判据真的会红。
  2. 错二进制：`TF2_EXE=native/build-nmake/model_pose_probe.exe` → **rc=1**，123159 ms，`GATE-RESULT=FAIL`
     （产品门禁不接受探针二进制）。
  `--only NOSUCH` 那条是「零断言不算通过」的正面证据：门禁不把空集当 PASS。
- 异常（本次最重要的现场）：**第一次运行是 FAIL（rc=1，`ELAPSED_MS=645210`，`cases=6 pass=16 red=19`），
  19 条红行的数值位全空**（`tick=` / `saw=` / `scheduled=` / `events_seen=`），并伴随
  `playback-error-paths-check.sh: line 285: [: : integer expected`（`:285` 的 `[ "$S0" -ge "$LO" ]` 在 `S0` 为空时未加引号）。
  归因：那次 `PLAYBACK_OUT` 用了绝对 MSYS 路径（`/d/...`），而 `:423` 把 `TF2_NATIVE_TRACE=$O.trace` 交给原生二进制，
  MSYS 只转换 argv、**不转换环境变量值**，trace 静默不落盘，读数端读到空 → 红。把 OUT 换成仓库相对路径后同一二进制
  35/35 全绿；把 OUT 换成相对路径的单 case 复现（`--only A2`）也立刻产出 `out/green-A2-default-map.trace`（120,424 B）并 PASS。
  结论：这是**门禁的路径处理缺陷**（F-PATH-1），不是产品回归；16 条在缺 trace 时仍 PASS 的断言多为「缺席型」，
  所以 `pass=16` 不能当作部分通过来读。

## 8. g4 `animation-drive-states-check.sh`

- 命令（OUT 同为仓库相对路径）：
  ```
  T84_STATES_OUT=.scratch/qa-gates-2026-11-18/g4/out \
    bash .scratch/qa-gates-2026-11-18/record.sh g4 animation-drive-states ANIMATION-DRIVE-STATES -- \
    bash animation-drive-states-check.sh
  ```
- **verdict：PASS（rc=0）**，`ELAPSED_MS=3504432`（58.4 min），`WRAPPER-VERDICT=ANIMATION-DRIVE-STATES=PASS`。
- 读数（脚本自报）：`READINGS=PASS`，A 段 3 条 / B 段 5 条 / C 段 5 条。9 次产品运行全部 `rc=0`，
  每张见证帧 2,582,406 B，tick 依次为：default 16780、legacy 16780、legacy-crouch 14765、states-flinch 16780、
  states-flinch-repeat 16780、states-crouch 14765、states-crouch-b 14800、states-cover 20000、early 12000。
  关键读数：default 帧与 legacy 帧 md5 相同（`b3941319ef9b68355debc19f42cae761`），且 legacy trace 仍有 T61 行
  （`anim: pick` ×7、`animsum` ×11080）；states trace 命名 `state=flinch` ×24、播放 `a_flinch` 帧 ×18194；
  crouch 层确实上屏（`e869c91a035cd95d712db80ed95ae6e0` ≠ legacy `9736c055dd35caf70c459c7aa6035aca`，同一 tick 14765）；
  C 段峰值（10551 个 `animdsum` 帧）crouch=2、crouchwalk=2（tick=11355）、flinch=7、flinchStarts=7（tick=12016）、fallback=10；
  末帧 tick=29526 crouch=1 crouchwalk=0 flinch=5 flinchStarts=0 fallback=5。
- settings 隔离：**完整且用 fixture 种子**。`:90` `ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-iso.XXXXXX")`、`:93` `iso_chain_exit`、
  `:96` `iso_seed_gate_settings "$ISO_DIR"`（`verify-iso.sh` 里从 tracked fixture 复制并断言字节）、`:180` 起
  `--settings-file "$ISO_SETTINGS"` 传给产品。
- 负控（门禁**内置**四条，用 `--controls-only` 复用同一 OUT 跑；每条都是「最小破坏 + 具名失败」）：
  1. `1-flinch-renamed` → `FAIL C no trace line names state=flinch`
  2. `2-flinch-stripped` → `FAIL B the states trace never names state=flinch (state lines x0, a_flinch frames x0)`
  3. `3-crouch-as-legacy` → `FAIL B the crouch layer did not reach the frame: states and legacy are byte-identical at tick 14765 (9736c055... vs 9736c055...)`
  4. `4-dsum-stripped` → `FAIL C no animdsum line in the cover run trace`

  终行 `SUMMARY failures=0 controls=4/4`：四条全部**按各自理由**失败，不是同一条判据重复报红。
- 负控后恢复：`--controls-only` 跑完四条破坏后重新评估读数，仍 `READINGS=PASS`、`controls=4/4`
  （`RC=0`，`ELAPSED_MS=1009143`）；本门自带复制/还原，不依赖外部恢复。
- 异常：`--controls-only` 每条控制都复制一次 5.7 GB 的 OUT，16.8 min 基本花在复制上；这是耗时口径，不是失败。

## 9. g5 `viewmodel-animation-check.sh`

- 命令：
  ```
  VIEWMODEL_ANIMATION_TRACE_DIR=.scratch/qa-gates-2026-11-18/g5/traces \
    bash .scratch/qa-gates-2026-11-18/record.sh g5 viewmodel-animation VIEWMODEL-ANIMATION -- \
    bash viewmodel-animation-check.sh
  ```
- **verdict：FAIL（rc=1）**，`ELAPSED_MS=806`（复跑 `g5-recheck`：rc=1，580 ms，读数相同）。脚本自报：
  ```
  === 0/7 pinned inputs ===
    OK   autorecord_2026-08-08_21-43-59.dem pinned (146853666 bytes, 14b4943a8d7e8666...)
    FAIL pinned recordings verified = 1, expected 2
    FAIL the matcha recording was not identified by the pin file
  VIEWMODEL-ANIMATION=FAIL (a pinned recording could not be resolved)
  ```
  即门禁在 pin 段（`:429-468`）就早退，**§1–§7 七段检查全部未执行**（见 §12 SKIP），因此本门本次没有任何
  「检查通过数」可报；唯一读数就是上面的 `1, expected 2`。
- 输入其实是好的：两个 pin 文件都在、大小与 sha256 与 pin 文件一致（独立复核脚本 `pin-probe.sh` 用同样的四字段循环读出
  `PINNED=2`）。失败的是**门禁读不到第二行**：`bash -x` 里 `:429` 的 `read` 执行了 33 次（文件正好 33 行），
  第 33 次读直接返回非零、循环停在 32 次迭代；而循环结束后重新打开同一文件，`sed -n 33p` 能读出那条 matcha 行。
- 归因（缺陷 F-STDIN-1，证据链见 §10）：`:444` 在 `while read ... done < "$INPUTS"` 的循环体里跑
  `actual_sha=$(sha256sum "$path" | cut -d' ' -f1)`；本机 shell 的 coreutils 是 winuxcmd 层里的原生 exe，
  **管道左端会读掉循环的 stdin**（fd 0 = pin 文件），于是第一行处理完、文件位置已在 EOF。
  逐因子复现（同一 pin 文件、同一循环）：循环体为空 / 只有 `stat` / 只有 `sha256sum "$path"` → 都是 33 行；
  只有 `sha256sum|cut`、`sha256sum|awk`、`sha256sum|cat` → 32 行；给左端加 `0</dev/null`（`sha256sum "$path" 0</dev/null | cut ...`）
  或只给右端加 → 又回到 33 行。所以这不是 pin 文件、不是路径、也不是 `cut` 的问题，是**管道左端的 stdio 归属**。
- **辅助读数（不是本门的 verdict）**：为了确认「pin 早退是唯一阻断」，把门禁复制到 `.scratch/qa-gates-2026-11-18/g5-diagfix.sh`，
  `diff` 只有三处差异：`:81` 的 `cd` 目标、`:232` 的 `source verify-iso.sh` 改为绝对路径（副本放 scratch 的必要适配）、
  以及 `:444` 管道左端加 `0</dev/null`。用同一套二进制（`EXE_SHA256` 仍为 `32bf24e0...`，mtime 未变）跑完，结果是
  `WRAPPER-VERDICT=VIEWMODEL-ANIMATION=PASS`、**rc=0**、`ELAPSED_MS=1623405`（27.0 min），七段全过：
  `=== 0/7 ... ===` 到 `=== 7/7 ... ===`，`pinned recordings verified = 2`（两条 pin 都读到），全文 158 条 `OK`、0 条 `FAIL`；
  §7 的五个探针变异全部让读数动了（`mutation census-skip-viewmodel` / `sequence-frozen` / `field-supply-collapse` /
  `cycle-invented` / `model-class-flip`），末行 `OK   probe mutations that moved a reading = 5` + `OK   probe mutation controls that held = 5`。
  这条读数说明 F-STDIN-1 是**唯一的阻断**，改一行即可让本门跑完全部七段；但它**不改变 verdict**（产品树里的门禁仍然只读到 1/2 并早退），
  按「如实记账」的原则单独列在这里，不作为 g5 的 PASS 依据。该次 `GIT_STATUS=CHANGED` 的原因是运行期间我自己改了
  `docs/N25-GATE-VERDICTS-2026-11-18.md`（`git status --porcelain` 只有这一行 ` M docs/...`），`TRACKED_BEFORE=TRACKED_AFTER=0` 不变。
- 负控（两条；副本只在路径解析行上适配，见下方「副本说明」）：
  1. 篡改 pin 哈希：`INPUTS` 指向 scratch 副本 `pin-tampered.txt`（只把 POV 行的 sha256 前 8 位 `14b4943a`→`04b4943a`），
     → **rc=1**，608 ms，具名
     `FAIL pinned recording autorecord_2026-08-08_21-43-59.dem has hash 14b4943a8d7e8666..., pinned 04b4943a8d7e8666...`，
     随后 `pinned recordings verified = 0, expected 2`。即 pin 校验对「内容变了」是真的有感，且报的是名字+前后哈希。
  2. D59 拒绝：`bash viewmodel-animation-check.sh --playback-speed 2` → **rc=2**，391 ms，具名
     `FATAL: --playback-speed is refused by this gate (D59): max_frames is asserted as an exact clip length (0/31/61) ...`
     （`:106-107`）。这是 N25 修 D59 的那一条，退出码与文本都对。
- 恢复：篡改 pin 的负控把 `INPUTS` 指回 tracked pin 后，原门禁原样重跑（`g5-recheck`）回到**同一基线**
  `1, expected 2`（rc=1）——基线本身带着 F-STDIN-1，所以恢复读数只能到基线，不能到 PASS。
- settings 隔离：**位置隔离、未用 fixture 种子**。`:225` `ISO_DIR=$(mktemp -d "${TMPDIR:-/tmp}/tf2-iso.XXXXXX")`、
  `:227-228` `ISO_SETTINGS` / `ISO_UI`、`:233` `iso_chain_exit`、`:724` 把两者传给产品；但**没有** `iso_seed_gate_settings`，
  所以隔离目录里没有从 tracked fixture 复制的种子（g4 有，见 §8）。这是本门与 g4 的差异，记在 §13。
- 副本说明（负控与诊断用，全部在 `.scratch`，产品树零改动）：`viewmodel-animation-check.sh:81` 会 `cd "$(dirname "$0")"`，
  所以放在 scratch 目录里的副本必须先适配两行路径解析（`:81` 改成 cd 到仓库根、`:232` 用绝对路径 source `verify-iso.sh`），
  否则副本会以「FATAL: missing input」这种与负控无关的理由退出。本次所有 g5 副本只在这两行 + 负控自身的破坏点上有差异；
  `--playback-speed` 那条负控直接跑**产品树里的原脚本**，不需要副本。

## 10. 本次发现的缺陷（两条，均未改产品代码）

### F-PATH-1：门禁把 MSYS 路径交给原生进程的**环境变量**通道，trace 静默不落盘

- 现象：`PLAYBACK_OUT` / `T84_STATES_OUT` 取绝对 `/d/...` 时，g3 的 19 条 trace 读数全空并触发
  `:285: [: : integer expected`；g4 在同样条件下也读不到 trace。
- 机制：产品用 `GetEnvironmentVariableW(TF2_NATIVE_TRACE)` 打开 trace（`native/src/main_trace.cpp:84`）；
  MSYS 只把 **argv** 里的路径转换成 Windows 形式，**不转换环境变量值**。`playback-error-paths-check.sh:423`
  （`TF2_NATIVE_TRACE=$O.trace`）与 `animation-drive-states-check.sh:179`（`TF2_NATIVE_TRACE="$trace"`）
  把 `$OUT` 派生值直接交给产品，`/d/...` 被按字面打开失败，trace 不落盘且**没有错误**——失败看起来像「产品没输出」。
- 已有修法可照抄：`viewmodel-animation-check.sh:234-241` 先 `ROOT=$(cygpath -m "$(pwd)")` 再拼 trace 路径，注释也写了原因。
  g3/g4 没有这一步。
- 规避方式（本次采用）：覆盖 OUT 一律用仓库相对路径（`cd` 到仓库根再跑），让派生路径保持相对 → 产品能打开。
  这不是门禁的修复，只是不给它踩坑的机会。

### F-STDIN-1：winuxcmd 层 coreutils 在管道左端会读掉循环 stdin

- 现象：g5 的 pin 循环（`:429-457`，`done < "$INPUTS"`）只能处理 33 行里的前 32 行；第 33 次 `read` 得到 EOF，
  于是 matcha 那行永远读不到，门禁按「pin 缺失」失败并早退。
- 机制与证据：循环体 `:444` 的 `sha256sum "$path" | cut -d' ' -f1` 里，**管道左端继承了循环的 fd 0（pin 文件）并把它读空**。
  本机 coreutils 来自 winuxcmd 层（`command -v sha256sum` →
  `.../niubash-prepared/<hash>/winuxcmd/usr/bin/sha256sum.exe`）。
  复现矩阵（循环体换成下列命令，其余相同，读同一个 33 行 pin 文件）：
  `:` → 33；`stat -c%s "$path"` → 33；`sha256sum "$path"` → 33；`sha256sum "$path" | cat` → 32；
  `sha256sum "$path" | awk '{print $1}'` → 32；`sha256sum "$path" | cut -d' ' -f1` → 32；
  `sha256sum "$path" 0</dev/null | cut -d' ' -f1` → 33。
- 影响面：五个门禁里只有 g5 用「`done < file` + 循环体管道」的组合（`grep -n 'done <'` 只在这个文件命中 `:457`）；
  g2 的两处循环用进程替换（`done < <(sed ...)` / `done < <(grep ...)`），本次读数正常（§5）。
- 规避建议（不改代码，写进缺陷）：门禁里凡是「读文件驱动的循环体里有外部管道」，左端显式 `0</dev/null`，
  或用 shell 内建（`${var%% *}`）代替 `| cut`。产品侧无可改项——这是门禁宿主环境的问题。

## 11. 运行环境说明

- 所有门禁运行都经 `bash tools/lockrun.sh qa-gates -- ...` 串行；同一时间只有一套产品进程。
- 期间观察到**另一张卡**已经在跑产品：`n17-draw` 在 `D:/TF2_Native_Worktrees/t105-n17draw` 跑 `tf2_demo_native.exe`
  （它自己的 lock，不共享本卡的锁）。这是跨卡并发，不是本卡起了第二个进程；本次未因此改动任何读数。
- 队列 v1（`.scratch/qa-gates-2026-11-18/run-g4-g5.sh`，用绝对 OUT）在 g4 第 4 个 run 时被中止，
  `.scratch/verify-all.lock.d` 留下 pid 15776；随后两次调用被 `VERIFY-LOCK=FAIL` 拒绝，等心跳过期后自愈。
  队列 v2（`run-queue-v2.sh`）改用仓库相对路径重跑，g4/g3 的 verdict 都来自 v2 之后的运行。

## 12. SKIP 清单（不计入 PASS）

| 项 | 门禁 | 为什么没跑 | 是否影响 verdict |
|---|---|---|---|
| `--mutation-judge` 模式 | g3 | 需要变异并**重建**产品二进制，超出本卡「一次构建、同一套二进制」的约束 | 不影响：正常模式 35/35 已判 PASS；变异模式单独列为未执行 |
| §1–§7 全部七段（产品树门禁） | g5 | pin 段在 F-STDIN-1 下早退（`:429-468`），未进入后续检查 | **影响**：g5 verdict 只能是 FAIL，且不含任何检查通过数。辅助证据：只加 `0</dev/null` 的 scratch 副本七段全过（158 条 `OK` / 0 `FAIL` / 1623 s，见 §9），说明这是唯一阻断，但那条读数不计入 verdict |

除上表外没有门禁被跳过（不存在「输入缺失所以不跑」的情形：g5 的两个 pin 输入都在，卡住的是读取方式）。

## 13. 未做到的隔离（汇总）

| 门禁 | settings 隔离 | 说明 |
|---|---|---|
| g1 | **不可隔离** | 探针-only（`:35` `PROBE=model_pose_probe.exe`），脚本无任何 settings 参数，探针源码里 `grep -c settings` = 0；它不接触 settings，所以「不可隔离」在此等于「无 settings 面」 |
| g2 | **不可隔离** | 同上（`:46`） |
| g3 | 位置隔离（**未**从 fixture 播种） | `:668` `mktemp -d` + `:669` `trap` 清理 + `:670` `cygpath -m`，每 case `:421-422` 独立的 settings/ui 文件；两份 ini 由产品首次写入，不是从 fixture 复制 |
| g4 | **完整**（位置隔离 + fixture 种子） | `:90` `mktemp -d`、`:96` `iso_seed_gate_settings`（复制 + 断言字节）、`:180` 传参 |
| g5 | **位置隔离，未用 fixture 种子** | `:225` `mktemp -d`、`:233` `iso_chain_exit`、`:724` 传参；缺 `iso_seed_gate_settings`，隔离目录里没有从 `native/tests/fixtures/gate-settings.ini` 复制的种子 |

## 14. 交付物与可复现入口

- 记录目录：`.scratch/qa-gates-2026-11-18/`。每门一个 tag：`g1`、`g2`、`g3`（OUT 在 `g3rel/out`）、`g4`、`g5`、`g5-recheck`、
  `g5-neg-hash`、`g5-neg-speed`、`g5-diag5`；g1/g2 的负控副本在 `neg/`。
- 每份 `record.txt` 都带 `RC / ELAPSED_MS / SETTINGS_*_SHA256 / TRACKED_BEFORE / TRACKED_AFTER / GIT_STATUS`
  与三条二进制 sha256；`gate.log` 是门禁原样输出（`gate-verdict-wrapper.sh` 只追加自己的分类块）。
- 产品树零改动：每次运行的 `TRACKED_BEFORE=TRACKED_AFTER=0`、`GIT_STATUS=SAME`，提交前再跑 `bash tools/audit-tree.sh`。