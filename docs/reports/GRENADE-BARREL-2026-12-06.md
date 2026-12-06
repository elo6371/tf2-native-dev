# 榴弹弹巢旋转：录像时钟上的 0.2666 秒曲线（2026-12-06）

**任务：** `docs/reports/MASTER-TASKLIST-2026-12-05.md` 第 5 节 P0「榴弹弹巢」——「看
`tf_weapon_grenadelauncher.cpp::UpdateBarrelMovement` 和 `ViewModelAttachmentBlending`。先普查
`m_iCurrentTube/m_iGoalTube` 和变化 tick，再按录像时钟复现原版旋转曲线。只更新
`procedural_chamber` 及其子骨骼，保留第 `10444` 帧已经验证的手、弹、枪对齐。验收开火后换管、
循环完成和倒退跳转。」

---

## 0. 结论

弹巢旋转已经实现并接入产品，门禁 `grenade-barrel-check.sh` 全绿（普通臂 48 条 OK、零 FAIL；
`--mutation` 臂 4/4 变异全部被具名读数打红）。

| 读数 | 值 |
|---|---|
| 录像 | `E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem`，5497243 B，sha256 `19554a89…360c` |
| 产品截图（on） | 2506566 B（1280×720），sha256 `c757f6138ff2722e1a9b7bc06e072bb4c34263dc103bc36c81309aac8920f603` |
| 产品截图（off） | 2506566 B，sha256 `6930f1b42f0de3922f268843723610f3a476d519f691c39bcb5939a095594f04` |
| on/off 差异 | **7841** 字节（整帧 2506566 的 0.31%） |
| on 两次运行 | 逐字节相同（一次性确定性，同机同参数） |
| 定态读数 | `tube=4 goal=4 angle=240.000 bone=3 applied=1 rotated=1 settled=1 reason=settled` |
| 曲线峰值 | 63.407°（第 13 步），第 18 步回到 60.000° |

**一处必须说清楚的边界：** 这份录像的实体历史检查点是稀疏的（约 2300–2400 tick 一个），而一次
换管混合窗口只有 18 tick 宽，所以**产品侧只能观察到已经定态的弹巢**；「不等对混合」这条路径由
`demo_open_probe --grenade-barrel-selftest` 证明，不是由某张截图证明。见 §5。

---

## 1. Source 语义（实现依据）

读 `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src`（检出 `1b81dde`）：

- `tf_weapon_grenadelauncher.cpp:635-677` `UpdateBarrelMovement`：弹巢共 **6** 管，每管 **60°**；
  换管动画时长 **0.2666 秒**；曲线是三点 Hermite，控制点为 `(0,0)`、`(0.7519, 63.546)`、
  `(1.0, 60.0)`。中间控制点 **高于** 60°，所以枪机会过冲到 63.546° 再回落，这正是原版那种
  「甩过去再停住」的手感。
- `tf_weapon_grenadelauncher.cpp:679-698`：第一人称下旋转的是 `procedural_chamber`。
- `tf_weapon_grenadelauncher.cpp:622-630`：`m_flBarrelRotateBeginTime` 在对子
  `m_iCurrentTube/m_iGoalTube` 变得不相等的那一 tick 写下，混合窗口从这里开始。
- 基准角 = `60 × m_iCurrentTube`，所以目标 4 管 = 240°，而 5→0 的回绕会从 300° 一路升到
  363.407° 再落到 **0.000°**（6×60 与 0 是同一个弹膛面）。

---

## 2. 实现

新增模块 `native/include/grenade_barrel.h` + `native/src/grenade_barrel.cpp`（构建目标
`tf2_core`，产品与 `demo_open_probe` 共用，见 `native/cmake/tf2-libraries.cmake`）：

- `GrenadeBarrelCurve`：`kRotationTimeSeconds=0.2666f`、`kTubeCount=6`、`kDegreesPerTube=60.0f`、
  `kPoints` = 上面那三个控制点。
- `evaluateGrenadeBarrelAngle(input)`：纯函数，吃「当前管 / 目标管 / 混合起点 tick / tickRate /
  当前 tick」，吐「管号、相位、部分角、基准角、总角、是否定态」。相位 < 0 夹到 0（倒退跳转
  落在窗口起点之前），相位 ≥ 1 直接报定态。拒绝路径各有具名字符串：`barrel-props-missing`、
  `tick-rate-invalid`、`tube-out-of-range`。
- `applyGrenadeBarrelRotation(...)`：在**已合并的**武器骨架上，算出弹巢骨的世界帧
  `frame = multiplyTransforms(skin, inverseBind)`，再对整个子树施加**一个**模型空间增量
  `frame · rotationZ(radians) · frame⁻¹`。之所以整体施加而不是逐骨重组：合并后子骨的矩阵可能
  字面上就是父骨的矩阵（`native/src/wearable_pose.cpp:118-123`），逐骨算会把它们从父骨上撕开。
- 全部或全不做：任何一步出现非有限值就整体返回 false、不碰输入，因为渲染器只要收到一根非有限
  骨骼就会拒绝整批上传（`Renderer::uploadBoneMatrices`，`native/src/native_renderer_entity.cpp:78-86`）。

产品侧接线（`native/src/main.cpp`）：

- `--viewmodel-barrel on|off`（解析在 :5909/:5912 的**预梯子块**里；这个 else-if 梯子已经在
  MSVC 的 C1061 嵌套上限上，任何新分支都必须放到预梯子块）。
- `applyBarrelRotation`（:21719-21795）放在合并块**之后**——旋转必须作用在合并后的骨架上。
  它从 `currentEntityStates[lastWeaponEntity]` 读 `m_iCurrentTube/m_iGoalTube`，用目标属性的
  `lastWriteTick` 当混合起点（对应 Source :622-630），然后把合并矩阵按 `skinBoneOffset` 拷出、
  旋转、拷回。
- 唯一一条 trace：`scene: vmBarrel entity=%d bone=%zu tube=%d goal=%d angle=%.3f settled=%d
  applied=%d rotated=%zu reason=%s`（:21789）。

---

## 3. 骨骼表：为什么是 index 3

`model_pose_probe --dump-bone-usage` 实测 `models/weapons/c_models/c_grenadelauncher/c_grenadelauncher.mdl`：
**7 根骨、25122 个顶点**。

| index | 骨名 | 权重顶点 |
|---|---|---|
| 0 | `weapon_bone` | 9042 |
| 1 | `weapon_bone_1` | 8946 |
| 2 | `weapon_bone_2` | 0 |
| 3 | **`procedural_chamber`** | **5190** |
| 4 | `weapon_bone_3` | 1374 |
| 5 | `c_weapon_stattrack` | 0 |
| 6 | `weapon_bone_4` | 570 |

弹巢本身就是这根骨（它的三个子骨加起来只有 1944 个权重顶点），所以「只转
`procedural_chamber`」等价于「只转弹巢」。同一批探针还确认了两件事：

- `models/weapons/w_models/w_grenadelauncher.mdl` 只有 4 根骨、**没有** `procedural_chamber`。
- `models/weapons/v_models/v_grenadelauncher_demo.mdl` 有 55 根骨（`weapon_bone` 在 index 47），
  同样**没有** `procedural_chamber`。

也就是说这个功能只可能作用在 `c_` 系列枪身上，回退分支不是巧合而是实测结论。

---

## 4. 弹巢普查与曲线（同一份录像，探针直读）

`demo_open_probe --scan --tube-census <demo>`（`native/tools/demo_open_probe.cpp:2377-2428`）
先逐条列出 `m_iCurrentTube/m_iGoalTube` 的每一次写入，再用产品同一个
`evaluateGrenadeBarrelAngle` 把每次换管的曲线在 66.6666641 tick/s 上逐 tick 打出来。

- `tube-census entities=2`
- `tube-entity index=289`：currentWrites=5 goalWrites=5 pairChanges=9 unequalRows=4，首次 11980，
  末次 12245，`lastCurrent=4 lastGoal=4`，dropped=0。
- `tube-entity index=339`：currentWrites=9 goalWrites=9 pairChanges=15 unequalRows=7，首次 4193，
  末次 10854，dropped=0。
- 实体 289 的换管起点：12106(→1)、12146(→2)、12187(→3)、12227(→4)，目标写入后 18 tick 落定，
  正好 `0.2666 s × 66.67 tps ≈ 17.8`。
- 实体 339 共 **7** 次换管（含 5→0 回绕，以及回绕之后又一次 0→1，所以是 7 而不是 6）。

曲线读数（11 行全部同形）：

```
0→1 begin=12106 base=0.000
  0.000;1.014;3.844;8.169;13.671;20.030;26.926;34.040;41.053;47.644;53.495;58.285;
  61.696;63.407;63.346;62.444;61.259;60.289;60.000       peak=63.407 settledAt=18
5→0 begin=10795 base=300.000
  300.000;301.014;…;361.696;363.407;363.346;362.444;361.259;360.289;0.000
```

每一步都是在基准角上加上同一段 0→60 的曲线，所以 1→2 收在 120.000、2→3 收在 180.000、
3→4 收在 240.000、4→5 收在 300.000；5→0 从 300.000 冲过一整圈后落回 **0.000**，反证
`flBaseDeg = 60 × m_iCurrentTube` 这个换算。

---

## 5. 画面：一张定态截图，和一张做不到的混合帧

`--capture-tick 10428`（播放 tick，对应服务器 tick 12534）`--playback-speed 64`，
`TF2_NATIVE_WINDOW_SIZE=1280x720`，隔离 settings/ui：

| 运行 | rc | 落点 | 帧 | vmBarrel 行数 |
|---|---|---|---|---|
| on1 | 0 | 10428 | 2506566 B | 4 |
| on2 | 0 | 10428 | 2506566 B | 4 |
| off | 0 | 10428 | 2506566 B | **0** |

- on1 与 on2 逐字节相同 → 同一参数的截图是确定性的，可以钉 sha256。
- on 与 off 相差 7841 字节 → 弹巢确实动了像素，而不是噪声（门禁下限 2000）。
- off 一次都不打印 `scene: vmBarrel` → 开关关掉的是整条读数，不是只改了一个数字。
- 这一帧画的枪身是 `models/weapons/c_models/c_grenadelauncher/c_grenadelauncher.mdl`
  （entity 289 / `worldModelIndex` 342），合并 7 根骨，弹巢骨的读数就是
  `tube=4 goal=4 angle=240.000`。
- 同一份录像在 play 8748 画的是 `c_quadball` 换皮枪（entity 339），它的骨表里没有
  `procedural_chamber`，trace 里连 `vmWeaponPose` 都没有——这是天然的反向对照：功能在
  该沉默的地方沉默。

**做不到的那一半：** `queryEntitySnapshotAtOrBeforeTick`
（`native/src/demo_header_entity.cpp:982-1122`）在本录像上永远解析到**检查点**而不是请求
tick：实测解析到 10164、10552、10811、11860、12249、12508，间隔 2300–2400 tick，而换管混合
窗口只有 18 tick 宽。于是「相位 0<phase<1 的中间态」在这份录像上**不可能**落进任何一帧。
只在请求 tick 恰好等于检查点时才 `stale=0`。这条边界写进了门禁注释和
`docs/GATES-UNREGISTERED.md` 的登记理由，混合路径由自检（`blend-open`、`blend-between-bases`、
`blend-elapsed`、`blend-closes-on-goal`、`blend-rewound-clamped`）证明。

另外解释了早先 play 10009 的「空跑」：那次解析到 11860，早于实体 289 的首次弹巢写入 11980，
所以读数是 `reason=barrel-props-missing`，on/off 两张图逐字节相同（这是正确的拒绝）。

---

## 6. 门禁 `grenade-barrel-check.sh`

新增仓库根门禁，按 `segmented` 类登记进 `docs/GATES-UNREGISTERED.md`
（`gate-registry-check.sh` → `GATE-REGISTRY=PASS gates=116 registered=54 excluded=62`）。
放进 named exclusion 而不是塞进 `verify-all.sh` 的第 44 步：它需要 TF2 资源、这份录像和三次
宿主锁，正是 `segmented` 在这个仓库里的含义，而且不会动 `verify-all` 钉死的 43 步计数。

两个臂：

1. **读数臂**（48 条断言）：A1 模块自检 27 项；A2 普查（2 个实体、11 条曲线、峰值 63.407°、
   `settledAt=18`、每条基准角 = 60×当前管、回绕落在 0.000）；A3/A4/A5 三次产品截图
   （落点 tick、帧长、枪身路径、合并次数、`tube/goal/angle/bone/applied/rotated/settled`、
   off 不打印读数、on1==on2、on≠off、字节差 ≥2000）。
2. **变异臂**（`--mutation`，4 个变异，逐个改名读数）：

| 变异 | 位置 | 打红的读数 |
|---|---|---|
| m1 曲线丢掉过冲 | `{{0.7519f, 63.546f, 0.0f}}` → 60.0 | `curve-overshoot` |
| m2 每管 60° 变 30° | `kDegreesPerTube` | `settled-base-180` |
| m3 只取基准角 | `out.angleDegrees = out.baseDegrees;` | `blend-between-bases` |
| m4 合并不再认弹巢骨 | `return bone.name == "procedural_chamber";` | 产品 trace 里 `vmWeaponPose` 与 `vmBarrel` 双双归零 |

每个变异都验证了「源码按字节还原」（`git hash-object` 对比）并且「还原后的树能重建」。实测
`MUTATION-CAUGHT=PASS (4 defects, each with its own named reading)`、`GATE_RC=0`。

| 运行 | 结果 | 用时 |
|---|---|---|
| `bash grenade-barrel-check.sh` | `GRENADE-BARREL=PASS`（48 OK / 0 FAIL），rc=0 | 74.7 s（修正引用后重跑同结果） |
| `bash grenade-barrel-check.sh --mutation` | `MUTATION-CAUGHT=PASS`（4/4），rc=0 | 209.2 s |
| `bash tools/gate-lint.sh grenade-barrel-check.sh` | `GATE-LINT=PASS findings=0` | — |
| `bash gate-launch-hygiene-check.sh` | `GATE-LAUNCH-HYGIENE=PASS violations=0` | — |

门禁自己取宿主锁、自己建隔离的 settings/ui 副本（D-22/T86）；两次运行之间源码树逐字节不变。

---

## 7. 还没做的

1. **混合帧的同机位对拍。** 要一张相位在 0 和 1 之间的截图，需要一份检查点足够密的录像
   （或给产品加一个「按检查点对齐重放」的路子），现有这份做不到，见 §5。
2. **与原版同机位核对手、弹、枪。** 12-06 用本地构建重跑 `10444 / 10450 / 10460`，
   六帧的实际客户区均为 `1904×1021`，动画读数为 `2/21 → 4/21 → 9/21`。
   弹巢 on/off 分别改变 `11523 / 11400 / 6964` 个像素，差异框落在枪身区域。
   [六帧对照图](../../.scratch/accept-dec06/grenade-reload-on-off.png)。
3. **`m_iGoalTube` 连续跳动。** 本录像里每次换管之间都隔着定态（`unequalRows` 与
   `pairChanges` 的比值说明这点），「上一段还没落定就换下一个目标」的路径只有自检覆盖。

---

## 8. 怎么复现

```bash
cd /d/TF2_Native_Worktrees/t117-merge
bash build-target.sh tf2_demo_native demo_open_probe      # 约 5 s（热）
bash grenade-barrel-check.sh                              # 74.7 s，期望 GRENADE-BARREL=PASS
bash grenade-barrel-check.sh --mutation                   # 209.2 s，期望 MUTATION-CAUGHT=PASS
./native/build-nmake/demo_open_probe.exe --grenade-barrel-selftest
./native/build-nmake/demo_open_probe.exe --scan --tube-census '<demo>'
```

单帧手捕（需要持有宿主锁）：

```bash
TF2_NATIVE_WINDOW_SIZE=1280x720 TF2_NATIVE_TRACE=t.log \
  ./native/build-nmake/tf2_demo_native.exe --tf-root 'D:/SteamLibrary/steamapps/common/Team Fortress 2/tf' \
  --audio-disabled --hidden-window --playback-speed 64 --viewmodel-barrel on \
  --capture-tick 10428 --capture-frame b.bmp '<demo>'
```

---

## 9. 仓库状态

| 项 | 值 |
|---|---|
| 工作树 | `D:/TF2_Native_Worktrees/t117-merge`，分支 `task/merge-all` |
| HEAD | `a34d8157` |
| 本轮新增 | `native/include/grenade_barrel.h`、`native/src/grenade_barrel.cpp`、`grenade-barrel-check.sh`、本文件 |
| 本轮修改 | `native/cmake/tf2-libraries.cmake`、`native/src/main.cpp`、`native/tools/demo_open_probe.cpp`（普查曲线 + 警告清理）、`docs/GATES-UNREGISTERED.md`（登记行）、`docs/reports/MASTER-TASKLIST-2026-12-05.md`（第 4/5 节状态） |
| 未提交 | 本轮改动全部为本地改动，未 commit、未 push |
