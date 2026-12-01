# D-21 Step 28：present() 测量 bug 确认与修复批准（所有者 2026-12-01 13:35）

## 背景
见 `docs/reports/D-21-STEP28-REOPEN-RULING-2026-12-01.md`（Step A 只读诊断批准）。Step A 首轮分类已查清 341 个 unexplained 像素里 664 个三角形（318 面）落在合法的 skipped-brush（`func_door` 等），nodraw=hint-skip=0；剩余归因（prop_static / true_bsp_void）需要两张 id 图。

## 新发现（经理 2026-12-01 13:30 提交，PM 助手代码核对通过）
对 341 个坐标做进一步定点排查，发现根因不是几何缺失，而是 `world-geometry-hole-account.py` 自身的测量 bug：

1. `present()`（`world-geometry-hole-account.py:292-293`）只做单一模式色的精确匹配（`match_mask`），没有容差，也不认第二种合法颜色。
2. `--world-flat` 诊断视图的像素着色器对所有几何体输出同一个硬编码常量 `float4(0.35, 0.62, 0.38, 1.0)`（`native_renderer_shaders.cpp:471`），换算成 8-bit 正是报告里的"全局模式色 (89,158,97)"。
3. 某些 range 会额外走一次叠加混合（`materialFlags & 64u` 命中时选用 `mapAdditiveBlendState_`，`SrcBlend=SRC_ALPHA/DestBlend=ONE`，`native_renderer_frame.cpp:2156-2160`，混合状态定义见 `native_renderer.cpp:831-835`）。在 flat 诊断模式下，底层世界通道和叠加通道都只会吐出同一个硬编码常量，alpha=1 时叠加公式等于 `dst+src`，于是这些像素被画成 `2×(89,158,97)`，G 通道在 255 处截断，对应报告里的 `(178,255,194)`。
4. 对同一批坐标跑 `--world-hole-trace`（CPU 侍点射线，`main.cpp:13903-14124`）得到 25/25 命中已绘制世界面（BRICK/WALL028、METAL/IBEAM001B、SOHO/STREETFLOOR002/003），`disp=0`，相机/flags/tick 与矩阵一致——证明这些像素确实被世界通道绘制过，不是空洞。
5. 截图（`D-21-step28-redzoom-2026-12-01.png`）核对：红块坐标落在棕色立柱/支撑件与白色地面的接缝处，与"叠加装饰面和主世界面在同一屏幕位置重叠绘制导致误判"的机制吻合。

**PM 助手已独立核对以上四处代码引用，确认属实**（不是仅采信经理叙述）。

## 所有者裁决：同意
**true_bsp_void = 0 对这批坐标成立；341 个 unexplained 像素是测量 bug，不是几何缺失。** 批准修复 `world-geometry-hole-account.py` 的 `present()`：
- 方案（二选一，由实现者按现有代码结构决定）：
  (a) 让 `present()` 接受已知的 flat 叠加亮档颜色（即模式色及其整数倍，G/B 通道可能截断于 255）作为"已绘制"的证据；或
  (b) 让 `--world-flat` 视图输出一个唯一哨兵色，不受叠加混合影响（例如绕过叠加通道、或在 flat 模式下禁用该材质标志位的叠加路径），从根上消除歧义。
- 重算该 tick，预期 `unexplained=0`。

## 范围边界（不要超出）
- **只修测量脚本/诊断视图的歧义**，不改任何产品几何、不改任何产品渲染路径的默认行为。
- **不改写 Step 28 的跨地图判定契约**（`saturated`/接缝 ID 等）——这件事在本次发现之前没有必要性，根因不在契约上。
- Step A 的其余工作（prop_static / true_bsp_void 两张 id 图归因）继续，不受这次测量修复影响——修复后预期 true_bsp_void 分量归零，但仍需要跑一遍确认，不能假设。
- `world-sky-gate` 17/17 PASS 的既有结论不受影响。

## 验收标准
- 重算后 cp_sultry 该 tick `unexplained=0`（或给出仍未归零部分的新证据，不能静默吞掉差异）。
- 修复后的 `present()`/flat 视图在其他已知 tick 上跑一遍回归，确认没有引入新的误判（不能只验证这一个 tick）。
- 若方案 (b)（唯一哨兵色），需确认不影响其他依赖 `--world-flat` 的现有门禁（例如若干 `*-check.sh` 如果复用了这个诊断视图的颜色假设）。

## 执行方式
不设固定时间点，前置条件满足即开工；完成后把重算结果和回归证据贴回来确认关闭。

## 局限
本文件由 PM 助手写入，未提交到 git，需 F 在下一个窗口纳入版本控制，并同步更新 `docs/reports/MASTER-TASKLIST.md` 里 Step 28 相关记录。
