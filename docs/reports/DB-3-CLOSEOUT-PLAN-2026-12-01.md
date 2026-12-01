# DB-3 收尾方案（2026-12-01，只读审计）

> 结论：DB-3 的产品代码已合入（`806b1e6c`），收尾**不卡代码**，卡在两个产物：历史基线目录缺失、`.text` pin 过期。离线自检已通过（`DB3-REPLAY-SELFTEST=PASS arms=4 checks=12 mutants=16`；`db3-account.py --selftest` PASS）。

## 1. DB-3 要求

- 把 `skippedMoving` 拆成四账：静态 `drawn` / `dynamic` / `refused-nodraw` / `refused-unknown`，类白名单 Static/Dynamic/NoDrawClip/Unknown，每个 refusal 署名原因。恒等式 `total = drawn + dynamic + refused-nodraw + refused-unknown`；开关只动 dynamic 组。`evidence/E/DB/DB-3-plan.md:7-9,82-86`。
- 门禁：`brush-entity-check.sh`（S1 replay、S2 selftest、S5–S8 四臂、S9a `.text` pin、S9b off==on 帧、S10 变异）。
- 基线：`evidence/E/DB/db3-baseline-20261127/`（LEDGER、BASELINE-PIN、四条 `reason=moving` trace、四臂 BMP/设置/meta）。
- `.text` pin：`tools/db3-text-pin.txt:1`，当前 `78919a44…`；`806b1e6c` 之后有 32 个提交动过 `native/src|include`，必过期。本会话中 `42192c7f`、`4526902d` 改 `.text`；`9cfb44b9`/`b843ee87`/`0e166807`/`4d50fee6` 不改。

## 2. 现状

| 产物 | 位置 | 状态 |
|---|---|---|
| `.text` pin | `tools/db3-text-pin.txt:1` | **过期**（当前 build 实测 `3249eb35…`，另一 build `…`，均 ≠ `78919a44…`） |
| 基线路径 | `brush-entity-check.sh:90` | **死路径**（指向已删除的 `t108-materials` 工作树） |
| 基线数据 | 仅存于 salvage 包 `work/lead/salvage-wt/D_TF2_Native_Worktrees_t108-materials-untracked.tgz` | 可恢复；包内哈希与基线文档完全一致（`LEDGER 25948f21…`、`BASELINE-PIN 187775ea…`、四条 trace sha 一致） |
| 四臂账目 pin | `tools/db3-account.py:83-140` | **有效**（历史 trace，不随产品提交失效） |
| Replay pin | `tools/db3-classify-replay.py:59-116` | **有效**（今日离线 PASS） |

## 3. 恢复与重钉流程

1. 从 salvage 包恢复基线到 `evidence/E/DB/db3-baseline-20261127/`，按 `DB-3-BASELINE-20261127.md:139-160` 校验哈希。**不要在当前 exe 上重采基线**（`DB-3-S1-COMMANDS.md:17-21`：重采会静默重定所有数字）。
2. 离线 S1+S2（无锁）：`python -I tools/db3-classify-replay.py --... --selftest`、`python -I tools/db3-account.py --selftest`；两者今日均 PASS。
3. 单锁窗口：在收尾 HEAD 干净构建，`DB3_EXE=<clean exe> bash brush-entity-check.sh --text-sha > tools/db3-text-pin.txt`，再 `--pin-only --require-pin`。
4. 全门禁：`brush-entity-check.sh` → `BRUSH-ENTITY=PASS scope=full sections=10`；四臂 `DB3-ACCOUNT=PASS`；S9b off==on 帧；S10 四条变异红。
5. 证据落到 `evidence/E/DB/db3-closeout-2026-12-01/`（不得留在 `.scratch`）。
6. 若四臂/`.text` 之外的 A16 数字漂移：**停**，逐项归因，不静默重钉（`MERGE-PLAYBOOK.md:263` R04）。

## 4. 需要所有者拍板

- **A**：恢复历史基线（推荐，唯一不重定数字的路）vs 在当前 exe 重采（会把所有 pin 重定）。
- **B**：106 MB 基线如何存管——git 跟踪，还是外部固定存储 + 校验清单（`.gitignore` + 哈希）。
- **C**：若修复 `.text` 后四臂账目数字漂移，是否授权 F 带归因重钉，还是必须停下等 C/所有者签核。
- **D**：DB-4 按 2026-12-01 15:19 裁决保持 BLOCKED 至 v0.2；13:23 的 DB-4 patch 批准已被该裁决取代，除非所有者显式覆盖。

## 5. 与 DB-4 的边界

DB-3 定义 Dynamic/NoDrawClip 分类与逐模型账本；DB-4 的 `dynamic-brush-check.sh` 需要逐 tick `brush: dyn` 行，产品目前只有一次性 `gpu: world brush dynamic model=` 元数据。DB-3 必须先钉稳，DB-4 才有一个固定的模型集可测；DB-4 维持 v0.2。
