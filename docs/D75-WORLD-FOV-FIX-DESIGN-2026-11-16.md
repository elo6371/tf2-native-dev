# D75 — 世界相机 FOV 修法设计（方案，未实现）

- 日期：2026-11-16　实例3 / card-char　worktree：`D:/TF2_Native_Worktrees/t105-e5-n27a`（`work/card-char-n27a`，base `997e945e`）
- **状态：方案 + 基线重拍（2026-11-16 16:31–16:36）。** 修法**没有实现**、没有改源码、没有重建主树 exe；只在主树 exe 上按原协议重拍了 D75 基线（§7）。主树产品 exe `75dae10e60740cd2c3e780ef68c72eb100e6f4221f8c234227a907a99d0607ab`（3,044,864 B，mtime 11-16 14:14:35）跑前跑后同 sha。
- 缺陷定义（register 原文）：名叫 `viewModelFov` 的设置项同时决定世界相机 FOV，而同名 CLI 旗标碰不到它（`docs/DEFECT-REGISTER-ADDENDUM-D51-D56-2026-11-15.md:339`）。

## 1. 先补读数（lead 指定的三条）

### 1.1 `viewmodel-material-check.sh` 里那条比较的实际公式

产品调用行（`viewmodel-material-check.sh:600`）：

```sh
--viewmodel "$model" --viewmodel-fov 90 "$@" \
```

- 该闸门用 **CLI 把 ViewModel 请求的 FOV 钉在 90**；它不设、也读不到世界 FOV。世界投影在它跑出来的帧里由 **settings 文件里的 `viewModelFov` 键**决定：`settings_store.cpp:84-85` 读键 → `native_renderer.h:71` 的 `RenderSettings::viewModelFov` → `native_renderer_frame.cpp:179` 的世界投影矩阵。
- 该闸门的**判定公式不是像素/FOV**，而是九项材质计数器：从 trace 的 `gpu: viewmodel materialReadings` 行解析（`:626`），逐项 `assert_eq`，例如 `:688` `"no slot fell back" fallbackSlots 0`、`:692` `fallbackRanges 0`；`fallback` 只有在**注入故障**时才可达（`:82-83`），其控制是 `bmp_diff "the fallback frame is exactly the flat control frame"`（`:846`）的逐字节比较。
- 结论：它比较的是「哪些材质被画、绑定是否成立」，不是「相机投影多宽」。世界 FOV 变宽/变窄只会改像素，不会改这九项计数器 ⇒ **这个闸门对 D75 两个方向都不敏感**：它的绿不能证明世界 FOV 正确，它的红也不会由 D75 触发。拿它当 D75 的证据是误用。

### 1.2 `player-model-check.sh` 里 view world 的 FOV 来源

- 该脚本里 `[Ff][Oo][Vv]` 命中 **0**（本卡 grep）；它**不启动产品 exe**，跑的是探针：`player-model-check.sh:44` `PROBE=native/build-nmake/entity_model_probe.exe`，`:283`/`:286` 用 `$OVERLAY`（`entity_overlay_probe`）跑 `--demo/--ticks`。
- 这两个探针源码里也没有 `fov` 字段（`entity_overlay_probe.cpp`、`entity_model_probe.cpp` grep 均 0 命中）。
- 结论：该闸门的 view world 画面**完全不消费产品的 world FOV 状态**（既不吃 ini，也不吃 CLI）；它不能用来验证世界 FOV 旋钮，也不能拿它的绿当「世界 FOV 未回归」的证据。

### 1.3 demo 里的 `m_iFOV` 观测值

来源：`evidence/observer-focus/pov-e3.txt`，demo 为 `D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/demos/autorecord_2026-07-02_13-26-46.dem`（`pov.json:1` 明确记录），tick=53976，entity=3（正是被跟拍的目标：`pov-row.txt:6` `mode=4 follows=1 targetIndex=3`）：

```
pov-e3.txt:45  DT_BasePlayer.m_flFOVTime  x=809.505005
pov-e3.txt:54  DT_BasePlayer.m_iDefaultFOV int=90
pov-e3.txt:55  DT_BasePlayer.m_iFOV        int=0
pov-e3.txt:56  DT_BasePlayer.m_iFOVStart   int=20
```

死亡检查点 `pov-e18-dead.txt:54-56`（entity=18）同形：`m_iDefaultFOV=90`、`m_iFOV=0`、`m_iFOVStart=90`。

字段存在性：`evidence/animation-availability/oracle-ctfplayer.txt:852-855` 列出的网络字段是 `m_iFOV`、`m_iFOVStart`、`m_iDefaultFOV`（UnsignedInt）与 `m_flFOVTime`（float）；**没有 `m_fFOV`**。所以「m_fFOV」不是可选源。

语义（Source 惯例 + 观测值自洽）：`m_iFOV=0` 是「无缩放」哨兵，实际视角 = `m_iFOV > 0 ? m_iFOV : m_iDefaultFOV`。观测到 0 表示这两个检查点都没有缩放处于激活态。

## 2. 世界 FOV 该从哪个源算

**取被观看的目标实体（spectate/observer target），不是观察者实体：**

```
worldFov = m_iFOV > 0 ? m_iFOV : (m_iDefaultFOV > 0 ? m_iDefaultFOV : 90)
```

- 为什么是目标不是观察者：`pov-row.txt:6` 里观察者 entity=18、被跟拍目标 entity=3；FOV 属于被观察的玩家（source 里 LocalPlayer 的 FOV 才是视角来源），观察者实体的 FOV 在跟拍时不是画面参数。
- 不乘 `weapon_fov` 缩放：本仓不存在该 convar/字段（`weapon_fov` grep 0 命中），世界投影在 Source 里也不乘它；仓内唯一的 FOV 夹取是 `clampViewModelFov`（40..120，`native_renderer_settings.cpp:54`），那是 ViewModel 自己的 knob。
- 缓存语义：`m_iFOV`/`m_iDefaultFOV` 只在**变化时**网络化，所以必须 per-entity 缓存并在目标切换（`targetSerial` 变）时重置；没有新值的 tick 沿用最后值，不能当成「回到 0/默认」。
- 回退：无 demo 值（探针/空白场景）时 90，与现在一致。

## 3. demo 兼容风险

1. **已有像素证据会移动**：凡是 demo 里 `m_iDefaultFOV != 90` 或缩放段被激活的帧，修法生效后世界投影会变，已 pin 的 BMP sha 会红——这是修复目的，不是回归，但必须先知道影响面。
2. **缩放段会真正开始动**：`m_flFOVTime`（`pov-e3.txt:45` = 809.505）说明 demo 里有缩放插值时间戳；修法后 sniper 镜等缩放段的世界 FOV 才第一次跟 demo 走。目前**没有**任何一帧证据覆盖缩放段（检查点里 `m_iFOV=0`）。
3. **旧 ini 语义冲突**：现有闸门/证据都只写 `viewModelFov` 键。如果新字段只读新键，旧 ini 会全部落回 90，A40/B120 这类证据静默失效。所以必须定义 legacy 规则（见 §4）。

影响面清单（下一步测量，不在本方案里跑）：用现有 observer-focus 探针对活跃 demo 逐 tick dump `m_iFOV`/`m_iDefaultFOV` 值域，回答「有没有非 90 的默认值」「缩放段占多少 tick」。

## 4. 修法：给世界投影独立字段（不再一个字段喂两个消费者）

| 文件 | 改动 |
|---|---|
| `native/include/native_renderer.h:71` | `RenderSettings` 增加 `float worldFov = -1.0f;`（-1 = auto/未设），并加 `Renderer::setWorldFov` 与 `worldFov()` 读数 |
| `native/src/native_renderer_settings.cpp:48-56` | `normalize()` 增加 `worldFov` 解析与夹取：NaN/越界 → -1；有效值夹到 40..120（与 ViewModel 同界，复用现成上下界） |
| `native/src/native_renderer_frame.cpp:179` | 世界投影从 `settings_.viewModelFov` 改为解析后的 `worldFov`（唯一消费点必须换掉） |
| `native/src/native_renderer_camera.cpp:184` | 相机读数 `reading.fovDegrees` 同步改成世界 FOV，否则 trace 会把 ViewModel 的值报成相机 FOV |
| `native/src/settings_store.cpp:84-85` / `:132` | 新键 `worldFov`（读+写）；**legacy**：文件只有 `viewModelFov` 时，把该值同时当世界 FOV（保证旧闸门/证据逐字节不变） |
| `native/src/main.cpp:3037-3038`、`:3867-3868` | 新 CLI `--world-fov <deg>` |
| `native/src/main.cpp` 的 spectate 块 `:11233-11236` 与 tick 更新区 `:11281-11355` | 每 tick 从目标实体取 `m_iFOV`/`m_iDefaultFOV`，按 §2 公式与缓存规则算出世界 FOV，喂 `renderer.setWorldFov` |
| `native/src/main.cpp:8170`、`:13484`、`:13605`、`:10923` | 读回/持久化/trace readout 增加 worldFov，保持「写什么读什么」 |
| 新增 trace 行 | `world: fov source=demo-m_iFOV|demo-m_iDefaultFOV|cli|ini|legacy|fallback value=90 entity=3 tick=53976`；**source 必打**，否则事后无法解释一帧为什么是这个 FOV |

**解析优先级**（同时满足旧证据不变与新能力可用）：

```
--world-fov（显式 CLI）
  > ini 显式 worldFov
  > ini 显式 viewModelFov（legacy，仅当 worldFov 键不存在）
  > demo 目标实体 m_iFOV/m_iDefaultFOV（auto）
  > 90
```

legacy 放在 demo 之前，是为了让 A40/B120 那类「只设 viewModelFov」的旧实验继续得到 40/120 而不是 demo 的 90。

不做：不改 `clampViewModelFov`；不改 `viewmodel.cpp:276`（`--viewmodel-fov` 继续只服务 ViewModel 请求）；不引入 convar 系统。

## 5. 验证方案（只写方案，本轮不跑）

**前提：基线已重拍（§7，2026-11-16 16:31–16:36）。** 按 lead 决定：**不重建、不换树**，直接用主树现成 exe `75dae10e…` 跑原 C90/A40/B120 协议（每级 2 次）。旧 `e61c7fd9…`（3,025,408 B，11-15 22:58）画的 BMP **不作为逐字节正控**（协议上不是同一构建）；它们与新拍的 sha 恰好一致，只当「跨构建像素稳定」的旁证。§5 表格里的「与 base 重拍的三张 BMP 逐字节相同」指的是新拍那三张（§7 的 `C90/A40/B120`）。

| 项 | 做法 | 期望 |
|---|---|---|
| 正控 1（不回归） | 修复后：demo `bb841c6d…`、tick 2000、ViewModel 关、ini 只设 `viewModelFov=90/40/120` | 与 base 重拍的三张 BMP **逐字节相同** |
| 正控 2（新通路） | `--world-fov 40/120` 覆盖 demo 的 90 | 与「ini 设 40/120」同像素（同 demo/tick/settings） |
| 正控 3（auto 读 demo） | 不给 `--world-fov`、ini 无任何 fov 键 | trace `source=demo-m_iDefaultFOV value=90`，像素与 base 的 ini=90 帧相同 |
| 负控 1（字段选择承重） | 注入版把 `m_iFOV` 当绝对值（0→夹到 40）或改用 `m_iFOVStart`(=20→40) | 必须与 base 90 帧**不同**（红），trace 显示 `value=40` |
| 负控 2（legacy 承重） | 把 ini 的 `viewModelFov` 键删掉、不给 CLI | 必须落回 demo 90，与 base 90 帧相同 |
| 回滚 | revert 单个 commit | 无新键时行为 = 现状 90 |

每步前后核对主树 exe sha 不变（`75dae10e…`）。验证器用现有 `--capture-frame` + `cmp`/sha256，不新造阈值。

## 6. 不声称

- **修法未实现、未构建**；§5 的验证矩阵（正控/负控）未跑；§7 只是缺陷基线重拍（用现成产品 exe，不含任何修法代码）。
- 未测量 demo 的 FOV 值域与缩放段占比（§3 的影响面清单未跑）。
- 未验证第三人称/自由视角下的世界 FOV 语义（本方案先用 auto=目标实体，再看是否要固定）。
- 未验证 `m_iFOVStart` 的插值语义：本方案只把它当观测字段，不参与公式；若后续要还原 Source 的缩放过渡，需要单独立项。

## 7. 基线重拍结果（主树 exe，2026-11-16 16:31–16:36）

**设置**：exe `native/build-nmake/tf2_demo_native.exe` sha256 `75dae10e60740cd2c3e780ef68c72eb100e6f4221f8c234227a907a99d0607ab`（3,044,864 B，mtime 2026-11-16 14:14:35，跑前跑后同 sha；未重建、未换树）；demo `bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem`（sha256 `308cc1453672b26dfdcc106bcb62eac4a7eea97899adc8830f51711be834607f`，51,834,617 B）；`--capture-tick 2000 --window-size 1280x720`，ViewModel 全程关。每次运行独立 settings/ui ini：settings 由 `ini90.ini`（sha256 `206d2469ef054f0f809fa8825d74fb14e913a9654c809c6f1f15c8c43b749478`）复制、只改 `viewModelFov` 一行，ui.ini 为空。全程 hostlock 独占（`owner=card-char`），未与其他卡并发。BMP 一律 2,582,406 B = 1264×681×24。

| 组 | ini `viewModelFov` | CLI | run1 sha256 | run2 sha256 | 同级两次一致 |
|---|---|---|---|---|---|
| C90 | 90 | 无 | `442489af27a84a3e` | `442489af27a84a3e` | 是（逐字节） |
| A40 | 40 | 无 | `5825a98e5b5bfe3d` | `5825a98e5b5bfe3d` | 是 |
| B120 | 120 | 无 | `57b77baa83ac7414` | `57b77baa83ac7414` | 是 |
| F40flag | 90 | `--viewmodel-fov 40` | `442489af27a84a3e` | `442489af27a84a3e` | 是 |
| G120flag | 90 | `--viewmodel-fov 120` | `442489af27a84a3e` | `442489af27a84a3e` | 是 |

**判定**

1. **D75 在新构建上复现。** ini 键 40/120 对 90：A40 vs C90 = 860,101/860,784 像素不同（99.9207%，max_delta 241）；B120 vs C90 = 830,299/860,784（96.4585%，max_delta 231）；A40 vs B120 按字节口径 = 2,542,462/2,582,352（**98.4553%**，max_delta 252），与旧 `RESULT.md` 同值。设置项确实在转世界相机。
2. **CLI 旗标碰不到世界相机。** ini 钉 90、只加 `--viewmodel-fov 40/120` 的两组各 2 次，与 C90 **逐字节相同（0/860,784 像素不同）**；旗标只服务 ViewModel 请求。
3. **同级可复现。** 五组各 2 次全部逐字节一致（共 10 次有效运行）。
4. **旧 BMP 不是正控，但像素恰好稳定。** 旧 exe `e61c7fd9…` 的 `C90/A40/B120` sha 与新拍的完全相同；协议上仍不把旧 BMP 当正控，只作旁证。

**臂设计更正（留档，不隐瞒）**：第一版 harness 的 D40flag/E120flag 两臂把 ini 也改成了 40/120（旧实验是 ini90 + 旗标），因此它们与 A40/B120 同 sha，不能回答「旗标是否影响世界」。修正后的 F40flag/G120flag 才是正确对照（上表）。旧两臂的 BMP/trace 与 manifest 一并留在证据目录，未删。

**证据**：`D:/_shared/EXEC-2026-11-16/D75/rebaseline-75dae/`（`harness.sh` 8 次主协议、`harness2.sh` 4 次修正旗标臂、`manifest.txt`/`manifest2.txt`、`runs/<tag>-<n>/frame.bmp|frame.trace|frame.log`、`harness*.log`、`bmpdiff*.py`，约 330 MB，trace 占大部分）。

**旁注（不是我改的，但影响「主树 exe 未动」的可复核性）**：2026-11-16 16:35–16:37 另一张卡（INST1 E1-merge）在主树跑 `bash build-cmake.sh`（日志 `D:/_shared/EXEC-2026-11-15/INST1/E1-merge/build.log`），把主树 exe 换成了新构建：`a14ea9678be54e079a448541afe1ddad25ce6f47a709d95ad094d415e329f29f`（3,057,152 B，mtime 16:37:08；identity `sourceTree=014da3588791`、`dirty=0`、`buildUtc=2026-11-16T08:35:23Z`）。我这轮 12 次运行全部在替换前结束，harness 自记的跑前/跑后 sha 都是 `75dae…`（见 `manifest.txt`/`manifest2.txt`）；16:36:50 我做收尾校验时文件已不在。结论：**`75dae…` 在本次基线期间没有被我改动过，但它已被别人的 E1 合并构建替换，之后不能再把它当作「主树当前 exe」**。
