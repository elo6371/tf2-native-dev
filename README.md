# TF2 Demo Player Native

An experimental Windows-native Team Fortress 2 demo player and renderer built with C++17, Win32, and Direct3D 11.

**Status:** active development; not a release-ready product. For learning and research. Licensed under the GNU General Public License v3.0 (see [LICENSE](LICENSE) and [License](#license) below).

## Project status

The public branch `main` carries the current product tree: a snapshot of `work/integrate` with `evidence/` left on the development branch, because the raw captures are a gigabyte and nobody needs them to build. `p0-entity-protocol` is the 2026-11-13 handoff snapshot and stays as history; `work/integrate` is where development happens. The software is: the Win32/Direct3D 11 demo player with entity-protocol, world and material rendering, viewmodel and player animation, HUD and logs panel, audio playback and INI settings persistence (there is no settings screen in the product: `UiCommand::OpenSettings` exists at `native/src/native_ui.cpp:377` but no product code sends it; only `native/tools/native_ui_probe.cpp:340` does), including the T75 install lifecycle and the T80/T82/T83/T84 camera, PVS, brush-geometry and gate work recorded in CHANGELOG.md. Older T50-T54 reports remain in `evidence/` as historical records.

> **(At the time of this run the chain had 21 steps; merged HEAD runs 30 -- see Verification status below.)** **当前链条：21 步**（`bash verify-all.sh --quick`）。**`VERIFY=PASS` 已在 `98df09b` 上取得**：
> 21/21、退出码 0、48m56s（14:33:29 → 15:22:24），分支 `task/acceptance-recovery`，
> 基线 `origin/p0-entity-protocol@080f0fe`。**必须在已提交的干净树上、且单实例运行。**
> 分级：`verify-fast.sh`（自检探针，秒级）/ `verify-entity.sh` / `verify-render.sh`。
> 最后一次全绿见 `evidence/verify/`。**下面各段是历代记录，步数是当时的**，
> 不要按旧数字去数今天的链。

## 2026-10-10 验收恢复（T0）

分支 `task/acceptance-recovery`，基线 `origin/p0-entity-protocol@080f0fe`，
工作区 `D:\TF2_Native_Worktrees\acceptance-recovery`。

**结果：`VERIFY=PASS`，21/21，退出码 0，48m56s。** 提交：`49e89b3`（三处输入修复）→
`98df09b`（本次链的原始证据）。第 1 档 `verify-fast.sh` = `36/36`。锁行为已复核：
预置 `.scratch/verify-all.lock` 后 `verify-all.sh` 与 `mutate.sh` 都以 rc=2 拒绝，`rmdir` 可清。

**在全新 worktree 上第一次跑是 18/21。** 三处红都是「判据在读机器，不是读 git」，不是产品回归：

1. **第 7 步假红（行尾）**：`check-probe-output-additive.sh` 的 claim 2 把去了 CR 的当前输出与
   **没去 CR** 的 `evidence/probe-baseline/added-lines.txt` 直接 `diff`。本机 `core.autocrlf=true`
   来自**系统级 gitconfig**（Windows Git 默认）→ 任何全新检出该文件都是 CRLF → 18 行全变 →
   `added-lines=DRIFTED`。claim 1/3 恰好各自去掉了 CR，所以只有它红。修：两处冻结文件读取
   都 `tr -d '\r'`。
2. **第 9 步缺输入 + 行尾**：`evidence/corpus-calib/demos.txt`（当时 24 份名单；2026-11-30
   所有者裁决后 v0.1 收敛为 4 份）入库了，但 `reports/`
   被 `evidence/corpus*/reports/` 排除 → 全新检出 `pinned_reports=0`、48 条 FAIL。修：规则改为
   排除目录内容 + `!evidence/corpus-calib/reports/*.txt`（**父目录被排除后无法再包含文件，模式
   必须以 `/*` 结尾**），当时 24 份入库（v0.1 现为 4 份）。补齐后仍 24 条红 —— `demos.txt` 同样被检出成 CRLF，而
   **bash 的 `read` 不剥 CR**（`sed`/`awk` 在本环境按文本模式打开、看不见 CR）→ `name` 成了
   `73.dem\r`。修：循环里 `name=${name%$'\r'}`。
3. **第 8 步把「构建失败」记成「变异没移动读数」**：套件跑
   `bash build-target.sh … >/dev/null 2>&1` 后照常继续；构建失败 → 捕获为空 → 断言读不到值 →
   记 `MUTATION-GREEN`。链里读到的 `44/6/2/0/6` 就是 m5 的两条（那一刻
   `entity_message_fixture_probe.exe` 不存在，紧接 m4 刚跑过同一个 exe），编译错误被 `/dev/null`
   吞掉。修：`build-target.sh` 失败重试一次并保留 `.scratch/build-target.log.failed`；`mutate.sh`
   15 处调用走 `rebuild`（打印 `MUTATION-BUILD-FAIL` + 编译器原文，`|| continue` 跳过该用例）。
   **整套变异回到 `46/6/0/0/6`。**

三处都做了反向验证：第 7 步把冻结文件一个计数 +1 仍 `DRIFTED`/rc=1，扰动后逐字节恢复；
第 9 步 `CENSUS-NEGATIVE=PASS (pinned_reports=24)`（v0.1 收敛后为 4）；m5 单跑两条都 RED，
`build-target.sh` 传不存在的目标 rc=2、重试一次、日志点名目标。

**建议未做**：`.gitattributes` 能从检出端一次消除整类行尾陷阱，但它改变每个现有工作树的内容，
应单独一个改动。

- 运行规则：会重编译的脚本独占构建树；先 `verify-fast.sh`，实体/渲染改动跑对应二级门禁，
  只有合并、发版或核心协议修改才跑完整 21 步链。完整链运行期间不得编辑源码、脚本或 `evidence/`。
- 链跑满一次约 48--70 分钟。上一次「21 分钟被杀」的真因是**并发第二个 `verify-all.sh`/`mutate.sh`
  改写同一构建树**；隔离 worktree 后不再复现。

World geometry/material rendering and third-person player models/animation are still under development. A passing focused gate is not a claim that every map, material, class, or animation is visually correct.

See [docs/PROJECT-STATUS-2026-11-18.md](docs/PROJECT-STATUS-2026-11-18.md) for what the product does today and what is still open, [CHANGELOG.md](CHANGELOG.md) for the current hosted snapshot, [docs/KNOWN-ISSUES-AND-FIXES.md](docs/KNOWN-ISSUES-AND-FIXES.md) for verified failure modes and their status, and [docs/RELEASE-POLICY.md](docs/RELEASE-POLICY.md) for acceptance rules.

## 2026-10-14 T3：人工验收与真实输入（分支 `task/manual-followup`，尚未合并主线）

基线 `origin/p0-entity-protocol@3c92f7d`，工作区 `D:\TF2_Native_Worktrees\manual-followup`；只新增
`T3-MANUAL-FOLLOWUP-2026-10-14.md` 与 `evidence/manual-followup/`（58 文件），未改产品源码与门禁。
这一轮覆盖了 2026-10-13 覆盖块中列为未验证的「真实按键」与「窗口缩放」两项（不含物理键盘与人眼目检）。

- ViewModel 实体在 `autorecord_2026-07-02_13-26-46.dem`（pl_odyssey POV）：ViewModel 实体 1077、
  武器实体 1008 `CTFSniperRifle` → `c_pro_rifle.mdl`；matcha/bagel/SourceTV 三个候选录制无实体。
- 开关矩阵 11 用例全部钉在 tick 2000：ViewModel 关→开 3.0638%、武器本体开→关 42209 字节
  （1.6345%，与 T2 的 POV 读数一致）、FOV 40→120 18.4117%；三个零差异对照。**`--capture-tick`
  落点会漂移（2000/2001/2002/2007），必须重试钉住**——第一遍矩阵因落点漂移误读 22%。
  武器切换未观察到（11044 次同一把）；ViewModel 动画全部 `status=missing`、停在 bind pose（未确认）。
- 真实键盘：SPACE 单击→第三人称、双击→free-look、P→暂停/恢复；三重证据 = 修正读法后的 HUD
  （暂停 `tick=` 冻结 2.0 s、恢复后 262→436）+ 产品计数 + trace 唯一停滞段。
  **仪器缺陷**：`win32gui.GetWindowText` 跨进程截断 511 字符，HUD 须按 `GetWindowTextLengthW`
  长度读、字段锚定 `HUD[tick=`；`freezeFrames` 是 free-look 计数不是暂停计数。
- 缩放/DPI 实测（帧头==客户区）；画面观察：ViewModel/本体可见可开关、天空纯色、水面未入画；
  声音：真实设备 601 播放 vs null sink 0，两组分开记录。未确认项清单见报告 §10。
- 验收：`bash verify-fast.sh` = `VERIFY-FAST=PASS (assertions_ok=43)`、
  `bash camera-ui-check.sh` = `CAMERA-UI=PASS`，rc=0。

## Repository layout

| Path | What lives there |
|---|---|
| `native/` | The product: C++17 sources, headers, HLSL, probes (`native/tools/`) and CMake files. |
| `native/build-nmake/` | Build output; not tracked. |
| `*.sh`, `*.py` at the repository root | The gate suite — one script per gate plus the shared build and measurement helpers. They stay at the root because they resolve fixtures and the product binary relative to it. |
| `docs/` | Live status, plans and design records. Start at [docs/README.md](docs/README.md). |
| `docs/reports/` | The dated T-round reports that used to sit in the root, newest last ([index](docs/reports/README.md)). |
| `analysis/` | Reference captures and image comparisons used as evidence. |
| `testdata/` | Small fixtures the gates read. |
| `evidence/` | Raw gate output, captures and traces, kept as the historical record. Large by design and not needed to build or run the product. |
| `tools/` | Standalone helpers that are not gates. |

## Verification status

- The last full `verify-all.sh --quick` chain completed on 2026-11-02 on HEAD `59d94a7`: 30 steps, 29 of them PASS. Step 27 went red before it measured anything — step 8's mutation suite restores the sources it patches, which moves their mtimes, so the gate's stale-binary guard refused the probe step 1 had built for being "older" than that tree's own sources (`git status` was clean and the source hashes matched the frozen set). `verify-all.sh` now rebuilds that probe at step 27, the way step 25 already rebuilds `model_pose_probe`; step 27 was then re-run alone on the same product sources and read `SPECTATE-CHECK=PASS`, 95 assertions, 0 FAIL. The chain was not run twice — `evidence/t66-sourcetv/CHAIN-RUN-20261102.md` states what ran, what was red, and what the single-step re-run did and did not repeat. `CHANGELOG.md` records the run and the gate work behind it.
- Two things that were NOT VERIFIED on the 2026-11-01 tree are now measured: `outline-check.sh` reads 121 PASS / 0 FAIL with 14 caught mutations (the camera fixture, the published-region test and the scalar depth view are in `evidence/t52-a3/`), and `spectate-check.sh` reads 95 PASS / 0 FAIL with 8 caught mutations (`evidence/t66-sourcetv/T66-CLOSEOUT.md`). Those two reports still carry their own remaining limits, and a green focused gate is not a claim about every map, material, class or animation.
- Focused reports live in `evidence/`; each report keeps its own PASS, NOT VERIFIED, and UNSUPPORTED boundaries.
- The hosted tree is a development snapshot: a passing focused gate is not a claim that every map, material, class, or animation is visually correct.

## Build

Requirements: Windows 10 or 11, Visual Studio 2022 with the C++ workload and Windows SDK, and CMake 3.24 or newer.

From Git Bash (CMake, NMake, and MSVC on PATH):

```bash
bash build-cmake.sh                    # configure + clean Release build -> native/build-nmake/
bash build-target.sh tf2_demo_native   # incremental rebuild of one target
```

`build-cmake.sh` explains why the Visual Studio generator cannot run on every host. Where the generator does work, the preset remains available:

```powershell
cmake --preset windows-release -S native
cmake --build native/build --config Release
```

The application uses resources from a local Team Fortress 2 installation. Game assets are not included. To select a nonstandard `tf` directory, open a recorded demo, and see the remaining flags:

```powershell
native/build-nmake/tf2_demo_native.exe --tf-root "X:\SteamLibrary\steamapps\common\Team Fortress 2\tf" --demo "X:\SteamLibrary\steamapps\common\Team Fortress 2\tf\demos\sample.dem"
```

`--demo` opens a recorded demo instead of the normal startup path. There is **no `--help`**: the argument loop (`native/src/main.cpp:2523-3034`) has no help table, so flags the player does not recognise are counted in the trace (`args: unrecognized=N ...`) and otherwise ignored; `--strict-args` refuses them instead, naming them on stderr and exiting 2 before a window appears — see [native/docs/cli-arguments.md](native/docs/cli-arguments.md). The only meta flags that exist are `--version` and `--install-status`, handled before the window is created (`native/src/main_lifecycle.cpp:23` and `:26`).

One limitation worth knowing before scripting a run: `--audio-device` is validated against the device count (`native/src/main.cpp:3003-3009`), and a malformed or out-of-range value exits with status 13 while the reason goes only to `OutputDebugStringW` (`native/src/main.cpp:3051-3054`). Nothing is printed on stdout and no dialog appears, so a headless script sees a bare exit 13.

The installer lifecycle answers without starting the product: `--install`, `--uninstall`, `--install-status` and `--version`. `--install-dry-run` -- alone or beside `--install` -- is the same install stopped after the plan it prints as `install=DRYRUN`; given beside any other mode it is refused with exit 2 rather than answering one of the two questions. The install manifest records its install directory as UTF-8, and a manifest written before 2026-11-07 in the machine's ANSI code page is still read, and reported, as `manifest: legacy-acp installDirectory`.

## Verification

Focused checks live beside the repository root as `*-check.sh` scripts and build into `native/build-nmake/`. The native PowerShell gates default to `native/build/Release`, so pass `-InstallDir native/build-nmake` explicitly. Build and verification runs share machine resources and should be serialized. `bash verify-all.sh --quick` runs the shortened oracle sample; `bash verify-all.sh` runs the full chain on a frozen tree; see [docs/RELEASE-POLICY.md](docs/RELEASE-POLICY.md) before running it.

## Repository layout

- `native/` — Windows application, renderer, parsers, and probes.
- `build-cmake.sh`, `build-target.sh` — build entry points; output lands in `native/build-nmake/`.
- `verify-all.sh` and root `*-check.sh` scripts — the acceptance chain and focused gates.
- `evidence/` — selected captures and reports supporting specific findings.
- `docs/` — release policy, known issues, gate traps, and the playbook.
- Root `T*-*.md` files are historical task reports, not current user documentation; start with this README, CHANGELOG.md and `docs/`.

## License

Copyright (C) 2026 elo6371 and contributors.

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 3 of the License (GPL-3.0-only). It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See [LICENSE](LICENSE) for the full text.

Third-party components and what this repository does **not** contain are listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). In short: no Team Fortress 2 game files are shipped (the player needs `--tf-root` pointing at your own install), no Valve source code is included, and this project is not affiliated with or endorsed by Valve Corporation.

## 中文说明

这是一个使用 C++17、Win32 和 Direct3D 11 开发的 Windows 原生 TF2 Demo 播放与渲染实验项目，**仅供学习研究**。公开默认分支为 `main`（`work/integrate` 的快照），开发在 `work/integrate` 上进行。构建入口为 `bash build-cmake.sh`（输出 `native/build-nmake/`），验收入口为 `bash verify-all.sh`。地图几何/材质和第三人称人物模型/动作的验收边界见 `docs/` 与 `evidence/` 各报告。

**许可证**：GPL-3.0（仅第 3 版），全文见 [LICENSE](LICENSE)。本仓不包含任何 TF2 游戏资产（运行时用 `--tf-root` 指向你自己的安装）、不包含任何 Valve 源码（包括 2020 年泄露版），与 Valve 无关联。第三方组件见 [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)；外部参考代码的使用边界见 `docs/REFERENCE-REPOS-2026-11-21.md` §0.1。
