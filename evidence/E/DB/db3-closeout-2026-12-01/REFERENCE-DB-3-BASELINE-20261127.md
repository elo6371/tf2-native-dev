# DB-3 S1 — 四臂基线采集结果（2026-11-27 13:39:36–13:47:28）

Owner: lead（经理代跑；E 组的 DB-3 前置件）。
Collector: `evidence/E/DB/db3-s1.sh` 605 行 / 26,392 B / sha256 `b8cde9dd043bbf305453fc3057311c65852098ce3e6682a4ae1175f32cdbba19`
Usage doc: `evidence/E/DB/DB-3-S1-COMMANDS.md` sha256 `e07badebaabeaf308da7c25334373c0824568c0e0a248e616c4d3f855a6682a1`

**判词：`DB3-LEDGER collected=1 verdict=inconclusive`**，退出码 0。
这不是 PASS/FAIL —— S1 只采集账本视图。四账拆分**不在此判定**，因为产品今天把每条拒绝行都写成 `reason=moving`；本文件是将来拆分后用来 diff 的基线。

---

## 1 为什么是这只 exe

```
exe   /d/TF2_Native_Worktrees/t117-merge/native/build-w1/tf2_demo_native.exe
sha   b156de508b846825a0cc528e04f116f41c91a628d3884eb1fb3febc4e0f34022
size  3,790,336 B      mtime 2026-11-27 10:00:11
```

这就是 W1/FP-1 门链使用的那只（= D-58 的 W1 构建）。**CA-01 v2 / CA-02a v2 合入后 F 重建出的 exe 不能当基线**——它只能当 DB-3 落地后的验收 pin。所以这次采集必须发生在合入窗之前，已完成。

## 2 环境 pin（全部命中，selftest 逐条断言过）

| 项 | 值 |
|---|---|
| settings seed | `L7-reshoot/inputs/body-settings.ini` 2,578 B `77bf744c87964247576960d308ff45c4e52addbb9a47470057d323fb6aca9464` |
| ui seed | `L7-reshoot/inputs/body-ui.ini` 331 B `56e6d6f9bda3e840b597be6a4432566c464ced5d6b75463d7ac3feb52427bd4b` |
| demo UP | `a9630c65…pl_upward_f12.dem` 75,663,754 B `7e047aff1f7743915e355eac907a95dc3d981aa0fae5591b6b15346fb77dc4a3` |
| demo SW | `bb841c6d…cp_snakewater_final1.dem` 51,834,617 B `308cc1453672b26dfdcc106bcb62eac4a7eea97899adc8830f51711be834607f` |
| bsp UP | `pl_upward_f12.bsp` 25,252,306 B `0d9fe5486023df49f0e6d4da43ac3e777baee87f1c588933dc16750cb7c51677` |
| bsp SW | `cp_snakewater_final1.bsp` 59,590,420 B `f09d406d2bbe397c8f9df9ca17f11b36b53d40fcf57e3f1532ec9af811b2a1eb` |

窗口 1280x720 → 客户区帧 **1264x681**（四臂全部命中）。采集在 `_shared/hostlock.sh` 的 `capture.lock` 下串行执行，owner=`db3-s1`，退出时锁回到 FREE。

帧号对齐（唯一判据）：四臂全部 `capture: armed requested=<TICK> frame_tick=<TICK>`，UP tick 1200、SW tick 63000。

## 3 四臂账本

### 3.1 pl_upward_f12 @ tick 1200

| 臂 | rc | secs | trace B | trace 行 | 帧 sha256 |
|---|---|---|---|---|---|
| up-off | 0 | 53 | 1,514,465 | 8,921 | `87eed5d14489add4557d3f124086a7d02ddc914e8c067e8c4fc95a8f67d707e7` |
| up-on | 0 | 49 | 1,257,401 | 7,435 | `87eed5d1…`（与 up-off **逐字节相同**）|

```
up-off  gpu: world brush models total=173 drawn=100 skippedMoving=73 skippedUnknown=0
        facesDrawn=1182 facesSkipped=476 worldFaces=13497 brushFaces=1658
up-on   gpu: world brush models total=173 drawn=100 skippedMoving=47 skippedUnknown=0
        facesDrawn=1182 facesSkipped=360 worldFaces=13497 brushFaces=1658
```

**A1 的配平在真实数据上成立：`173 = 100 + 26 + 47 + 0`**，且
`26 = func_door 14 + func_respawnroomvisualizer 8 + func_physbox_multiplayer 4` 完全对上（models 与 faces 两侧都对）。

up-on 动态半区（`gpu: world brush dynamic enabled=1 models=26 faces=84 triangles=168`、`budget dropped=0`、`check=pass rows=26 covered=168 triangles=168`）：

| class | models | faces | triangles |
|---|---|---|---|
| func_door | 14 | 84 | 168 |
| func_physbox_multiplayer | 4 | 24 | 0 |
| func_respawnroomvisualizer | 8 | 8 | 0 |
| **合计（逐行求和）** | **26** | **116** | **168** |

up-on 剩余拒绝 47 行：

| class | models | faces |
|---|---|---|
| func_nobuild | 17 | 102 |
| trigger_multiple | 10 | 63 |
| func_regenerate | 8 | 48 |
| func_respawnroom | 4 | 89 |
| trigger_hurt | 3 | 18 |
| func_nogrenades | 2 | 22 |
| trigger_once | 1 | 6 |
| trigger_capture_area | 1 | 6 |
| dispenser_touch_trigger | 1 | 6 |
| **合计** | **47** | **360** |

### 3.2 cp_snakewater_final1 @ tick 63000（L13 参数）

| 臂 | rc | secs | trace B | trace 行 | 帧 sha256 |
|---|---|---|---|---|---|
| sw-off | 0 | 63 | 23,567,732 | 142,608 | `6a74e44df380316aed77b93860e69907a452948fd66416d020224b032eb8b370` |
| sw-on | 0 | 62 | 23,861,014 | 144,351 | `6a74e44d…`（与 sw-off **逐字节相同**）|

```
sw-off  total=153 drawn=86 skippedMoving=67 skippedUnknown=0
        facesDrawn=3246 facesSkipped=386 worldFaces=12471 brushFaces=3632
sw-on   total=153 drawn=86 skippedMoving=49 skippedUnknown=0
        facesDrawn=3246 facesSkipped=318 worldFaces=12471 brushFaces=3632
```

配平 **`153 = 86 + 18 + 49 + 0`**；sw-on 动态 18 = `func_door 10 + func_respawnroomvisualizer 8`。
sw-on 剩余拒绝 49 行：`func_respawnroom 16/120`、`trigger_multiple 10/60`、`func_nobuild 8/48`、`func_regenerate 7/42`、`trigger_capture_area 5/30`、`func_dustmotes 1/6`、`func_achievement 1/6`、`trigger_hurt 1/6`，合计 49/318。

sw 帧 colors=39023 top_frac=0.043771（up 帧 colors=12529 top_frac=0.014092），两臂两图各自 2,582,406 B。

## 4 四条不变量（每臂都跑了，全绿）

1. `refused rows == skippedMoving + skippedUnknown`
2. `refused rows == rows(reason=moving) + rows(reason=unknown-class)`
3. `drawn + dynamicModels + refused == total`
4. `facesDrawn + facesSkipped + dynamicFaces(row-sum) == brushFaces`
5. on 臂：动态头 `models=` 与逐模型行数一致

四臂实测：`73=73+0` / `73=73+0` / `100+0+73=173` / `1182+476+0=1658`（up-off）；
`47=47+0` / `100+26+47=173` / `1182+360+116=1658`（up-on）；
`67=67+0` / `86+0+67=153` / `3246+386+0=3632`（sw-off）；
`49=49+0` / `86+18+49=153` / `3246+318+68=3632`（sw-on）。

## 5 两个算术陷阱（DB-3 落地时必须照这两个口径写断言）

**(a) 动态头的 `faces=` 不是逐行 `faces=` 的和。** up-on 头 `faces=84`，逐行求和 116；sw-on 头 `faces=60`，逐行求和 68。差值正好是那些**产生了 0 个三角形**的模型的 face 数（up：physbox 24 + visualizer 8 = 32；sw：visualizer 8）。原因是 `main.cpp:11343-11345` 打的是 `displayMap.dynamicBrushFaceCount`，该计数器只数**真的进了动态三角形缓冲的 face**，而逐行的 `faces=` 是模型自己的 `faceCount`。
→ **配平（`facesDrawn + facesSkipped + dynamicFaces == brushFaces`）必须用逐行求和**，用头值会差 32 / 8。S1 的 `dynamic_faces=` 字段取的就是逐行求和。

**(b) `faces=` 与 `faces×2 == triangles` 不普遍成立。** `func_physbox_multiplayer` 与 `func_respawnroomvisualizer` 的 `triangles=0 firsttriangle=0 bounds=(0.0,0.0,0.0)..(0.0,0.0,0.0)` —— 它们的 face 全被动态预算的采样规则挡掉了（`check=pass` 仍然成立，因为 0 三角形的行要求 firstTriangle==0 且 bounds 是零哨兵）。用 `faces*2` 估 triangles 会在 up 臂差 48、sw 臂差 8。

## 6 A5 的死结（本文件最重要的结论）

**今天四条臂的每一条拒绝行都是 `reason=moving`，没有一条 `nodraw-clip` 或 `unknown-class`。**

| 臂 | refused rows | reason=moving | reason=nodraw-clip | reason=unknown-class |
|---|---|---|---|---|
| up-off | 73 | **73** | 0 | 0 |
| up-on | 47 | **47** | 0 | 0 |
| sw-off | 67 | **67** | 0 | 0 |
| sw-on | 49 | **49** | 0 | 0 |

所以：任何「按今天的 trace 数一下有多少 nodraw 类」的写法，都会把 73（up）/ 67（sw）全部当成 nodraw，与 A1 的 47 冲突。DB-3 之前**无法**从 trace 区分 dynamic 与 nodraw —— 这正是 DB-3 存在的理由。
S1 因此用固定常量判，并在账本里留 `rows_reason_moving / rows_reason_nodraw_clip / rows_reason_unknown_class` 三行作前后对照。

`STAGE=expect` 在今天的新账本上**正确 exit 4**：
```
..   DB-3 not applied; missing evidence: reason=nodraw-clip-rows reason=unknown-class-rows skippedMoving-is-0
DB3-SPLIT=NOT-APPLIED (exit 4) -- correct while DB-3 is unmerged
```

## 7 产物清单

目录 `evidence/E/DB/db3-baseline-20261127/`（106 MB）：

| 文件 | bytes | sha256 |
|---|---|---|
| `LEDGER.txt` | 6,924 | `25948f2179769ea6ceff544791faafdb0f9648d3abb65464814ad55a9639b8ef` |
| `BASELINE-PIN.txt` | 1,867 | `187775eab62f657d3be2539c601f95f945a16a65065ce417d60a0854a9d05113` |
| `selftest.txt` | 1,970 | `606557915a440495b48f24bf46828d3e1b11f814326e59805ada722085169c97` |

每臂十个文件（`argv.txt`、`body-settings.ini`、`body-ui.ini`、`frame.bmp`、`frame.bmp.colors`、`ledger.txt`、`meta.txt`、`stdout.log`、`trace.log`、`trace.lf.log`）。关键几个：

```
arm-up-off  frame 87eed5d1…  trace 3e1d60071d400bdd49418d1eee295bb714453563c3a0c79ce7c66f87746a3475  1,514,465 B
arm-up-on   frame 87eed5d1…  trace 3634371d34ccf10edf9fd5581dfbec3de2eae50f349ac0b04c2802198c41d442  1,257,401 B
arm-sw-off  frame 6a74e44d…  trace 243373e82183dc40699b7fd9218f9918daa039ca9c5f796fdc5509abcf482c42 23,567,732 B
arm-sw-on   frame 6a74e44d…  trace d9c108886bfd257165d2cb56e1a1d66602b15436afd857d6a1ecfff90439fab3 23,861,014 B
```

settings 与 ui 的 launch 前 sha 全等于 seed（D-38 口径），launch 后被产品改写：settings_post 四臂统一 `c1a535c94d2019cc63aa8b29ba4763ae189a80925160146244e33ca29f030e2c`；ui_post 分两组（UP `5a39b103…`、SW `2090a903…`），与 L13/W3 观测一致。

原始 trace 是 CRLF，`trace.lf.log` 是去掉 \r 的副本；**grep `$` 锚定时必须用 `.lf.log`**，否则 `reason=moving$` 一条也匹配不到（这就是 S1 第一版统计出 0 条 moving 的原因）。

## 8 踩坑与修法（两次失败都在这里）

1. **`hostlock.sh run <owner> <cmd…>` 不认 `--`**。写成 `exec hostlock.sh run db3-s1 -- bash "$0"` 时 `--` 被当作程序名 → 13:38:58 那次 `ACQUIRED` 后立刻 `line 209: --: command not found` / `LOCKED-COMMAND-EXIT rc=127`（锁 1 秒内释放）。正确写法 `run db3-s1 bash "$0"`。
2. **`tee` 的日志只留了第一次失败的 2,231 B**（第二次启动前被第一次进程收尾覆盖）。**运行时请看各臂 `meta.txt` / `stdout.log` / `LEDGER.txt`，不要只看那个 .log**；第二次成功运行的完整输出在任务的 job 输出里。

## 9 下一步（不属于 S1）

- DB-3 落地后：用**同一个采集器**在新 exe 上重跑四臂，然后 `STAGE=expect` 应当 exit 0（今天 exit 4），并用本文件的 `LEDGER.txt` 逐项 diff。
- 那时 A2（off 臂旧计数器与行文本不变、只许新增行）才有意义：off 臂的 73/100/476/1658 与四张帧 sha 全部可以作为「不许变」的断言目标。
- A6 会 `bash build-target.sh` 重建，因此 DB-3 验收本身需要一个构建窗，不能进冻结窗口。
