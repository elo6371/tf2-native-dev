# T26 — §18.2 声音距离衰减：把逐音效 soundlevel 接进衰减曲线（2026-12-08）

**状态：代码已改、门禁已红→绿、A/B 已跑（见 §6）；verify-audio-content.sh 不可运行（缺 pinned 输入，非本次改动所致），其断言面需其所有者同步 —— 见 §7.2。**

| 项 | 值 |
| --- | --- |
| 分支 / worktree | `task/audio-falloff` @ `D:/TF2_Native_Worktrees/t131-audio-falloff` |
| 基线 | `a81e4e8b`（`task/merge-all`，`git rev-parse --short HEAD` 实测） |
| 提交 | 分支 `task/audio-falloff` 上单一提交 `fix(audio): drive distance falloff from each event's svc_Sounds level`（含本报告与两个门禁文件；不在此处钉 SHA——amend 会改 SHA） |
| 可执行 | `native/build-nmake/tf2_demo_native.exe`，4,838,912 B，sha256 `f873ffc6f97efaba3e1ba681bd95d481c4261dcf69244f47fbb896a1b7cc1097`（`bash build-target.sh tf2_demo_native` rc=0） |
| 门禁 harness | `tools/audio-falloff-check.sh`（自编译 `tools/audio_falloff_probe.cpp`） |
| 所有锁运行 | `lockrun.sh r5-gatescan -- …`（`VERIFY-LOCK=ACQUIRED` 实测） |

## 1. 问题与结论

§18.2 / P2-1 的实测读数（`docs/reports/DIAG-AUDIO-18.2-2026-12-07.md:40`）：tick≤1200 累计 `seen=110 played=60 skippedVoice=30 missing=17 inaudible=17`。听者在 tick 256 起就 `valid=1 src=pov`（同文件 :32-39），**所以「听者长期无效」不是原因**（DIAG 已证，本次复核一致）。真缺口有两处，都在同一条链上：

1. 衰减曲线是硬编码的 `computeSpatialMix`：`(1 - d/2048)^1.0`，`d>=2048` 直接静音（`native/src/audio_timeline.cpp:123-139`）。它把「距离」当成唯一变量，**距离 2048 以内一律偏响、之外一律静音**，表现为「远处也很响」+「远处干脆没声」两种症状并存。
2. 录制里逐音效的 soundlevel 位段**被解码后丢弃**：`native/src/demo_header_sound.cpp` 原 :121 读 9 位进临时变量后不再使用（`[S] svc_Sounds`，见 §2），于是任何声音都只能按同一个半径衰减，与 Source 的「响的传得远、轻的近处就没」相反。

本次把这两处一起修：解码保存 9 位 level → 贯通 `ScheduledSound`/`SoundPlaybackEvent`/`VoiceSource` → 默认衰减改为 **level-aware 反比距离模型**（半径 `36 u × 10^((level-60)/20)`，永不硬静音）。

## 2. 公式与出处（[S]）

| 项 | 上游语义 | 出处 |
| --- | --- | --- |
| `REFERENCE_DB = 60.0`、`REFERENCE_DISTANCE = 36.0` | 参考电平与参考距离 | `docs/REF-ADOPTION-2026-11-20.md:51`（记 `src/player/audio.rs`） |
| `scale = 10^((REFERENCE_DB - level)/20) / REFERENCE_DISTANCE`；`relative = d × scale`；`falloff = relative > 0.1 ? min(1/relative, 1) : 1`（**永不零**） | 逐音效电平决定听距 | 同文件 `:60`（N21(a) 审计原文） |
| level 未解析时按 60 dB 兜底 | 本轮既定口径 | 同文件 `:63` |
| 9 位 soundlevel 位段（bit 存在则由 9 位读数覆盖上一个事件的 level，delta 语义同 volume/pitch） | `SoundInfo_t::ReadDelta` | 解码实现 `native/src/demo_header_sound.cpp:120-128`；上游文件见 `:51` |

代数改写（不引入新常数）：令 `R(level) = REFERENCE_DISTANCE × 10^((level − REFERENCE_DB)/20)`，则 `relative ≡ d / R(level)`，与上游 `d × scale` 等价。实现按「半径」写而不是按「scale」写，是为了让 `relative = distance / referenceRadius` 与既有 `computeSpatialMixReference` 同形，便于逐行对照。

行为差异（可复算）：

- level=60/未存：`R=36 u`，即 N21(a) 已审计的参考曲线（36 u=1.0、512 u=0.0703125、2048 u=0.017578125、4096 u=0.0087890625）。
- level=90：`R=36×√1000=1138.41996 u`，512/1024 u 内满增益，2048 u=0.555869、4096 u=0.277935。
- level=20：`R=0.36 u`，512 u 只剩 0.000703。
- 任何 level 下都不再硬静音；只有非法输入（非有限坐标/参考值）才返回 `gain=0`。

## 3. 代码改动（逐文件、逐行 pin）

| 文件 | 行 | 改动 |
| --- | --- | --- |
| `native/include/demo_header.h` | :182 | `DecodedSoundEvent` 加 `std::uint16_t soundLevel = 0;`（0=录制未存） |
| `native/src/demo_header_sound.cpp` | :128 | 原丢弃点改为保存 9 位：`const bool hasSoundLevel = value != 0;` … `if (hasSoundLevel) event.soundLevel = static_cast<std::uint16_t>(value);`（delta 语义：位清则继承上一事件） |
| `native/src/demo_header_sound.cpp` | :205 | `buildSoundTimeline` 拷字段 `sound.soundLevel = source.soundLevel;` |
| `native/include/audio_timeline.h` | :84 / :178 | `SoundPlaybackEvent` 与 `ScheduledSound` 各加 `std::uint16_t soundLevel = 0;` |
| `native/include/audio_timeline.h` | :137-138 | 声明 `computeSpatialMixSourceLevel(source, listener, soundLevel, referenceDb=60.0f, referenceDistance=36.0f)` |
| `native/src/audio_timeline.cpp` | :164-197 | 新实现：参数/坐标有限性校验 → `distance` → `storedLevel=clamp(level,0,511)` → `level = storedLevel>0 ? stored : referenceDb` → `referenceRadius` → `relative` → `gain = relative>0.1 ? min(1/relative,1) : 1` → pan 同参考实现 |
| `native/src/audio_timeline.cpp` | :361 | `scheduleSoundEvent` 拷 `event.soundLevel = sound.soundLevel;` |
| `native/include/audio_player.h` | :282 / :289 | `VoiceSource` 加 `soundLevel`；`mixFor(origin, soundLevel)` 签名；:287-288 注释说明 level 只影响 shipped 路径 |
| `native/src/audio_player.cpp` | :498-507 | `mixFor` 按 level 选曲线（`spatialReference_ ? computeSpatialMixReference : computeSpatialMixSourceLevel`） |
| `native/src/audio_player.cpp` | :527 | 每帧重算用该声部自己的 level（`mixFor(source.origin, source.soundLevel)`） |
| `native/src/audio_player.cpp` | :576 | 首播 `lastSpatialMix_ = mixFor(event.origin, event.soundLevel)` |
| `native/src/audio_player.cpp` | :683 | 声部记录改为逐字段赋值（加列后位置聚合会静默错绑） |

**没有动**：`native/src/main.cpp`（含 CLI 解析、`setSpatialReference` 调用、听者喂值）、旧 `computeSpatialMix`（仍在，`audio_effects_probe` 的既有断言依赖它）、解码位流的位宽/顺序（只把已读出的值落字段，见 §8）。

## 4. 新门禁（红→绿）

新增两个文件（`tools/` 下，不进 CMake：`tf2-probes-*.cmake` 不在本任务 write scope）：

- `tools/audio_falloff_probe.cpp`：只用公开调度器 API（`SoundEventTimeline` + `scheduleSoundEvent` + `setListenerPosition/setSpatialReference/setResolver/setOutcomeSink/reset/advance/lastSpatialMix`）。resolver 返回合法 PCM、outcome sink 恒返回 `skipped` ⇒ **不碰设备、不出声**。逐 case 同时断言 `lastSpatialMix().gain` 与 sink 实收 volume（= volume 1.0 × gain × master 1.0）。13 个 case 的期望值全部写死字面量。
- `tools/audio-falloff-check.sh`：`. tools/tf2-toolchain.sh` 后直接 `cl /std:c++17 /W4` 编译 harness（`audio_timeline.cpp` + `audio_player.cpp` + `winmm.lib`；后者的 `readSoundResource` 依赖 5 个符号，harness 里给同名空 stub，永不调用），跑 probe 并断言唯一判定行。`bash -n` PASS、`bash tools/gate-lint.sh` → `GATE-LINT=PASS findings=0`。

**RED（未修代码 `a81e4e8b`，output `.scratch/af/red.txt`）**：

```
curve-36u   expected=1.0           got=0.982421875 FAIL
curve-512u  expected=0.0703125     got=0.75         FAIL
curve-1024u expected=0.03515625    got=0.5          FAIL
curve-2048u expected=0.017578125   got=0.0          FAIL  (sink=not-called)
curve-4096u expected=0.008789062   got=0.0          FAIL
AF_LEVEL=SKIP                      (源码里没有 soundLevel 列)
AUDIO-FALLOFF-CHECK=FAIL probe-exit=1 cases-failed=5 curve-line-missing level-column-absent cases=7(want>=13)
```

**GREEN（同一脚本、修后，output `.scratch/af/green.txt`）**：13/13 PASS，含 `level90-2048u=0.555869102`（字面量 0.555869108，float 误差级）、`level90-4096u=0.277934551`（0.277934554）、`level20-512u=0.000703125`、`level60-512u=0.0703125`、`switch-3600u=0.01`；`AF_LEVEL=PASS cases=6`、`AF_CURVE=PASS cases=13`、`AUDIO-FALLOFF-CHECK=PASS cases=13` rc=0。

红→绿差异全部落在「衰减曲线 + level 列」上：`switch-3600u`（固定 36 u 参考路径）在红/绿两次都是 0.01 PASS，说明新门禁不是「随便红」。

## 5. A/B 口径

同 build、同 demo（`D:/TF2_Demo_Player/testdata/demos/autorecord_2026-06-16_21-42-44.dem`，cp_sultry_b8a POV 185878 ticks）、同参数 `--hidden-window --playback-speed 4 --audio-device 6 --capture-tick <T>`，只换 `--audio-spatial`：

| 跑 | tick | 模型 | `audio: advance` |
| --- | --- | --- | --- |
| default-1200 | 1200 | 默认（level-aware） | `seen=110 played=77 skippedVoice=30 missing=0 dup=0 inaudible=0` |
| reference-1200 | 1200 | `--audio-spatial reference`（固定 36 u） | `seen=110 played=77 skippedVoice=30 missing=0 dup=0 inaudible=0` |
| default-3000 | 3000 | 默认（level-aware） | `seen=576 played=399 skippedVoice=98 missing=0 dup=0 inaudible=0` |
| reference-3000 | 3000 | `--audio-spatial reference` | `seen=576 played=399 skippedVoice=98 missing=0 dup=0 inaudible=0` |

**改动前（同 demo、同 tick 1200，未修代码 `8b877109` 的现成读数）**：`docs/reports/DIAG-AUDIO-18.2-2026-12-07.md:40` = `seen=110 played=60 skippedVoice=30 missing=17 dup=0 inaudible=17`。其中 `inaudible` 是 `missingResource` 之内「资源已解析但被判静音」的子集（`audio_player.h:194-196`、`audio_player.cpp:588-599`），即 17 个事件被 2048 u 硬截断吞掉。

**改动后（同 demo、同 tick）**：`played=77 = 60 + 17`，`missing=0`，`inaudible=0`。**17 个被硬截断的事件全部回到播放队列**，没有一个被新模型静音 —— 这正是「远处也要有声音」的直接读数。

**两档为何完全相同**：默认与 reference 在 tick 1200/3000 的计数一模一样，说明该录像里被播事件的 9 位 level 全部为 0（走 60 dB 兜底），此时 `R=36 u` 与 reference 同解 —— 这与 REF-ADOPTION:63 的既定口径一致，也说明「level 维度只有在录制真的带 level 时才起作用」。level≠0 的路径目前只有 §4 的 6 个合成断言覆盖（level 20/60/90）。**真实录像里 level≠0 的出现频率 = UNVERIFIED**（要把 level 打进 trace，属 `main.cpp`，本任务未做）。

**关于 REF-ADOPTION:70 的 485/393 → 878/0**：那组数字的 demo 在文档里未署名，本机无法复现同一个 corpus（`docs/REF-ADOPTION-2026-11-20.md:70` 只写「同 build 同 demo tick 3000」）。本次用能复现的 POV 录像给出了等价的「inaudible 归零、played 增加」证据；若所有者需要那组精确数字，需要对原 corpus 重跑。

## 6. 回归

1. **新门禁** `tools/audio-falloff-check.sh`：PASS cases=13（§4）。
2. `verify-audio.sh`：**FAIL（`assertions_ok=117 assertions_bad=39`）—— 但 39 条全部落在 3/6–6/6 的「pinned 计数 vs 解码计数」比对与 1 条缺 pinned 录像上，2/6 的 12 条 E_EFFECTS + scheduler + sink 断言全绿。已证与本次改动无关（同一 worktree、同一 demo、只把 6 个改动文件 `git stash` 回基线后重建 `sound_content_map_probe` 复测）：基线源码给出与本次完全相同的数字 `scheduled=15942 statusResolved=12425 kindVoice=2266 playedEvents=10149`，即这些 pin 在基线 `a81e4e8b` 上就已经漂了（`evidence/audio/content-inputs.txt` 的 pin 早于 `task/merge-all` 里后续落地的分类/过滤改动）。**这属于既有债，不是 task-26 的回归**；它需要所有者重 pin（或改断言），本任务不改别人门的 pin。
3. `verify-audio-content.sh`：**本机不可运行**——它唯一的 pinned 输入 `evidence/t31-audio-content/content-inputs.txt` 要求 `steam autorecord_2026-07-16_12-41-25.dem`，本机 `D:/SteamLibrary/.../tf/demos/` 与 `D:/TF2_Demo_Player/testdata/demos/` 均无该文件（实测 rc：`VERIFY-AUDIO-CONTENT=FAIL (no pinned input)`）。这是**先于本次改动的环境缺口**，不是 task-26 引入的红。静态读它仍会发现 4 处断言钉的是本次删掉的「硬截断⇒inaudible」行为，需其所有者同步（见 §7.2）。
4. demo-header 解码链：位流读取的位宽/顺序未变（9 位本来就在读、只是值没存），新增字段只影响充填后的下游；`demoHeader` 相关既有探针的计数不受影响（`verify-audio.sh` 里 `sound_corpus_scan_probe`/`sound_timeline_census_probe` 走同一解码器）。

## 7. 需要所有者拍板（3 项）

1. **CLI 命名债**：默认路径已从「线性 2048」换成 level-aware Source 曲线，但开关仍叫 `--audio-spatial linear|reference`（`main.cpp:6481-6485`，不在本任务 write scope）。现在 `linear` 实际是「出厂 level-aware」，`reference` 是「固定 36 u」。建议 F 改名为 `--audio-spatial source|pinned`（旧拼写保留别名）。本任务只在 `audio_player.h` 的 `setSpatialReference` 注释里写明这层语义（:264-274）。
2. **`verify-audio.sh` 的 3/6–6/6 pin 已在基线漂移**（39 条 FAIL，见 §6.2）：与本次无关，但会让「音频门禁全绿」这条验收在 `task/merge-all` 上不可达。需要 owner 决定：重 pin（把 pin 行改成本次实测值）还是回退漂移来源（分类/过滤改动）。
3. **`verify-audio-content.sh` 的 inaudible 断言已过期**：它把 cp_well 录音 tick 4650 的水花钉成 `inaudible`（`verify-audio-content.sh:121-124` 两条 `EXPECTED_*` 行、:288-300、:416-437 的计数断言、:563-566 的注释与 `null-inaudible-name`/`null-inaudible-count` 变异、:586 `device-inaudible`），而新模型永不硬静音 ⇒ 该事件会变成 null 跑 `skipped` / device 跑 `played`，`inaudible` 计数 0。这是**本次修复的预期后果**，需改断言（4 处 + 2 个变异 + 头注释 :19-23/:29-31），但该文件不在本任务 write scope。

## 8. 刻意没做

- 没改 `main.cpp`（CLI、听者喂值、统计打印均未动）—— F 是唯一 `main.cpp` 落刀人。
- 没删 `computeSpatialMix`（旧线性曲线）：`audio_effects_probe` 的既有 spatial 断言仍断言它，删了会让既有门禁红；它现在只是不再被默认路径调用。
- 没实现遮挡/房间/混响/材质滤波（上游 `audio.rs` 的 occlusion/room 参数不在本轮范围）。
- 没改逐音效 pitch/volume 的处理：9 位 level 只用于听距，7 位 volume 仍按原样乘进增益（`audio_player.cpp:580` 一带）。
- 没做「按音效类型（`classifySoundEvent`）套不同曲线」：本轮只有 level 一个维度有出处。
- 没把 level 写进 `SoundPlaybackEvent` 的 trace 打印行（`audio: advance` 的计数格式未变，避免动既有门禁的 trace 解析）。

## 9. 未验证 / 待证项

- `verify-audio.sh` 的完整回归结果见 §6.2（若未跑则为 NOT RUN，需补）。
- 双窗格/自由视角下 `cameraPoseMapWorld` 是否总能给有效听者：**NOT MEASURED**（DIAG 的待证项，本次未扩大范围）。
- SNDLVL 的实际分布（录制里 9 位 level 的直方图）：**UNVERIFIED**，本任务只证明字段被正确解码与使用，未统计真实取值分布。
- 行为观感（「远近听起来对不对」）：只做了数值与计数断言，**没有试听**。
