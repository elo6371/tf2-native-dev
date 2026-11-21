# task-39 证据：录像饰品（wearable）可还原性门禁

本目录是 `docs/WEARABLE-SCAN-2026-11-21.md` 里**每一个数字**的原始出处。
文档只写结论与数字，数字的证明在这里。

## 机器与二进制（每条读数都来自这一组）

| 项 | 值 |
|---|---|
| 主机 | `DESKTOP-9U1GAU8`（Windows，MSYS bash） |
| worktree | `D:/TF2_Native_Worktrees/t105-wear39`，分支 `task/wear39-scan` |
| 探针源码 | `native/tools/demo_open_probe.cpp`，1725 行，md5 `f47b0f0061e87886e88425da10c8ed89` |
| 交付二进制 | `native/build-nmake/demo_open_probe.exe`，746496 B，sha256 `70b19a5058bba1819cffc5260a61314795965cdea8902302b819701619ac5042`，mtime 2026-11-21T22:11:15 |
| A/B 的"改前"二进制 | `.scratch/demo_open_probe.base.exe`（git 里 `native/tools/demo_open_probe.cpp` 的 HEAD 内容编出来的），735744 B，sha256 `5c4f6fba479aff7547d65311b34fd051a43e32e59e00a55a822df9765cb887ce`，mtime 2026-11-21T20:02:03 |

三个 demo（路径是原始输出里出现的那三条，未做任何脱敏）：

- stv：`E:/demo测试/cp_process_f12/STV/1338f5de79ea343682c17dd514c980d9_matcha-20260927-1312-cp_process_f12.dem`（SourceTV，cp_process_f12，120920 包 / 120936 tick）
- pov：`E:/demo测试/cp_process_f12/POV/autorecord_2026-09-03_21-05-39.dem`（POV，cp_process_f12，273446 包 / 276793 tick）
- bagel：`D:/TF2_Demo_Player/testdata/demos/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem`（SourceTV，koth_bagel_rc13，73121 包）

## 采集时间 vs 拷贝时间

本目录里的文件 mtime 是**拷贝时间**（2026-11-21T22:09 前后），不是采集时间。
采集时间在 `.scratch/` 的原件上，按文件名一一对应：

| 证据文件 | 原件 | 采集时间（本地 +0800） |
|---|---|---|
| `gate-stv-49444.txt` | `.scratch/pb-stv-49444.txt` | 19:33:37 |
| `gate-stv-51844.txt` | `.scratch/pb-stv-51844.txt` | 19:34:06 |
| `gate-stv-54844.txt` | `.scratch/pb-stv-54844.txt` | 19:34:36 |
| `gate-stv-90000.txt` | `.scratch/pb-stv-90000.txt` | 19:35:05 |
| `gate-stv-169500.txt` | `.scratch/pb-stv-169500.txt` | 19:35:34 |
| `gate-pov-60162.txt` | `.scratch/pb-pov-60162.txt` | 19:40:05 |
| `gate-pov-62562.txt` | `.scratch/pb-pov-62562.txt` | 19:41:09 |
| `gate-pov-65562.txt` | `.scratch/pb-pov-65562.txt` | 19:42:13 |
| `gate-pov-200000.txt` | `.scratch/pb-pov-200000.txt` | 19:43:18 |
| `gate-bagel-56747.txt` | `.scratch/pb-bagel-56747.txt` | 19:44:21 |
| `gate-bagel-100000.txt` | `.scratch/pb-bagel-100000.txt` | 19:44:37 |
| `gate-bagel-100000-postfix-19col.txt` | `.scratch/pb19-bagel-100000.txt` | 20:19:55 |
| `nodata-{stv,pov,bagel}-{600,3000,6000}.txt` | `.scratch/pb-<demo>-<tick>.txt` | 19:29-19:45 |
| `ab-base-*.txt` | `.scratch/ab-base-*.txt` | 20:02:37-20:03:53 |
| `ab-new-*.txt` | `.scratch/ab-new-*.txt` | 20:04:22-20:05:38 |
| `ab-run.log` | `.scratch/wearable-ab.txt` | 20:05:39 |
| `ab-committed-*.txt` | `.scratch/ab-committed-*.txt` | 22:15:19-22:17:21 |
| `ab-committed-run.log` | `.scratch/wear-committed-ab.txt` | 22:17:21 |
| `phaseA-tick-domains.txt` | `.scratch/wearable-phaseA.txt` | 19:29:01 |
| `phaseB-summary.txt` | `.scratch/wearable-phaseB.txt` | 19:44:37 |
| `phaseC-summary.txt` | `.scratch/wearable-phaseC.txt` | 19:48:03 |
| `props-entity-373-wearable.txt` | `.scratch/pc-wear-373.txt` | 19:46:38 |
| `props-entity-429-wearablevm.txt` | `.scratch/pc-wear-429.txt` | 19:47:07 |
| `props-entity-431-wearable.txt` | `.scratch/pc-wear-431.txt` | 19:47:35 |
| `props-entity-2-owner-player.txt` | `.scratch/pc-owner-2.txt` | 19:48:03 |
| `build-demo-open-probe.log` | 重新生成的 `.scratch/build-target.log` | 22:11:15 |
| `build-probe-targets.log` | `.scratch/build-target.log`（另一次构建） | 20:28 前后 |
| `build-checks.log` | `.scratch/chk-build.txt` | 20:28:58 |
| `check-probe-output-additive.log` | `.scratch/chk-additive.txt` | 20:32:36 |
| `check-entity-property-lookup.log` | `.scratch/chk-proplookup.txt` | 20:32:36 |
| `added-lines.actual.txt` | `.scratch/added-lines.actual.txt` | 20:40:59 |

**重要**：前 11 个 `gate-*.txt` 与 9 个 `nodata-*.txt` 都是**父指针 bug 修好之前**采的，
所以它们是 **18 列**、`wearable_parent` 一列恒为 `-`。第 12 个
`gate-bagel-100000-postfix-19col.txt` 是修好之后用同一份源码重采的 **19 列**版本。
文档 §1.2 / §2.3 / §2.5 引用的原文属于前者，§2.7 属于后者——这个差异是有意的，见文档 §4 第 1 条。

## 文档 §2 每个数字 → 证据文件

### §2.3 摘要行原文

| 文档里的数字 | 证据文件 | 行 |
|---|---|---|
| `wearable_tick=169500 … wearable_entities=35 wearable_model_path=2 … wearable_parent=0` | `gate-stv-169500.txt` | 第 1 行（宽字符摘要键全在一行） |
| `wearable_tick=60162 wearable_status=checkpoint wearable_resolved_tick=59563 wearable_stale=599 … entities=17 model_path=2` | `gate-pov-60162.txt` | 第 1 行 |

摘要键是**一整行**（wcout 连续 `<<` 输出，末尾才换行），文档里为可读性折成 4 行，键与值的对应不折。

### §2.4 类名直方图（stv 169500）

`gate-stv-169500.txt` 里 `wearable_class` 前缀共 **44 行**。文档引用的是其中若干条，逐条核对：

```
CTFWearable 34      CTFWearableVM 1     CTFViewModel 26     CTFPlayer 18
CBeam 210           CBaseEntity 130     CBaseAnimating 40   CBaseDoor 18
CDynamicProp 15     CTFRagdoll 12       CLightGlow 10       CSceneEntity 8
CSprite 8           CTFDroppedWeapon 5  CTFBat 4            CTFRocketLauncher 4
CTFScatterGun 4     CTFShovel 4         CTFTeam 4           CParticleSystem 3
CFuncRespawnRoomVisualizer 8            CTFAmmoPack 3
```

文档用 `...` 省略了剩余条目，没有多写也没有少写。

### §2.5 未解析 tick 的原文（stv 600）

`nodata-stv-600.txt` 整个文件**只有 2 行**：

```
wearable_tick=600 wearable_status=before-history wearable_resolved_tick=600 wearable_stale=-1 wearable_states=0 wearable_live=0 wearable_classes=0 wearable_entities=0 wearable_model_index=0 wearable_model_path=0 wearable_itemdef=0 wearable_owner=0 wearable_owner_live=0 wearable_owner_player=0 wearable_parent=0 wearable_attachment=0 wearable_origin=0 wearable_angles=0
wearable_gate	data	NO-DATA	0
```

另外 8 个 `nodata-*.txt`（三条 demo × 3000 / 6000，以及 pov / bagel 的 600）形态相同。

### §2.6 默认路径未受影响（A/B）

| 文档里的读数 | 证据文件 |
|---|---|
| `IDENTICAL stv scan bytes=3276 md5 7b0472d1…` | `ab-base-stv-scan.txt` + `ab-new-stv-scan.txt`（`cmp` 相同） |
| `IDENTICAL stv cam bytes=3871 md5 4579888f…` | `ab-base-stv-cam.txt` + `ab-new-stv-cam.txt` |
| `IDENTICAL bagel scan bytes=3263 md5 3e3ae893…` | `ab-base-bagel-scan.txt` + `ab-new-bagel-scan.txt` |
| `IDENTICAL bagel cam bytes=3856 md5 68588454…` | `ab-base-bagel-cam.txt` + `ab-new-bagel-cam.txt` |
| `AB_RESULT=IDENTICAL`、四个 md5 对、`wearable_key_hits base=0 new=0` | `ab-run.log` 第 18-31 行 |

`ab-run.log` 第 1-17 行是过程：`[1/4]` 恢复 HEAD 版本源文件并构建（`base build rc=0`），
`[2/4]` 恢复我的版本并重建（`new build rc=0`），`[3/4]` 两个二进制各跑 four 组命令（8 个 `rc=0`）。
`ab-base-*.txt` 由 `.scratch/demo_open_probe.base.exe` 产出（sha256 `5c4f6fba…`），
`ab-new-*.txt` 由 `native/build-nmake/demo_open_probe.exe` 产出（当时那一版，sha256 `70b19a50…` 的前身）。
`ab-procedure.sh` 是完整脚本，可以照着复现。

#### §2.6 的追加确认：**提交版二进制**上重跑同样四条命令

`ab-new-*.txt` 那一版是在父指针 bug 修好**之前**编的。父指针修复
（`native/tools/demo_open_probe.cpp:1570-1580`）全部落在 `if (wearableTick >= 0)` 块内，
所以它对 `--scan` 的字节**一个都不该动**——但"不该动"要用读数证明，
于是用**最终交付的那个 exe**（sha256 `70b19a50…`，mtime 22:11:15）在同样的两条 demo、
同样的四条命令上重跑了一遍，和 `ab-new-*` 逐字节比：

| 文档对应读数 | 本次文件 | 对比对象 |
|---|---|---|
| `IDENTICAL stv scan bytes=3276` | `ab-committed-stv-scan.txt` | `ab-new-stv-scan.txt`，md5 双方 `7b0472d168c60aed72ce9a6cee40c583` |
| `IDENTICAL stv cam bytes=3871` | `ab-committed-stv-cam.txt` | `ab-new-stv-cam.txt`，md5 双方 `4579888f779b21f07cec3b739847187e` |
| `IDENTICAL bagel scan bytes=3263` | `ab-committed-bagel-scan.txt` | `ab-new-bagel-scan.txt`，md5 双方 `3e3ae8931df50cfa160ab25cfafeec35` |
| `IDENTICAL bagel cam bytes=3856` | `ab-committed-bagel-cam.txt` | `ab-new-bagel-cam.txt`，md5 双方 `685884549b82fef95b19853bdade8962` |

`ab-committed-run.log` 第 1-2 行是二进制的绝对路径与 sha256，第 3-6 行四条命令都 `rc=0`，
第 7-18 行四组 `IDENTICAL` + 双 md5 + `wearable_key_hits committed=0`，第 19 行
`COMMITTED_AB_RESULT=IDENTICAL`。脚本在 `ab-committed-procedure.sh`（1954 B，不重新编译、不占构建锁）。

这条追加的意义：文档 §2.6 的结论从"两个构建之间没变"升级为"**交付的那个二进制**和改前二进制输出一致"。
`wearable_key_hits committed=0` 同时说明 `--scan` 输出里一个新键都没有。

"两次构建都是 /W4 零警告"的原始出处是两份构建日志：`build-demo-open-probe.log`（5 行，
含一行真正的 `Building CXX object … demo_open_probe.cpp.obj`，没有任何 warning 行）与
`build-probe-targets.log`（`entity_protocol_probe` + `entity_model_probe`，同样无 warning）。
`grep -icE 'warning|C4[0-9]{3}'` 对两份都是 **0**。

### §2.7 提交版二进制的 19 列确认（bagel 100000）

`gate-bagel-100000-postfix-19col.txt`：

- 第 1 行摘要：`wearable_tick=100000 … wearable_entities=35 wearable_model_index=35 wearable_model_path=6 wearable_owner_player=35 wearable_parent=35`
- 第 2-36 行：35 条 `wearable` 行，**每行 19 列**（`colCounts=19`，按制表符切分统计）
- `wearable_gate` 三行：`entities_present PASS 35` / `model_path PASS 6/35` / `owner_player PASS 35/35`
- 文档引用的 5 条原始行分别在第 2 行（entity 429）、第 3 行（663）、第 4 行（675）、第 10 行（710，`CTFWearableVM`）、第 31 行（786，`CTFWearableVM`）

同 tick 的**修好前**对照是 `gate-bagel-100000.txt`（18 列，`wearable_parent=0`，
entities 35 / model_path 6 / owner_player 35/35 与修好后逐项相同）——这就是文档
"只改了读数、没改结论"那句话的证明。

## 文档 §1 每个数字 → 证据文件

### §1.2 那条 9.0% 分布表（11 个 tick、332 个实例、30 个命中）

11 个 `gate-*.txt` 各自的 `wearable` 行的**第 6 列**（`modelIndex`，制表符 0 起第 5 列）
落进 `[1, 0xffff]` 的个数：

| 文件 | 饰品行 | 命中 precache | 行宽 |
|---|---|---|---|
| `gate-stv-49444.txt` | 36 | 3 | 18 列 |
| `gate-stv-51844.txt` | 35 | 2 | 18 |
| `gate-stv-54844.txt` | 35 | 2 | 18 |
| `gate-stv-90000.txt` | 36 | 2 | 18 |
| `gate-stv-169500.txt` | 35 | 2 | 18 |
| `gate-pov-60162.txt` | 17 | 2 | 18 |
| `gate-pov-62562.txt` | 20 | 2 | 18 |
| `gate-pov-65562.txt` | 20 | 2 | 18 |
| `gate-pov-200000.txt` | 29 | 1 | 18 |
| `gate-bagel-56747.txt` | 34 | 6 | 18 |
| `gate-bagel-100000.txt` | 35 | 6 | 18 |
| **合计** | **332** | **30** | — |

30 / 332 = 9.036% ≈ 文档里的 9.0%。

文档 §1.2 引用的三条原始行来自 `gate-stv-169500.txt` 第 2、3、7 行：

```
wearable	169500	373	1	CTFWearable	4294967280	-	-	-	30390	0.0000,0.0000,0.0000	0.0000,0.0000,0.0000	1599490	2	CTFPlayer	1	-	0
wearable	169500	374	1	CTFWearable	4294967278	-	-	-	30985	0.0000,0.0000,0.0000	0.0000,0.0000,0.0000	1599490	2	CTFPlayer	1	-	0
wearable	169500	381	57	CTFWearable	4294967292	-	-	-	133	0.0000,0.0000,0.0000	0.0000,0.0000,0.0000	571401	9	CTFPlayer	1	-	0
```

（文档里为版面用 ` | ` 显示分列；原件是制表符。）

"同一实体的 modelIndex 在 stv 5 个 tick 上完全相同"这句话，把
`gate-stv-{49444,51844,54844,90000,169500}.txt` 的 `wearable` 行按 entityIndex 对齐即可复算：
373→4294967280、374→4294967278、376→4294967276、392→4294967168、429→553、431→553，
五个文件逐项相同。

命中那 30 个的模型路径（文档 §1.2 的路径清单）逐条在本目录对应文件里：

- `models/player/items/mvm_loot/demo/fob_h_stickybomb_diamond.mdl`（precache 553）→ `gate-stv-49444.txt` 与 `gate-stv-169500.txt` 的 entity 429 / 431
- `models/player/items/cyoa_pda/cyoa_pda.mdl`（829）→ `gate-stv-49444.txt` entity 375（`CTFWearableCampaignItem`，只在 49444 出现）
- `models/player/items/mvm_loot/soldier/fob_h_rocketlauncher_diamond.mdl`（557）→ `gate-pov-60162.txt` entity 381 / 383
- `models/player/items/all_class/ring_Soldier.mdl`（921）→ `gate-bagel-56747.txt` / `gate-bagel-100000.txt` entity 699
- `models/player/items/mvm_loot/scout/fob_e_scattergun.mdl`（701）→ 同上 entity 710 / 715
- `models/player/items/all_class/hwn_spellbook_complete.mdl`（724）→ 同上 entity 757
- `models/player/items/mvm_loot/medic/fob_e_medigun.mdl`（697）→ 同上 entity 786 / 787

"同一个 CTFWearable 有 m_nModelIndex 槽，而玩家实体 2 根本没有"这句话的出处：
`props-entity-373-wearable.txt` 有 `prop	DT_BaseEntity.m_nModelIndex	…	int	4294967280	lastWriteTick	48845`（第 42 行），
`props-entity-2-owner-player.txt` 里 `m_nModelIndex` 只以 `m_nModelIndexOverrides.000-003` 形态出现（第 673-676 行），
没有裸的 `DT_BaseEntity.m_nModelIndex`。两份文件的 `prop` 行数分别是 **107** 与 **677**（文档里"677 个属性"即此）。

### §1.2 的 items_game 查询

`items-game-lookup.txt`（129 行）是本机 `D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/scripts/items/items_game.txt`
（8,251,383 B，游戏资产不进仓库）里被引用的那几个 itemDef 的上下文摘录：
30390 在第 80145 行（`The Spook Specs`，`"prefab" "hat"`，`equip_region hat`），
30985 在第 93219 行（`Private Maggot Muncher`），31133 在第 98402 行（`The Boom Boxers`，`model_player_per_class`），
828 在第 51047 行（`Archimedes`）。

### §1.3 owner 100% 可解析

同一批 11 个 `gate-*.txt`：每个文件里 `wearable_owner_player` 与 `wearable_entities` 相等
（36/36、35/35、17/17、20/20、29/29、34/34、35/35 …，合计 332/332）。
文档那个例子（饰品 373 → owner handle 1599490 → 槽位 2 → `CTFPlayer` live=1）就是
`gate-stv-169500.txt` 第 2 行的第 13-16 列。

### §1.4 父指针 bug（列数从 18 变 19）

`props-entity-373-wearable.txt` 同时有：
`prop	DT_BaseEntity.moveparent	…	int	1599490` 与 `prop	DT_BaseEntity.m_hOwnerEntity	…	int	1599490`
——wire 上那一槽叫 `moveparent`，只读 `m_hMoveParent` 会漏掉。
修好前后的对照见 §2.7 那两个文件（`wearable_parent` 0 → 35）。

### 类名允许表（"9 个类"）

不来自本轮采集，来自仓库既有证据：`evidence/animation-availability/oracle-all-classes.txt`
声明了 9 个含 `Wearable` 的类（id 35 `CEconWearable`、336 `CTFWearable`、337 `CTFWearableCampaignItem`、
338 `CTFWearableDemoShield`、339 `CTFWearableItem`、340 `CTFWearableLevelableItem`、
341 `CTFWearableRazorback`、342 `CTFWearableRobotArm`、343 `CTFWearableVM`）。

## tick 域（为什么卡面 tick 600 答不出来）

`phaseA-tick-domains.txt`：三条 demo 各自的 `packet_server_first5` 是
stv `48845,48846,…`、pov `59563,…`、bagel `56148,…`，
而 `entity_history_first_tick` 是 stv 169450 / pov 335909 / bagel 129210。
卡面的 600 / 3000 / 6000 是 **demo tick**，映射成 server tick 后仍然远低于 48845，
所以落进 `before-history`。文档 §4 第 4 条与 §0 最后一行都由这个文件支撑。

## 过程脚本

| 文件 | 作用 |
|---|---|
| `phaseA-procedure.sh` | 三条 demo 各跑一次 `--scan`，只取 tick 域 |
| `phaseB-procedure.sh` | 11 个可解析 tick 的门禁采样（`--scan --wearable-scan <tick>`） |
| `phaseC-procedure.sh` | `--props` 逐属性钻取（entity 373 / 429 / 431 / 2） |
| `ab-procedure.sh` | §2.6 的 A/B：编改前 exe → 编改后 exe → 各跑四条命令 → `cmp` |
| `postfix19col-procedure.sh` | 父指针修好后在 bagel 100000 上重采，确认 19 列 |

## 两条被点名的既有检查脚本：都 FAIL，且都不是本卡改出来的

| 文件 | 结论 |
|---|---|
| `check-probe-output-additive.log` | `PROBE-OUTPUT-ADDITIVE=FAIL`，但 9 条 demo 全部 `IDENTICAL added_lines=4` 都过了；失败在 `check-probe-output-additive.sh: line 1: ADDED: unbound variable` —— MSYS bash 5.3.20 下脚本的进程替换子 shell 里 `set -u` 报 `ADDED` 未定义，导致左侧 diff 操作数为空，任何内容都会判 DRIFTED。脚本本身未改动。手工复算的替代物是 `added-lines.actual.txt`（7437 B，与冻结基线 `evidence/probe-baseline/added-lines.txt` 同源命令采出）。 |
| `check-entity-property-lookup.log` | 单行 `FATAL: missing input: D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/demos/autorecord_2026-07-02_13-26-46.dem` —— 该 demo 不在本机（该目录 100 条 demo 里最早是 2026-08-02），脚本在 `entity-property-lookup-check.sh:65` 硬编码了它、`:77` 拒绝继续。它检查的是 `entity_model_probe` 的夹具计数，与 `demo_open_probe` 无关。 |

两条都不构成本卡的门禁，如实记录以免以后被当成"改坏了"。

## 本目录没有的东西（明确不做）

- **不提交二进制**：`demo_open_probe.exe` 与 `.scratch/demo_open_probe.base.exe` 都不入仓，
  只用上面的 sha256 + mtime 定位。要复现请按 `ab-procedure.sh` 自己编。
- **不提交 `.scratch/` 原件**：本目录是拷贝，原件保留在 `.scratch/`（不提交，仓库一贯做法）。
- **不脱敏**：仓库既有证据目录（`evidence/entity-property-lookup/` 等）都保留原始绝对路径，本目录沿用。
