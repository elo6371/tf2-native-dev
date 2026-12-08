# FFI 接入 vbsp/vmdl/vtf/tf-asset-loader：评估结论与裁决（所有者 2026-12-01 16:16）

## 背景
所有者提出能否将 Demo Analyser（[DA]）使用的四个 Rust crate（`vbsp`、`vmdl`、`vtf`、`tf-asset-loader`）通过 FFI 接入本项目，替代现有 C++ 原生实现。

## 评估结论
1. **许可证**：`vbsp`/`vmdl`/`vtf` 确认 MIT 许可，无法律障碍；`tf-asset-loader` 同作者生态，未能直接核实许可证字段，标 UNVERIFIED。
2. **现状**：项目已有对应功能的原生 C++ 实现并已过门禁——`bsp_map.cpp`（BSP解析）、`model_loader.cpp`（模型加载）、`vtf_texture.cpp`（贴图）、`asset_root.cpp`/`asset_lookup.cpp`（资源定位），均在 `tf2_core` 静态库中（`native/cmake/tf2-libraries.cmake`）。
3. **FFI方案的真实工程量**（不是简单"调用现成库"）：
   - 四个 crate 返回的是 `Vec`/`String`/嵌套 enum，过不了语言边界，需要新写一层 Rust 包装 crate 摊平成 C ABI，这层代码本身是全新代码，需要走项目审查流程；
   - 需要把 `cargo build` 接入现有单锁驱动的 CMake/NMAKE 构建（`CMakeLists.txt` 明确声明"this repository has exactly one build chain (MSVC, Win32, D3D11)"），且需处理 Rust panic 跨越 FFI 边界会打穿 C++ `/EHsc` 异常模型的问题；
   - 最大成本：现有几十个像素门禁/逐字节pin/变异测试都是钉在现有C++实现的输出上的，换引擎意味着这些门禁要按"三件套"流程（OFF态pin SAME、ON态触发PASS、变异测试必红）全部重新来一遍，量级是整个 world+model+material 链路，不是单个子系统；
   - 外部库内部算法无法再逐行对照 `[S]` 审查，与项目"先查源码再写代码、逐行可对照"的审计方法论冲突。
4. **时间判断**（工程判断，非可引用事实）：FFI方案不会让现有 v0.1 时间线（2026-12-23~12-28）提前，而是在其之外另开一条独立工程线，保守估计跟当前剩余路线同量级或更长，且含大量此前未遇到过的新风险面（panic边界、依赖树体积、重新钉门禁的不确定性）。

## 裁决
**所有者确认不采用FFI方案，继续专注现有v0.1收尾路线。** 本议题关闭，不再占用排期。

## 执行方式
无新增动作；继续原定依赖驱动的就绪队列执行（DB-1/DB-4推v0.2维持红/BLOCKED、Step 29 world半场修复、G0-1..G0-4拆分、CA-02c算法统一、CA-03接入收尾、D-32/D-22收口、verify-all/verify-release全链验证），均已在之前的裁决文件中记录，不重复展开。

## 局限
本文件由 PM 助手写入，未提交到 git，需 F 在下一个窗口纳入版本控制（非紧急——本议题不涉及代码改动，仅为裁决存档）。
