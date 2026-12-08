# Spy 副手与左轮：序列名、逐帧曲线与观察目标（2026-12-06）

**任务：** `docs/reports/MASTER-TASKLIST-2026-12-05.md` 第 5 节 P0「Spy 隐身表与左轮」——「副手本身
已接入并通过空槽、隐藏、同屏、自由视角和回跳验收，见第 6 节。剩余项包括和原版同机位核对动画、
怀表切出与收起、第三人称与切换观察目标、隐身过程中主武器的显示条件，以及未隐身左轮开火和换弹。
优先短 POV 或专录，记录序列名与首末帧。」

---

## 0. 结论

| 项 | 状态 | 关键读数 |
|---|---|---|
| 序列名表 | **已建立** | `model_pose_probe --player-animation-test --dump-sequences` 直读 mdl |
| 怀表切出 / 收起 | **已测量** | 口袋表 `draw 20/21` @2874 → `holster 9/11` @2956，50 骨；腕表 `draw 20/21` @3386 → `idle 40/61` @3514，26 骨 |
| 左轮开火 | **已测量（逐帧）** | `seq=4 fire`，tick **30934–31001**，68 tick 走完 **2** 个 16 帧循环，首帧 `0/16`、末帧 `14/16` |
| 左轮换弹 | **已测量（逐帧）** | `seq=5 reload`，tick **31002–31078**，77 tick 推进姿态 `0→34/41` 后被打断 |
| 第三人称主窗格 | **本地修复并定向验证** | `--pane-mode 0 third` 现复用工作区追尾，播放 tick 1408 跟随玩家 1，距离 96，俯仰 0°。 [tick 1000 的 Spy 背影](../../.scratch/accept-dec06/camera-third-1000.png) |
| 切换观察目标 | **已定界** | STV 上 `--spectate-target` 被接受（`manual=1 rejected=0`）但同帧被导演句柄覆盖；POV 上无意义 |
| 隐身时主武器显示 | **按穷举关闭** | 两份录像的条件位词表里**没有隐身位**，产品侧也**没有**任何隐身处理 |
| 与原版同机位核对 | **未做** | 手上没有同机位的原版采集 |

短 POV 的左轮普查看到 `2/3`（切出、待机）。在动作专录中，较早的 `fire` 片段位于
ViewModel 切到 `c_spy_arms.mdl`（tick **29568**）之前，属于狙击手。直接按
`TIMELINE.md` 取 29640 会拍到待机。Spy 左轮的开火和换弹窗口为 **30934–31001**
与 **31002–31078**，见 §4。

| 录像 | 尺寸 | sha256 |
|---|---|---|
| `E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem`（短 POV） | 5497243 B | `19554a89b8a0d1a7671a1e6fa79ed44c632a5477496e7225ded04dac7032360c` |
| `E:/demo测试/cp_process_f12/动作素材/demotest231312314444.dem`（动作专录） | 6283371 B | `0c33e5ef868f00f21f55f8b87b7094ce3d58a0fcdb80768b920dd23f625c524c` |
| `E:/demo测试/koth_bagel_rc11/STV/dfbce608…-koth_bagel_rc11.dem`（SourceTV） | 64600031 B | `0e8197dcc1fe18ca1028aba0fe09df2db291f7c64c4f54e9476e658199cea37d` |

所有截图均为 1280×720（`TF2_NATIVE_WINDOW_SIZE=1280x720`），BMP 2506566 B。

---

## 1. 序列名表：先把号对上

序列号是网络字段 `m_nSequence`，只对「模型文件里的序号」有意义；没有模型侧的标签表就无法判断
`seq=4` 到底是开火还是换弹。这一节是本轮所有后续读数的前提。

```
native/build-nmake/model_pose_probe.exe --player-animation-test \
  --tf-root "D:/SteamLibrary/steamapps/common/Team Fortress 2/tf" \
  --model <mdl> --moving-sequence 0 --dump-sequences
```

`--moving-sequence` 是**必需**的：不给它探针会以
`FAIL player-animation-test reason=sequence-picker-missing detail=idle=3 moving=-1` 退出（它要
两个以上序列才能做相位对比）。

**`models/weapons/c_models/c_spy_arms.mdl`**（`animSource=c_spy_animations.mdl`，separate=1，61 骨，59 序列）:

| seq | label | frames | flags |
|---|---|---|---|
| 3 | `idle` | 41 | 1 |
| 4 | `fire` | **16** | 2 |
| 5 | `reload` | **41** | 2 |
| 7 | `eternal_draw` | 31 | 2 |
| 8 | `eternal_idle` | 51 | 2 |
| 33 | `knife_draw` | 31 | 2 |
| 44 | `c_sapper_drawDeployed` | 31 | 2 |

**`models/weapons/v_models/v_watch_spy.mdl`**（separate=0，26 骨，**只有 3 个序列**）和
**`v_watch_pocket_spy.mdl`**（同样是 3 个标签，但 **50 骨**）：

| seq | label | frames |
|---|---|---|
| 0 | `draw` | 21 |
| 1 | `idle` | 61 |
| 2 | `holster` | **11** |

两只表的标签完全一样，只有骨骼数不同——这正是 §2 里「同一条 vmOffhand 行 `bones=` 从 50 变 26」的
原因，不是骨骼合并出错。

---

## 2. 怀表：切出与收起

副手实体在 `testdemo111` 上是 **slot 217**（`CTFViewModel`）。它的网络序列写入一共 **6** 次、
**3** 个不同值：

```
vm-entity  index=217 class=CTFViewModel ticks=2098..27243 sequenceWrites=6 sequenceChanges=5
           distinctSequences=3 modelChanges=3
vm-sequence index=217 sequence=0 writes=3 firstTick=2098
vm-sequence index=217 sequence=1 writes=2 firstTick=2928
vm-sequence index=217 sequence=2 writes=1 firstTick=2934
vm-transition index=217 tick=2928 from=0 to=1
vm-transition index=217 tick=2934 from=1 to=2
vm-transition index=217 tick=3345 from=2 to=0
vm-transition index=217 tick=3446 from=0 to=1
vm-transition index=217 tick=3618 from=1 to=0
```

产品侧读到的 `scene: vmOffhand` 行（写入在前、绘制读在后，所以行上的 tick 略晚于上表的写入 tick）：

| play tick | 行 | stdout |
|---|---|---|
| 660 | **0 条** | 无 `capture: viewmodel offhand` |
| 850 | `tick=2874 seq=0 label=draw frame=20/21 bones=50 model=…v_watch_pocket_spy.mdl` 与 `tick=2956 seq=2 label=holster frame=9/11 bones=50 …pocket…` | `capture: viewmodel offhand vertices=29079 ranges=2 bones=50` |
| 900 | `tick=2874 … draw 20/21 bones=50 pocket` | 无 |
| 1000 | `tick=2874 … draw 20/21 bones=50 pocket` | 无 |
| 1408 | 3 条，末条 `tick=3514 seq=1 label=idle frame=40/61 bones=26 model=…v_watch_spy.mdl` | `…vertices=10707 ranges=2 bones=26` |
| 1492 | 4 条，末条 `tick=3598 seq=1 label=idle frame=10/61 bones=26 watch_spy` | `…vertices=10707 ranges=2 bones=26` |

要点：

1. **切出与收起都在同一条时间线上被读到**：`draw 20/21` @2874 之后 `holster 9/11` @2956，
   两个姿态都在播放中（不是首帧也不是末帧），说明这是一个真实的 `draw→holster` 过渡，
   而不是「表一直挂着」。
2. **空槽是真正的空**：660 那一帧副手行 0 条、stdout 也没有 offhand 绘制行——
   `capture: viewmodel offhand` 只在绘制块真的跑过时打印，所以这是一个计数，不是观感。
3. **表的模型在 tick 3386 前后换过**：`pocket`（50 骨、29079 顶点）→ `watch_spy`（26 骨、
   10707 顶点）。两条模型的标签相同，换的是模型不是语义。
4. 断言用的**首末帧**：`draw` 首帧 `0/21`→可到达 `20/21`；`holster` 11 帧、观测到 `9/11`；
   `idle` 61 帧、观测到 `40/61` 与 `10/61`。

---

## 3. 左轮：开火与换弹的逐帧曲线

### 3.1 先把「一帧对应哪一 tick」校正过来

`--capture-sequence <dir> <startTick> <count>` 会按**连续 tick** 每 tick 存一张 BMP。但 trace 里的
`scene: vmAnim` 行是**先于**该帧的 `draw: begin tick=` 打出来的——第一版映射（帧号 i → tick
start+i）因此把每一行都算成孤立一 tick 的 run，读数全部作废。正确的规则是
**一条 vmAnim 行属于它之后的第一条 `draw: begin tick=`**（`.scratch/t117-spy/mapstrip3.py`）。

把这条规则套到 `fire-reload-strip`（起点 30830，270 帧，28936 行 trace，414 个 draw tick）：

| 序列 | 模型 | 帧区间 | tick 区间 | 帧数 | 姿态 |
|---|---|---|---|---|---|
| seq=4 `fire` | c_spy_arms | 0..10 | 30830–30840 | 11 | 10..14/16 |
| seq=5 `reload` | c_spy_arms | 11..87 | 30841–30917 | 77 | 0..34/41 |
| seq=3 `idle` | c_spy_arms | 88..103 | 30918–30933 | 16 | 0..6/41 |
| **seq=4 `fire`** | c_spy_arms | **104..171** | **30934–31001** | **68** | **0..14/16** |
| **seq=5 `reload`** | c_spy_arms | **172..248** | **31002–31078** | **77** | **0..34/41** |
| seq=3 `idle` | c_spy_arms | 249..258 | 31079–31088 | 10 | 0..4/41 |
| seq=44 `c_sapper_drawDeployed` | c_spy_arms | 259..269 | 31089–31099 | 11 | 0..5/31 |

### 3.2 开火：68 tick 里走完两个 16 帧循环

窗口 30934–31001 的姿态阶梯（`.scratch/t117-spy/poses.py`）：

```
0×3 1×2 2×2 3×2 4×3 5×2 6×3 7×1 8×3 9×2 10×2 11×2 12×2 13×3 14×2
0×3 1×2 2×2 3×2 4×3 5×2 6×2 7×2 8×3 9×2 10×2 11×2 12×2 13×3 14×2
```

- 同一条阶梯**重复两遍**，即这段窗口里 `fire` 剪辑**绕回了一次**：两发。
- 每帧停留 **2–3 tick**，一圈 16 帧约 **34 tick ≈ 0.51 s**（66.67 tps）。
- 首帧 `0/16`、末帧 `14/16`——这就是任务要的「首末帧」。
- 剪辑在 14/16 处被打断去换弹，**没有播完 15/16**：断言只能钉 0 与 14，不能钉 16。

### 3.3 换弹：只推进到 34/41 就被下一条序列顶掉

```
reload  ticks 31002..31078 n=77  poseRuns: 0×3 1×2 2×2 3×2 4×3 … 32×2 33×2 34×1
reload  ticks 30841..30917 n=77  poseRuns: 0×3 1×2 2×2 3×2 4×3 … 32×2 33×2 34×1
```

- 两段换弹**长度完全一样**（都 77 tick），姿态都单调从 `0/41` 推到 `34/41`，**平均约 2.2 tick/帧**。
- 都停在 34 而不是 41：41 帧全播完需要约 91 tick，但网络在 31079 就写了 `idle`。
  也就是说这份录像里的换弹是**被中断**的，不是播完的。
- 这与 Source 的语义一致：换弹序列的终止由武器 tick 决定，而不是序列长度。

### 3.4 图像证据

270 帧全部落盘并用哈希确认**不是静止画面**：相邻帧哈希两两不同，姿态重复时哈希也重复
（例如帧 16 与 17 同为 `a60dc0139464…`）。由这些帧拼的 16 格接触表
`fire-strip-sheet.png`（1280×576）里可以看到手与左轮的相对姿态逐格变化。

---

## 4. 时序校正：为什么直接拍 29640 会拍到 `idle`

`TIMELINE.md:184-192` 把 spy 段写成 `fire @ 29640` / `reload @ 31062`。直接按它拍：

- `--capture-tick 29640` → trace 里是 `entity=41 sequence=3 frame=24/41`，也就是 **idle**；
- `--capture-tick 31062` → 落在换弹窗口内（`sequence=5 frame=3/41`），这一条是对的。

原因在模型切换点：**Vm 实体 41 直到 tick 29568 才从 `c_sniper_arms.mdl` 换成
`c_spy_arms.mdl`**。29640 时切模型已经完成，但那一发的 `fire` 剪辑早就播完了（本段录像的
开火在 30848 那次换弹之后）。`--capture-sequence 29300 60` 拉出的整条 strip 里
**没有一行 `c_spy_arms`**——全是 `c_scout_arms`/`c_sniper_arms`，这就是最直接的证据。

**正确的 spy 开火窗口是 tick 30934–31001，换弹是 31002–31078。** 上一轮据 `TIMELINE.md` 报告
的「29640 是开火」应当据此作废。

---

## 5. 第三人称与观察目标

### 5.1 `--pane-mode third` / `free` 在这个构建里没有追尾机位

`--pane-mode 0 third` 与 `--pane-mode 0 free` 都被接受（`main.cpp:6351-6368`，
`paneCameraModeFromName` 在 `main.cpp:811-816`，trace 打印
`paneMode: pane=0 mode=third-person source=cli`），但：

- 两张图 **逐字节相同**：`spy1408-third.bmp` 与 `spy1408-free.bmp` 都是
  `6f8e490ddcc29585…`，`cmp -l` 差异 **0** 字节；
- 画面是**整张地图的俯视轨道**（`pane: draw=10 … camera=orbit`），不是追尾；
- 同一次运行的 trace 里 `gpu: viewmodel frame` 的
  `placement=(0.00,0.00,0.00) fov=90 near=0.0000 far=0.0000 distance=0.0000 radius=0.0000`，
  `gpu: viewmodel centre … onScreen=0`，且**没有** `capture: viewmodel offhand` 行。
  也就是说非第一人称**关掉了 ViewModel 通道**（这是对的），但机位没有换成追尾。

### 5.2 `--chase-camera` 才是真的第三人称

- 1408 跑了出 11 条 `chase:` 行，1000 跑了 8 条，首条形如
  `chase: tick=128 dist=96.000 distWanted=96.000 distApplied=96.000 hit=0 frac=1.0000 traced=1 distanceOverride=0.0 pitch=0.0616 yaw=0.0308 eye=-3904.000,63.948,452.184`。
- 图像上：`spy1000-chase.bmp` 是**从背后看到 Spy 本身体**在街上走（棕色西装、背影）；
  `spy1408-chase.bmp` 是同一街区但没有身体入画（机位对、被摄者不在取景里）。
- 追尾**不会**关掉第一人称视图模型：1408-chase 仍有 22 条 vmAnim + 3 条 vmOffhand，1000-chase
  有 16 + 1。这与旧验收 harness 的行为一致，属于既有约定，不是本轮的回归。
- 身体隐藏规则在 `main.cpp:16743-16764`：`g_spectateCameraHiddenEntity` 只在
  `g_cameraMode.mode() == CameraMode::FirstPerson` 时设置，第三人称/自由视角/追尾/
  `--debug-camera` 都保留身体；`--world-show-own-body`（`main.cpp:6529/:6532`）是诊断开关。

### 5.3 切换观察目标：在 STV 上被导演句柄覆盖

在 `koth_bagel_rc11` 的 SourceTV 录制（`recording=SourceTV`、`source_tv=1`、100632 tick）上，
同参数三次运行（`--playback-speed 64 --capture-tick 5298`）：自动、`--spectate-target 6`、
`--spectate-target 12`，**三张图 sha256 全部相同**（`c338ff6f6bc8d27e…`），
即人工选择**没有改到任何像素**。

导演行说明了为什么：

```
spectate: tick=26796 dead=1,10 corpses=0 target=3 src=director tr=0 prog=0.000
          focus=1227.5,-400.5,384.0 deaths=0 handovers=0 notarget=0 resync=0
          manual=1 rejected=0 director=3 stable=0 hidden=2 lastdeath=-1
```

`manual=1 rejected=0` = 选择被**接受**了；但 `src=director target=3` = 同一帧立刻又采用了录像
自带观察句柄。机制在 `native/src/spectate_target.cpp` `update()`：第 5 步应用人工选择，
第 6 步 `if (directorUsable) { desired = handle.entityIndex; desiredSource = Director; }
else if (targetAlive) { … }` —— 只要演示里的 `m_hObserverTarget` 解得出、可观察且活着，
人工选择就在下一行被覆盖。人工选择只在**句柄不可用**的帧里存活。

这不是缺陷：`spectate-check.sh` 的 E 段已经在另一份 STV 样本
（`D:/TF2_Demo_Player/testdata/demos/bb841c6d…cp_snakewater_final1.dem`，`SPEED=8`、
`ALIVE_TICK=12000`）上钉过 **人工选择被保持** 的形状（`target=6 src=manual tr=0`、
`manual=1 rejected=0`，且 `--spectate-target 5000` 会打红）。所以「切换观察目标」在产品里
**可切换、且规则已有门禁**；koth_bagel 这份样本只是在多数帧里导演句柄优先。POV 录像上
`--spectate-target` 天然无效（`p4-fx-aura-check.sh:15` 已注明）。

---

## 6. 隐身：这一项按穷举关闭，而不是靠猜

任务项的措辞是「隐身过程中主武器的显示条件」。要验证它，先得能**读出隐身状态**。结论是：
**这两份录像里没有暴露任何隐身条件位，产品侧也没有任何隐身处理**，因此这一项在现有素材上
不可验证，也不应被实现成猜测。

### 6.1 录像的条件位词表（`demo_open_probe --scan --fx-census`）

`koth_bagel` POV（`condEdges=79`）：

```
CTFPlayer.m_nPlayerCond writes=58 changes=57
  values=0:22, 1:1, 3:3, 4:1, 8:8, 12:7, 16:1, 128:7, 2097152:7, 33554432:1
m_nPlayerCondEx  writes=1  values=0:1
m_nPlayerCondEx2 writes=1  values=0:1
m_nPlayerCondEx3 writes=23 values=0:12,262144:11
m_nPlayerCondEx4 writes=1  values=0:1
fx-zoom 只出 6 条（实体 1，tick 7098/7190/7731/7778/8008/8028）
```

动作专录（`condEdges=68`）：`m_nPlayerCond writes=40` 共 19 个不同值，最大到
`10486048`/`33554560`；`Ex writes=8 values=0:5,512:1,32768:2`；
`Ex3 writes=26 values=0:14,262144:12`；另有 `CWeaponMedigun.m_flChargeLevel writes=5617` 与
`fx-charge tick=31109 owner=1 target=3 kind=uber on=1 … to 31642 on=0`。

**2026-12-08 更正：`TF_COND_STEALTHED` 是 word 0 的 `1<<4 = 16`。** 原记录核对了 bit 9，不能据此排除隐身。按 Source `tf_shareddefs.h` 的 `ETFCond` 顺序及 `tf_player_shared.cpp` 的 `InCond` 核对 `m_nPlayerCond` 与 `_condition_bits`，Pl Upward、Snakewater、Sunshine 分别检出 92、1、8 个 ON 边，无边记录截断。
整个语料里唯一的 512 出现在动作专录的 `Ex` 词里（`0:5,512:1,32768:2`）。

### 6.2 产品侧根本没有隐身代码

`grep -rn 'cloak|Cloak|CLOAK|STEALTH'` 在 `native/` 只命中三处，且都无关：
`native/docs/world-materials-2026-10-05.md:22/:31` 与 `native/tools/world_material_probe.cpp:134/:138`
——那是地图名 **`cp_cloak`**，与 Spy 隐身无关。

`TF_COND_` 在整个 `native/` 只出现三次：

| 位置 | 常量 | 用途 |
|---|---|---|
| `native/src/demo_header_entity.cpp:634` | `kZoomed = 1 << 1` | 开镜 |
| `native/tools/demo_open_probe.cpp:2331` | `kZoomed = 1u << 1` | 探针同义 |
| `native/src/demo_tick_audit.cpp:686` | `kCondTeleportedBit = 1u << 6` | 传送审计 |

条件位在产品里只被用于三件事：开镜 HUD（上面两处 `kZoomed`）、传送判定，以及
`gameplay_effects.cpp:392-412` 把 `m_nPlayerCond`/`Ex..Ex4` 累加进 `player.cond[0..3]`，
再由 `main.cpp:20892-20912` 只用于 `uberBodyTint` / `critWeaponTint`。**视图模型可见性
从未读过条件位**。

### 6.3 因此

- 「隐身时主武器是否显示」**不是本产品已实现的行为**，也不是这两份录像能提供证据的问题。
- 要真正做这一项，前置条件是：(a) 一份**确证**带 `TF_COND_STEALTHED` 的短 POV；
  (b) 给探针加一个原始条件边打印块（`native/tools/demo_open_probe.cpp:2293-2321` 之后，
  结构体已就绪：`native/include/demo_tick_audit.h:260-271` 的
  `DemoFxCondEdge { tick, entity, word, conditionList, rose, fell }` 与
  `std::vector<DemoFxCondEdge> condEdges`）；
  (c) 渲染侧加一个可见性旋钮——目前
  `native/src/native_renderer_viewmodel.cpp:1240-1277` 的 offhand/weapon 绘制块
  **没有任何可见性或 alpha 开关**，`native/include/native_renderer.h:2215-2217` 的
  `setViewModelOffhandPose(offset, count)` 也只管骨骼偏移。
- 本条建议在任务表里改成**阻塞**，并写明阻塞点，而不是继续当作「待验收」。

---

## 7. 还没做的

1. **与原版同机位核对动画。** 手上没有原版采集，本报告的序列名与首末帧是**产品自身**的读数，
   不是与原版的对照。
2. **一份覆盖 `fire` 与 `reload` 完整播完的短 POV。** 现有专录里开火只绕回一次、
   换弹在 `34/41` 被中断，所以「末帧 `15/16`」和「换弹播完 `40/41`」仍未取到。
3. **第三人称的覆盖。** 主窗格已验证一个 POV 的水平追尾。贴墙命中、STV、第二窗格和分屏/画中画矩阵待验。
4. **产品 tick 与 `TIMELINE.md` 的对齐**没有回写进 `TIMELINE.md`，只在 §4 记录。

`viewmodel-offhand-check.sh` 已在 `004d2d59` 加入。12-06 用本地产品复跑 23 项，结果
`VIEWMODEL-OFFHAND=PASS`。覆盖空槽、`EF_NODRAW`、口袋表出入场、腕表待机及确定性、on/off
像素差与非法参数。 [运行日志](../../.scratch/accept-dec06/offhand.log)

---

## 8. 怎么复现

```bash
cd /d/TF2_Native_Worktrees/t117-merge
export TF2_NATIVE_WINDOW_SIZE=1280x720

# 1) 序列名表
./native/build-nmake/model_pose_probe.exe --player-animation-test \
  --tf-root "D:/SteamLibrary/steamapps/common/Team Fortress 2/tf" \
  --model models/weapons/c_models/c_spy_arms.mdl --moving-sequence 0 --dump-sequences

# 2) 副手实体的序列时间线
./native/build-nmake/demo_open_probe.exe --scan --viewmodel-census --snapshot 27509 \
  "E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem"

# 3) 副手逐帧读数（一次运行只有一张图，按 tick 各跑一次）
./native/build-nmake/tf2_demo_native.exe --hidden-window --audio-disabled \
  --playback-speed 64 --capture-tick 850 --capture-frame .scratch/t117-spy/spy850.bmp \
  "E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem"

# 4) 左轮开火/换弹的逐帧条带（每 tick 一张 BMP）
./native/build-nmake/tf2_demo_native.exe --hidden-window --audio-disabled \
  --playback-speed 64 --capture-sequence .scratch/t117-spy/fire-reload-strip 30830 270 \
  "E:/demo测试/cp_process_f12/动作素材/demotest231312314444.dem"

# 5) 把 vmAnim 行映射回 tick（规则：行属于它之后的第一条 draw: begin tick=）
python .scratch/t117-spy/mapstrip3.py
python .scratch/t117-spy/poses.py
```

注意：`TF2_NATIVE_TRACE` 必须是 **Windows 路径**（`cygpath -m`），给 MSYS 路径时产品
不写 trace 且不报错。

---

## 9. 仓库状态

- **未改产品代码**。本轮的改动只有上一份报告已列的榴弹弹巢实现；Spy 这一项全部是测量。
- `docs/reports/MASTER-TASKLIST-2026-12-05.md:52` 的 Spy 条目按本轮结果改写（见该文件）。
- 本轮所有证据在 `.scratch/t117-spy/`（截图、trace、映射脚本），未入库。
- 共享主机锁在收工时 `FREE`，`product_processes=0`。
