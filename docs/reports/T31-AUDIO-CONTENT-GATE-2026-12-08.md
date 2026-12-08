# T31 — verify-audio-content.sh 在新衰减模型下的重钉

- 任务：task-31（收尾 task-26 的配套门禁；lead 裁决见 m00602）
- 分支/worktree：`task/audio-falloff` @ `D:/TF2_Native_Worktrees/t131-audio-falloff`
- 基线：`b518d0d5`（task-26 提交）
- 日期：2026-12-08
- 改动范围：`verify-audio-content.sh`（断言/文案/变异）、`evidence/t31-audio-content/assertion-selftest.sh`（新增，门禁自测）、本报告
- **没有改产品代码**（native/ 下零改动）

## 0. 状态

```
断言层（门禁自测）：PASS   17/17 case，13/13 变异 CAUGHT
端到端（真录像）：NOT RUN  本机缺 pinned 录像，1/5 输入检查即 FAIL(rc=1)
```

一句话：**更新的断言已证明「认新模型、拒旧模型」，但没有任何一条产品读数是在本机新跑出来的**。task-26 的模型变更本身有产品级证据（见 §4.3），本任务没有为它补新的产品观测，也不声称补了。

## 1. 基线状态（要求 1）

### 1.1 本机：改前改后同一条 FAIL，这是输入缺失，不是红转绿

```
$ bash verify-audio-content.sh --no-build
=== 1/5 incremental build (skipped: --no-build) ===
=== 1/5 pinned inputs ===
  FAIL input[autorecord_2026-07-16_12-41-] (absent: D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/demos/autorecord_2026-07-16_12-41-25.dem)
  FAIL inputs: no usable pinned recording, so nothing below can be read
VERIFY-AUDIO-CONTENT=FAIL (no pinned input)
rc=1
```

输入检查在 1/5，早于所有 pin：所以本机**改前也是这条 FAIL**，改后还是它。这条读数对「基线红/绿」没有信息量，如实标 NOT RUN。

### 1.2 基线绿的历史证据（tracked，基线 `a81e4e8b` 已含）

`evidence/t31-audio-content/gate-device.log`（有录像的机器上跑的旧门禁）：

```
gate-device.log:52  assertions_ok=39 assertions_bad=0
gate-device.log:82  mutations_caught=25 mutations_total=25
gate-device.log:84  VERIFY-AUDIO-CONTENT=PASS (assertions_ok=39 mutations=25/25)
```

同一目录下的原始捕获证明该 PASS 的含义正是旧 pin：

```
mp3-events-null.txt    : tick=4650 ... seconds=1.384 outcome=inaudible
mp3-events-device.txt  : tick=4650 ... seconds=1.384 outcome=inaudible
null-run-readings.txt  : soundEventsMp3Played=0 soundEventsMp3Skipped=1 soundEventsMp3Inaudible=1 soundEventsInaudible=1267
device-run-readings.txt: soundEventsMp3Played=1 soundEventsMp3Skipped=0 soundEventsMp3Inaudible=1 soundEventsInaudible=1267
```

即：**基线 = 绿 + 钉着「远水花被硬静音」**。T26 之后这条契约反了，旧 pin 变成回归。

## 2. 为什么 pin 必变：结构性证明，不依赖新观测

链条（全部在 native/ 里可查）：

1. `native/src/audio_player.cpp:594`：`if (!resolved || lastSpatialMix_.isSilent()) {` —— 这是 **inaudible 的唯一入口**（:596-601 里 `eventsInaudible++ / mp3EventsInaudible++ / observe("inaudible")`）。
2. `native/include/audio_timeline.h:101`：`bool isSilent() const { return gain == 0.0f; }` —— 只认 gain 恰为 0，volume 不参与。
3. 旧默认 `computeSpatialMix`（`native/src/audio_timeline.cpp:123-133`）：`audio_timeline.cpp:132 if (!std::isfinite(distance) || distance >= maxDistance) return {};` —— 返回空（gain=0）当且仅当距离 ≥ maxDistance(=2048) 或坐标非法。
4. 因此 **旧 pin 的 inaudible 本身就是一条硬事实**：tick 4650 那条水花 origin 有限，且距离 ≥ 2048（若 <2048，旧模型给的是 >0）。这条不靠新跑，靠旧读数反推。
5. 新默认 `computeSpatialMixSourceLevel`（`native/src/audio_timeline.cpp:164-192`）：只对非法输入返回空；合法输入恒 `audio_timeline.cpp:192 result.gain = relative > 0.1f ? std::min(1.0f / relative, 1.0f) : 1.0f;`，即 gain>0。
6. 于是同一事件新模型下 `isSilent()==false`：null 跑走 `audio_player.cpp:626-629` 的 `observe("skipped")`，device 跑走 `audio_player.cpp:617-624` 的 `observe("played")`。

结论：**4650 从 inaudible 变成 skipped(null)/played(device) 是模型变更的必然结果**。继续钉 inaudible=1 等于把「2048 clamp」钉成契约，与 REF-ADOPTION:51/60/63 记录的 shipped 曲线冲突。7675 那条（本身已在外侧、旧 pin 就是 skipped/played）不变。

## 3. 改了哪五处（要求 2）

| # | 位置（现行行号） | 旧 | 新 | 依据 |
|---|---|---|---|---|
| 1 | `verify-audio-content.sh:34-39` | 无 | 新增 T26/T31 NOTE：默认是 level-aware 逆距离、resolved 事件不再硬静音、两档 inaudible=0；并写明「再钉 inaudible=1 现在是回归」 | §2 |
| 2 | `:128-135` 段 pin | null 4650 `…1.384|inaudible`；device 4650 `…1.384|inaudible` | null `…1.384|skipped`；device `…1.384|played`。7675 两条不动（`skipped`/`played`）。tick/index/name/pcmBytes/seconds **一个字段都没改** | §2 |
| 3 | `:299-300`（null 段文案）、`:432-433`（device 段文案） | 「the out-of-range one is named inaudible」类的旧措辞 | 「the null sink skips both, including the far one the old clamp used to mute」/「both events played on device 6, including the far one …」 | 让 PASS 行自己说清新契约 |
| 4 | `:304-307` null 四计数；`:440-444` device 四计数 | played=0/skipped=1/inaud=1；device played=1/skipped=0/inaud=1 | played=0/skipped=2/inaud=0；device played=2/skipped=0/inaud=0。两条 `seen = played+skipped+failed+inaud` 恒等式保留 | §2 + 计数定义（`audio_player.h:194-196`：inaudible 是 missing 的子集） |
| 5 | `:573-583` null 变异；`:595-600` device 变异 | `null-inaudible-name`（`s/outcome=inaudible/outcome=skipped/`）、`null-skips s/…Skipped=1/`、`null-inaudible-count s/…Inaudible=1/`；`device-inaudible`（`s/outcome=inaudible/outcome=played/`）、`device-mp3played s/…Played=1/` | 删 `null-inaudible-name`；新增 `null-far-silenced` = `s/seconds=1.384 outcome=skipped/seconds=1.384 outcome=inaudible/`；`null-skips` 改成 `…Skipped=2/…Skipped=1`；`null-inaudible-count` 改成 `…Inaudible=0/…Inaudible=1`；`device-inaudible` → `device-far-silenced`（`s/seconds=1.384 outcome=played/seconds=1.384 outcome=inaudible/`）；`device-mp3played` 改成 `…Played=2/…Played=1` | 新 pin 下「变异必须被抓住」，锚点用 `seconds=1.384`（两条记录唯一可区分处），避免 `outcome=` 这种两行共用的锚 |

附带修正：`:437-439` 的注释原写「played=1 / skipped=0 instead of played=0 / skipped=1」，与新 pin 不符，已改成 played=2/skipped=0 vs played=0/skipped=2。

**变异总数保持 25**（null 8 + device 5 + 内部 12），没有用「新加一条变异」冒充工作量。

## 4. 证据（要求 3）

### 4.1 断言层自测：`evidence/t31-audio-content/assertion-selftest.sh`（新增）

设计要点：**不复制门禁逻辑**。

- `null_checks`/`device_checks` 及其依赖（`fld`/`jval`/`mp3_core_rows`/`mp3_segments`/`trace_window_hidden`）由 awk 从**活的** `verify-audio-content.sh` 里按函数名抽出（`index($0, name "() {") == 1`，不写正则转义），函数消失则抽空、所有 case 直接红。
- 两个 pin 用 `sed -n "/^EXPECTED_NULL_SEGMENTS='/,/'$/p"` + `eval` 从脚本里读，脚本里自己的副本不会被自测悄悄修正。
- 三个 fixture 是新模型 null/device 与**旧模型** null/device 的 trace 片段；旧片段逐字来自上面 tracked 的 `mp3-events-null.txt` / `mp3-events-device.txt` / `*-run-readings.txt`。
- 不需要产品、不需要录像，纯文本。

结果（`bash evidence/t31-audio-content/assertion-selftest.sh`，rc=0）：

```
=== T31 assertion self-test: the gate's own 3/5 and 5/5 checks ===
  CASE=PASS null-new-model           green as expected
  CASE=PASS device-new-model         green as expected
  CASE=PASS null-old-model-rejected  red as expected (2 assertions)
  CASE=PASS device-old-model-rejected red as expected (2 assertions)
=== the gate's mutation list, applied to the new-model traces ===
  CASE=PASS null-outcome             ... (13 条全 PASS)
  CASE=PASS device-attempts          red as expected (1 assertions)
cases_ok=17 cases_bad=0
ASSERTION-SELFTEST=PASS cases=17
```

覆盖：新模型两跑绿（= 新 pin 自洽）；旧模型两跑各 2 条断言变红（= **把模型改回 2048 clamp，门禁必红**）；门禁自己的 13 条 null/device 变异逐条 CAUGHT。

边界：这是**门禁自测**。它证明「更新后的断言接受新模型输出、拒绝旧模型输出」，**不**证明产品真的输出了新模型输出。

### 4.2 端到端：NOT RUN

- 命令：`bash verify-audio-content.sh --device`
- 阻断点：`verify-audio-content.sh:166` 的 1/5 输入检查 → `VERIFY-AUDIO-CONTENT=FAIL (no pinned input)`，rc=1（§1.1 原样输出）。
- 缺的文件（`evidence/t31-audio-content/content-inputs.txt:21` 原文）：
  `5509069 5e0b1fe8d97247ee327c9dc575e492af875c0c2554a42f8097619a8d7ed81cbd steam autorecord_2026-07-16_12-41-25.dem`
  root=`steam` ⇒ 应落在 `$TF/demos/`。
- 已搜过：`D:/TF2_Demo_Player`（含 `testdata/demos`）、`E:/demo测试`、`D:/_shared`、steam `tf/demos` —— 均无此文件。
- 补齐后一条命令即可闭合：把文件放到 `$TF/demos/`，跑 `bash verify-audio-content.sh --device`（默认先 build 4 个目标：`audio_scheduler_probe sound_content_map_probe winmm_sink_probe tf2_demo_native`）。

### 4.3 产品层旁证（来自 task-26，不是本任务新读数）

同一次模型变更在**可用**录像 `autorecord_2026-06-16_21-42-44.dem`（cp_sultry POV）上的 A/B（T26 报告，提交 `b518d0d5`；`--playback-speed 4 --audio-device 6`）：

| tick | 改前（DIAG-AUDIO-18.2 §:40 读数 / 基线 build） | 改后（T26 提交 b518d0d5） |
|---|---|---|
| 1200 | seen=110 played=60 skippedVoice=30 missing=17 inaudible=17 | played=77 missing=0 inaudible=0 |
| 3000 | — | played=399 skippedVoice=98 inaudible=0 |

方向与预期一致（inaudible 归零、played 上升），但这段录像**被播事件 level 全 0**（默认档与 `--audio-spatial reference` 的计数完全相同）⇒ 它只能说明「兜底 60 dB 路径不再静音」，不能说明 level≠0 录像的行为。

## 5. 影响边界与 UNVERIFIED（要求 4，别读成「什么都没变」或「全都变好」）

1. **响度不等于可闻**。新模型对 d≥2048 的事件给的是 `gain = min(1, 36·10^((level-60)/20)/d)`；若 level=0（未记录）走 60 dB 兜底，则 d=2048 处 gain=36/2048=**0.0176（约 −35 dB）**，d=4096 处减半。旧门禁钉的是**分类**（inaudible/played），新门禁钉的仍是分类。这些事件现在是「played，但很小声」。所以本门禁**不**声称它们变得听得见。
2. **cp_well 整跑规模**：基线 `soundEventsInaudible=1267`（`soundEventsMissingResource=1546` 的子集，总 `soundEventsScheduled=4989`）。若这些全由旧 clamp 造成，改后 null 跑 inaudible→0、missing→279、device 跑 `events_played`/`audio_device_opened` 从 1828 升到约 3095。**具体数字 UNVERIFIED**（没有录像，一条都没新跑）。
3. **不是「必为 0」**：`computeSpatialMixSourceLevel` 对**非有限/缺失输入**仍返回空（`audio_timeline.cpp:166-173` 的守卫）⇒ 若个别事件坐标非法，仍会 inaudible。因此我**没有**把整跑 `soundEventsInaudible=0` 写死成 pin（那是过强断言，会把未来真实录像里的非法坐标变成假红）。
4. **device 跑有真风险**：played/opens 从 1828 涨到约 3095，意味着 7700 tick 内 3095 次 WinMM open；若部分 open 失败，`:465-468` 的 `opens_ok == attempts` 会红。**UNVERIFIED**，只能真跑。
5. **「真实录像 level≠0 有多常见」= UNVERIFIED**。样本只有 cp_well 一条 inaudible 事件，而且 trace **不打印 soundLevel** ⇒ 连它的 level 值都无法从历史读数反推。全仓没有任何 level 分布数据。
6. 旧 pin 的 PASS 只说明「有一个事件被判 inaudible」，不说明它听起来如何；新 pin 同理。

## 6. 没做的事（边界）

- 没碰 `native/` 任何文件；模型行为完全沿用 task-26 的 `b518d0d5`。
- 没重钉 `verify-audio.sh` 的 `assertions_ok=117 assertions_bad=39`（lead 裁决：pre-existing，另案追漂移；39 条里 2/6 probe 段零红，其余为 timeline census / content map / corpus slice 的 pinned 计数漂移 + 缺录像 + partial rows）。
- 没改 CLI `--audio-spatial linear|reference` 的命名（lead 裁决：本轮不改；`audio_player.h` 的 naming-debt 注释保留）。
- 没把整跑 `soundEventsInaudible` 钉成 0（理由见 §5.3）。
- 新自测放在 `evidence/t31-audio-content/`，不参与 `gate-lint.sh`（它只扫 repo 根 `*.sh` 与 `tools/*.sh`）也不参与 `gate-registry-check.sh`（repo 根 `*-check.sh`）。这是有意的：它是证据/自测，不是产品门禁链的一环。

## 7. 复现

```bash
# 断言层（不需要产品、不需要录像）：PASS 17/17
bash evidence/t31-audio-content/assertion-selftest.sh

# 端到端（需要 pinned 录像）：本机 NOT RUN
bash verify-audio-content.sh --no-build      # 本机 = FAIL (no pinned input) rc=1
bash verify-audio-content.sh --device        # 有录像时的完整跑法

# 语法/lint（我改的是 repo 根脚本，必须过）
bash -n verify-audio-content.sh
bash tools/gate-lint.sh
```

## 8. 碰过的行号汇总

| 文件 | 行 |
|---|---|
| `verify-audio-content.sh` | 34-39（新增 NOTE）、128-135（pin）、299-300、304-307、432-433、437-444、573-583、595-600 |
| `evidence/t31-audio-content/assertion-selftest.sh` | 新增，全文件 |
| `docs/reports/T31-AUDIO-CONTENT-GATE-2026-12-08.md` | 新增（本文件） |

## 9. 需要所有者拍板

1. 是否由我（拿到 `autorecord_2026-07-16_12-41-25.dem` 后）跑端到端 `--device`，把 §5.2 的 1267→0 与 1828→~3095 变成实测。
2. 是否接受「分类从 inaudible 变 played、但增益可能只有 −35 dB 量级」作为当前契约；若不接受，需要产品侧区分「已播放」与「可闻」，那是另一个任务（产品代码，不在 task-31 scope）。
3. 是否要在 trace 里加 `soundLevel` 字段（产品代码，另一个任务），否则「level≠0 到底多常见」永远只能 UNVERIFIED。
