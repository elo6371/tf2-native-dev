# quiet-capture --device 与 map-geometry-lighting：记入 v0.2，不阻塞当前节奏（所有者 2026-12-02 01:41）

## 背景
12-02 凌晨现状汇报列出的红项里，两处属于"门禁脚本假设与当前环境不匹配"，不是产品缺陷：

1. **`quiet-capture-check.sh --device`**：门禁把"无音频设备"这个环境假设写死在 live 计数逻辑里，而本机实际有音频设备，导致该分支报红。捕获功能本身没有问题。
2. **`map-geometry-lighting-check.sh`**：不在三条验证链（`verify-fast`/`verify-all`/`verify-release`）内（见 `docs/GATES-UNREGISTERED.md`），复核确认是用旧二进制跑出来的，且其中大部分红是11月以来真实发生的画面漂移与仪器本身的问题，不是本轮改动引入的新回归。

## 裁决
**两项都记入 v0.2 待办，本轮（G0-3/G0-4 收尾 + verify-release）不处理，不阻塞当前节奏。**

## 理由
- 两者都有清楚的非产品性归因，继续红不代表功能退化。
- `quiet-capture --device` 的环境假设问题值得关注但不紧急——第二台 Windows 机器（12-05前就位）环境配置不同，到时候能提供新的信息判断这是不是普遍问题还是本机特例，现在处理为时过早。
- `map-geometry-lighting` 本身不在验证链内，修复它不影响 verify-release 的 14/14 判定。

## 范围边界
- 本轮 G0-3/G0-4 和 verify-release 的推进不因这两项而停。
- 两项移入 `docs/reports/MASTER-TASKLIST.md` §6（v0.2范围与永久不做清单）的待办列表，与 D-26/D-28/D-29/T96/A8/A11/A12 等已有 v0.2 项并列登记。
- 不改变 DB-1/DB-4 已经裁决的 v0.2 归属（本裁决只新增这两项门禁脚本问题，不影响已有裁决）。

## 局限
本文件由 PM 助手写入，未提交到 git，需 F 在下一个窗口纳入版本控制，并同步把这两项追加进 `MASTER-TASKLIST.md` §6 的 v0.2 列表。
