# 问题清单与解决方案（TF2 Native / D-95 / D84 / N18）

日期：2026-11-29　作者：lead　基线：`task/merge-all` @ `c3b21299`
仓库：https://github.com/elo6371/tf2-native-dev（PUBLIC）

这份文档回答两个问题：**遇到了什么问题**、**打算怎么解决**。按阻塞程度排序，每条都给出证据、已排除的路径和下一步动作。

---

## 问题 1（最大阻塞）：逐帧 1-LSB 抖动 —— 根因未定位

### 现象
- 同一 exe、同一 argv、同一 tick，连跑 10 次，帧哈希落在两个值上：标准 preset 的 A=`11b7151890bf399a`、B=`660d36d2a3efc08e`。
- 差异极小：A/B 逐字节只差 **1 个字节**——top-down 坐标 `(557,486)`、G 通道 `100↔99`（bottom-up 记为 `(557,194)`）。
- **逐帧而非逐进程**：同一进程内 `--capture-sequence` 连抓 8 个 tick，哈希序列如 A,A,A,B,B,A,A,A，眼位、相机角度、帧号全部逐字相同。
- 与相机解耦：用 `--debug-camera` 把眼位钉死后仍抖；与水面、灯光、blend、projectile、几何、MSAA、temporal 全部解耦。

### 已经干净实验否证的三条假设

| # | 假设 | 实验 | 结果 |
|---|------|------|------|
| H1 | 退化三角形 helper-lane → 显式 `ddx/ddy(uv)` → `SampleGrad` → 1 ULP | 独立 worktree t121，6 处 `SampleGrad` 全改普通 `Sample`，8 次 pin-eye | **7A+1B，同一像素同一通道**，完全没变 ⇒ 否证 |
| H2 | 各向异性滤波（aniso）单字段 | t120 单字段变体 `native_renderer_settings.cpp:33` 8→1，8+8 | aniso=1 **4C+4D 仍抖**，只是像素组合换了 ⇒ 否证 |
| H3 | dynamicLighting 单字段（子代理二分结论） | 同一 exe，`--world-dynamic-light off` 8+8 | off **4×`72ffc621`+4×`87216fe2` 仍抖**，像素变成 2 个新位点 `(1132,62,R)` / `(593,149,B)` ⇒ 否证 |

结论：抖动是**普遍末段现象**，不是任何一个 shading field 的确定函数——关掉一个字段只改变抖像素的位置和数量，不消除抖动本身。之前「view14 乘积视图稳定 ⇒ 差异在 albedo×lighting」的证据也已撤回：view14=1.62 被 `:394` 的 N06 probe 阈值抢先截走，根本没走到乘积返回。

### 剩余假设（都未证明）
- 普通 `Sample()` 仍走**隐式导数**做 mip/aniso 选择，同样受退化 quad 影响（H1 只排除了显式导数）。
- `Ng` / `n` 由插值法线 + `rsqrt` 算出，退化插值可差 1 ULP。
- D3D11 状态 / 深度平局（depth tie）：水面 pass 用 `DepthBias=-256/SlopeScaled=-2.0`（`native_renderer.cpp:825-836`），深度测试 `LESS_EQUAL`（`:753`），world blended pass `DepthWriteMask=ZERO`（`:766-770`）。per-range 深度读回用精确 float 相等、无 epsilon（`native_renderer_capture.cpp:240-300`）。已确认无 shadow-map；但「同一像素是否真有深度平局」**未验证**。
- GPU 帧时序 / readback 竞争：抓帧发生在 frame tail，可能与 GPU 写入竞争。

### 打算怎么解决（按代价从低到高）
1. **深度平局判定**：在抖动像素 `(557,486)` 处，对 A/B 两帧读回 D24S8 的**原始 uint**（不是 `native_renderer_capture.cpp` 里除以 16777215 的 float），看是否完全相等。相等 ⇒ 是 shading tie（浮点舍入），不等 ⇒ 是深度竞争。这是最便宜的判据。
2. **三角形归因**：用 `--world-face-trace x,y` 在抖像素处逐帧反查命中的三角形索引，看 A/B 是否命中不同面。若不同 ⇒ 深度平局 + draw order 敏感。注意 trace 的 y 是 top-down 帧行（需加引号）。
3. **draw order 固定化实验**：若 2 命中，尝试冻结 world batch 的绘制顺序（当前 `native_renderer_world.cpp:1274-1339` 按 atlas 分 opaque/blended，无逐三角排序），看是否收敛。
4. **隐式导数隔离**：若 1 指向 shading tie，做一个把相关采样强制提升到显式 LOD（如 `SampleLevel(sampler, uv, 0)`）的二进制变体，验证是否消除——这比 H1 的「去 SampleGrad」更深一层。
5. **精度/状态审计**：逐帧 dump rasterizer/depth-stencil/blend state，确认 water pass 结束后 `DepthBias` 正确恢复为 0。

### 需要谁决定
- 是否继续深挖（我建议按上面 1→2→3 顺序做，前两步都是只读探针、不改产品代码）。
- 若最终定位为硬件浮点非确定性且无法在 GPU 侧消除，是否接受「1-LSB 残留」作为已知限制并调整验收口径（不能叫「容错」，owner 裁决明禁）。

---

## 问题 2：D-95 自洽验收 FAIL（根因即问题 1）

- 方向 A 三判据（用户 2026-11-29 拍板，已写入裁决文件）：①修复 exe 同 tick 10/10 自洽逐字节；②PVS 眼与相机眼一致；③D84-6 phase1 通过。
- 判据②**已通过**：修复 exe 上 631 帧探针 → 525 配对、worst 0.0、over1.0=0、source=follow 525/525。
- 判据①**仍然 FAIL**：F 启动的 10 次窗口在前 2 次就出现两种帧哈希（`2783d8f9` / `832ba8f3`），因为 1-LSB 未修。
- 判据③未开始。
- 解决方案：完全依赖问题 1 的定位结果。1-LSB 一旦消除，用现成夹具 `p4-d95-accept2-check.py` 重跑即可（它已干跑验证过能抓回归）。

---

## 问题 3（已解决）：owner 原裁决判据自相矛盾

- 裁决原文 `:15` 要求「旧 exe 与修复 exe 同 tick 各连跑 10 次逐字节全部相同」，但旧 exe 自身就非确定性（钉死相机仍 9A+1B），该判据在旧 exe 不改的前提下**不可能成立**。
- 解决：向用户呈现 A/B/C 三选项，用户选 **A**——修根因 + 重生 golden + 验收改为「修复 exe 自洽 + 眼一致 + phase1」，去掉 old==new。裁决文件已改（rev `2a809e8e…`）。
- 状态：已关闭。

---

## 问题 4（已解决）：PVS 眼两轮错误

- 第一轮：`applyCameraPovEye` 的 `(0,300]` offset 门排在 dead/observing 判定之前，camera row 全是 `viewOffsetZ=0 / lifeState=2(dead) / observerMode=7(ROAMING)`，全被拒（计数器 `povRowOffsetOutOfRange=N, povApplied=0`），回退到混 tick 的 snapshot 眼 ⇒ 455k 像素 split。修法：把 dead/ROAMING 判定移到 offset 门之前，offset=0 时权威「不抬升」。
- 第二轮：PVS 块误选 `g_scenePovEye.eye`，该字段在 dead/ROAMING 下是 `(0,0,0)`，却被 `hasOrigin+isfinite` 门接受 ⇒ 眼变成世界原点。修法：加 `g_cameraDemoViewUsable` 门，并改用 tick 纯的 `resolveRelayPose` 取真实 follow 眼。
- 第三处：`g_spectateDirector.update()` 原本晚于 PVS 块，导致每个新 tick 的第一帧用上一帧 target（6 对超差，最大 1576.1）。修法：把 update + follow/pickManual 块上移到 PVS 之前。
- 状态：三处全部落地，眼一致 525/525 0 超差；代码已推 `task/d95-fix-wip` @ `dacb0d81`。

---

## 问题 5（阻塞中）：golden pin 重生的 blast radius

- 若问题 1 最终靠改 shader/采样器解决，全部 golden pin 必须重生成。
- 605c78ea…（OFF 26866）被约 40 处引用：7 个证明脚本（`run-d85-proof.sh:72`、`run-26866-proof.sh:20`、`run-d84-3-glue-proof.sh:51`、`run-g01a-cut2-proof.sh:75`、`repin-two-families.sh:48`、`post-matrix-window.sh:48`、`run-tier-ab.sh:77`）加大量台账。另有 64161 族 ea5ac37e…。
- 解决方案：用 `repin-two-families.sh --expect-change` 双族重 pin（alpha=ea5ac37e/64161，beta=605c78ea/26866），同步改全部消费脚本与台账。
- **当前冻结**：用户拍板在 1-LSB 修复确认前不动 golden，避免白做。这是正确的——现在重 pin 会固化抖动帧。

---

## 问题 6（已完成）：GitHub 同步与分享

- 45 个未推送 commit 在 `task/merge-all`，本地 ahead 45 / behind 0，已 fast-forward 推送。
- dev 仓库原为 private，用户要求「改成公开的，我要给别人看」→ `gh repo edit --visibility public`，已验证 visibility=PUBLIC。
- 两份验证过的报告已提交 `c3b21299` 推送；D-95 修复走独立 WIP 分支 `dacb0d81`（commit message 注明验收状态）。
- 注意：public 仓库 `tf2-demo-player-native` 的 pushurl 是 `DISABLED-public-push-until-rebuild`，`tf2-native-hard-problems` 只有 README，都不是本次落点。
- 状态：已关闭。

---

## 问题 7（部分解决）：N18 设计稿与当前代码不符

- v1 三处硬伤：①行号全来自旧快照 `d9eb85d8`（例如它指认的 `main.cpp:15726-15732` 实际是玩家模型断言，真正 pose-grid 输入在 `main.cpp:16572-16583`）；②声称逐行核对 2025 版 source-sdk-2013，但本地权威树是 2020-04-23 快照，`viewrender.cpp`/`tf_viewmodel.cpp` 关键符号 0 命中；③G5 表格行物理截断。
- 用户回填 v2（156 行）：锚点改到 `dc20a862`、G5 表格补全、§0/§7 区分官方 2025 与本地 2020 快照、四项契约齐（OFF-inert 双阶段 golden、双层速度源、parity 前置探针、env/CLI 优先级矩阵）。已逐行复核并写进评审报告。
- 剩余风险：v2 声称「2025 官方源码已逐行核实」这部分**不是我核的**。M2 落刀前必须实际拉取 2025 版复核 `DepthRange` / `fovViewmodel`。
- 排期约束：设计稿自己写「严格后置于 D-95 收口」，而 D-95 现在没收口 ⇒ N18 现在不能落刀。
- 解决方案：先解决 D-95 问题 1+2，再按 G1→G5 顺序落刀，落刀前补 2025 源码核实。

---

## 问题 8（已沉淀为流程）：构建与工具的几个坑

- **stale-object relink**：`cmake --build` 返回 0 但 exe 不含新代码（源文件 mtime 早于 .obj）。解决：`touch native/src/main.cpp` 后重建；并用字节搜索 patch literal 进 exe 验证，exit 0 不是证据。
- **锁竞争与孤儿锁**：verify-all.lock 被 kill 的进程留下（owner pid 已死但锁文件在）。解决：`kill -0` 确认 pid 死亡后 `rm -rf` 清锁，再重跑。
- **probe 参数陷阱**：`demo_open_probe --camera-row` 必须同时带 `--camera-track`，否则 `camera_tick_samples=0` 全 miss——「没数据」不等于「无此行」。
- **face-trace 坐标系**：y 是 top-down 帧行；BMP 逐像素脚本记录坐标时必须标明 top-down/bottom-up，否则同一个像素会有两套坐标。
- **路径风格**：本地 Python 是 `Python310/python.exe`（`python3` 是 stub）；ops 工具对 Windows 绝对路径要写正斜杠 + glob 数组。
- 这些都已写进流程文档，不再逐条踩。

---

## 全局依赖顺序（建议）

```
问题1（定位 1-LSB 根因）
  ├─→ 问题2（自洽验收 10/10）
  │     └─→ 提交 main.cpp 正式 commit（替换 WIP）
  ├─→ 问题5（重生 golden pin，~40 处引用）
  │     └─→ D84-6 phase1 40/40 → D84-7 关闭 → v0.1 交付
  └─→ 问题7（N18 G1→G5 落刀，必须最后）
```

## 现在需要用户拍板的事

1. 问题 1 是否按「深度原始 uint 读回 → 三角形归因 → draw order 固定化」顺序继续深挖？（我建议继续，前两步是只读探针。）
2. 如果最终无法在 GPU 侧消除 1-LSB，是否接受它作为已知残留、并重新定义验收口径？
3. 问题 5 的 golden 重 pin 由谁执行、在哪条分支？（当前冻结。）
