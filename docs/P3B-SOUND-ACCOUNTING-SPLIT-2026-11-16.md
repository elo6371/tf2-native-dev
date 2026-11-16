# P3b 声音账务拆分（task B），2026-11-16

Status: **实现 + 读数**。改的是**计数语义**（设计性丢弃 vs 解码失败），不是 4096 上限、不是解码行为。
主树产品 exe 全程未重建未替换：`75dae10e60740cd2c3e780ef68c72eb100e6f4221f8c234227a907a99d0607ab`
（3,044,864 B，mtime 2026-11-16 14:14:35）。
> **产品读数状态（2026-11-16 17:06）：已在合并树构建上执行并通过。** Phase A（产品 TITLE，`sounddecodefail`
> 0/2/2/2）与 Phase B（I1–I4、4096 上限仍在）全 PASS，原始读数见 §9.7。主树门禁 exe `a14ea967…` 未被重建、
> 未被替换；§9 是同一合并源码在 worktree 构建的二进制（产品 exe `eda6889b…`，见 §9.7）。

## 结论

`sound_failures` 以前是「设计性丢弃 + 真解码中断」的和：pl_upward_f12 上 `20923 = 20921 + 2`。
现在丢弃按原因单独计（`sound_dropped_*`），`sound_failures` 只计 payload 已捕获却中断的消息。
四个 demo 上解码相关读数（`sound_decoded` / `sound_matches` / `sound_misses`）改前改后完全相同，
变的是账，不是解码结果。

## 1. 改动

| 位置（task B 之后） | 内容 |
|---|---|
| `native/include/demo_header.h:823` | `enum class SoundDropReason { PayloadTooLarge, MessageCap }` |
| `native/include/demo_header.h:827-829` | `rawSoundMessagesDropped` 保留为总数，新增 `...PayloadTooLarge` / `...MessageCap` |
| `native/src/demo_header_sound.cpp:28` | `recordDroppedSoundMessage()`：唯一记录丢弃的地方，总数与原因一起递增 |
| `native/src/demo_header_sound.cpp:71` | capture 分支加 `bool captured`；丢弃走 `recordDroppedSoundMessage()` 后 skip，不再进解码循环 |
| `native/src/demo_header_sound.cpp:100` | 解码循环加 `captured &&` 守卫：丢弃消息整条跳过，记 0 failure |
| `native/tools/demo_open_probe.cpp:855-856` | 扫描行新增 `sound_dropped_payload_too_large=` / `sound_dropped_message_cap=` |

上限条件与常数原样保留：`payloadBits < 64u * 1024u && summary.rawSoundMessages.size() < 4096u`。

**为什么行为不变**：被丢弃的消息 payload 为空，旧代码进入解码循环后第一次 bit 读必失败 → `break`，
一条事件也不产出。现在只是显式跳过同一条消息。所以 `sound_decoded`、`sound_matches`、`sound_misses`
在四个 demo 上改前改后逐项相同（见 §2）。

## 2. 读数（改前 / 改后，同一 worktree、同一构建树、同一 demo）

probe 改前 sha256 `2c398e6868f294640eafb1b6247c0e3b008150e5b3ab4aea99575849c63688cb`（15:24 构建），
改后 `314ab6b201d6dfb0a5dde61c6f931795e3c87eb7bbefd53d08f50b9e01e0eabe`（15:32 构建；之后仅注释
再改，重建 sha 不变）。命令：`demo_open_probe.exe --scan <demo>`。

| demo | messages | dropped 前 | failures 前 | dropped 后 | payload_too_large | message_cap | failures 后 | decoded（前后同） |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| koth_bagel_rc13 | 15114 | 11018 | 11018 | 11018 | 0 | 11018 | 0 | 5234 |
| pl_upward_f12 | 25017 | 20921 | 20923 | 20921 | 0 | 20921 | 2 | 5528 |
| cp_snakewater_final1 | 12402 | 8306 | 8308 | 8306 | 0 | 8306 | 2 | 5292 |
| koth_bagel_rc11 | 22382 | 18286 | 18288 | 18286 | 0 | 18286 | 2 | 5244 |

改前 failures 恰好等于 dropped + {0, 2, 2, 2}（11018+0 / 20921+2 / 8306+2 / 18286+2），与「每条丢弃
在空 payload 上制造 1 次假失败」的机理逐条对上；改后该差值消失。

四条恒等式（脚本逐条打印）：
- I1 `dropped == payload_too_large + message_cap`；
- I2 `messages - dropped == 4096`（丢弃存在时恰好饱和，四个 demo 全满足）；
- I3 `failures <= 4096`（真失败只能来自已捕获消息，每条最多 1 次）；
- I4 有丢弃时 `failures < dropped`（旧混计会让它 >=，这是回归守卫）。

## 3. 4096 上限没动；64 KiB 分支当前不可达

- 上限条件与常数未改。
- `sound_dropped_payload_too_large` 在四个 demo 上恒 0。这不是「没测到」，而是**结构上不可能**：
  `payloadBits` 在可靠路径按 8 bit 读、非可靠路径按 16 bit 读（`readSounds` 开头），最大值 65535
  < 65536 = 64 KiB。要让这一类计数上涨必须改线格式（字段加宽），换输入 demo 做不到。
- 能上涨的只有 `message_cap`：它等于「第 4097 条起被丢弃的消息数」，四个 demo 分别 11018 / 20921 /
  8306 / 18286。
- 所以「让丢弃/失败两类分别涨的输入」这一问分两半：MessageCap 类有真实输入（上表）；PayloadTooLarge
  类在当前线格式下**不存在可构造输入**。代码保留该分支，作为字段加宽后的守卫，并在注释里写明不可达。

## 4. 产品是否真走这条受限 payload 路径：是，读数对得上

代码链（未改动文件，行号稳定）：
- `native/src/main.cpp:4439` `parseDemoHeaderFile(commandDemo, demoHeader)`；`:4442`
  `scanKnownDemoMessages(commandDemo, demoIndex, demoNetworkSummary)`；
- `native/src/demo_header.cpp:180` 消息 type 17 → `readSounds(bits, summary, entryTick)`，
  受限 payload 逻辑就在这条路径里；
- `native/src/main.cpp:7168` `buildSoundTimeline(demoNetworkSummary.decodedSoundEvents, ...)`，
  产品实际消费解码事件；
- `native/src/main.cpp:7309-7312` 产品 TITLE 行打印 `sounds=`（消息数）`soundevents=`
  `sounddecoded=` `sounddecodefail=`。

既有产品运行时日志（**非本次重建**）与 probe 改前读数逐项相同：

| demo | 产品日志 | 产品读数 | probe 改前 |
|---|---|---|---|
| koth_bagel_rc13 | 主树 `evidence/camera-ui/e2e.driver.txt` TITLE 行 | sounds=15114 soundevents=19289 sounddecoded=5234 sounddecodefail=11018 | messages=15114 sounds=19289 decoded=5234 failures=11018 |
| cp_snakewater_final1 | `D:/_shared/t62-freeze4/material.log`（`demo=bb841c6d…snakewater`） | sounddecodefail=8308 | failures=8308 |
| koth_bagel_rc11 | `D:/_shared/t85-assets/d22b/camera-ui-runtime/e2e.driver.txt` | sounddecodefail=18288 | failures=18288 |

（命名注意：probe 的 `sounds=` 是 `soundEventCount`，产品 TITLE 的 `sounds=` 是
`soundMessageCount`；对齐时 probe `sounds=` ↔ 产品 `soundevents=`。）

这是「产品跑过并报告同一个计数器」的运行时证据，不是从代码推断。本次**没有重建也没有运行产品**，
所以「产品在新语义下打印 2」这件事尚无产品读数——合并后重跑产品抓图才会有。没有这一步，不声称
「产品账务已通过」。合并树构建上的产品读数与恒等式验证见 §9，已执行并通过（§9.7）。

## 5. 断言表述改了哪些（不是放宽）

- 旧 P3b A2 `20923 - 20921 = 2`（`docs/CARD-CHAR-P3B-P4-CHECKLIST-2026-11-16.md` §1）：现在只作为
  **修复前混计的证据**保留，不再是期望读数；新期望是 `sound_failures = 2`、`sound_dropped = 20921`、
  `0 + 20921 = 20921`。
- 新恒等式 I1–I4 见 §2，由 `native/tools/sound_accounting_verify.sh` 逐条打印 PASS/FAIL。
- 阈值一个没动：4096 上限、`sound_decoded`、matches/misses、旧 A1/A3/A4 全部原样。改的只是
  「failure」这个词的所指。

## 6. 复跑

```
bash native/tools/sound_accounting_verify.sh native/build-nmake/demo_open_probe.exe <demo.dem>
```

打印一行读数 + I1–I4，全绿才 `VERDICT: PASS`。四个 demo 的输出见证据目录 `verify/`。

这条命令只证明 **probe**；产品侧（TITLE 行 `sounddecodefail`）的复跑见 §9。

## 7. 不声称什么

- 不声称「没有丢音频」：4096 条上限仍按设计丢弃消息；这一步只把丢弃与失败分开计。
- 不声称产品功能/听感通过：没有产品重建、没有产品运行、没有试听。
- 不声称主树门禁 exe `a14ea967…` 本人跑过：没有重建、没有运行；§9.7 的读数是同一合并源码在 worktree 构建的二进制（sha 不同）。
- 不声称 N27 产品导出入口存在：产品日志里仍是 `export=unavailable(native-encoder-missing)`。
- 不抬高上限（lead 明确要求保留 4096）。

## 8. 证据与二进制

- 证据根：`D:/_shared/EXEC-2026-11-16/INST3/taskB/`（`build/`、`scan/before/`、`scan/after/`、`verify/`）。
- worktree：`D:/TF2_Native_Worktrees/t105-e5-n27a`，分支 `work/card-char-n27a`，base `997e945e`。
- 构建：`bash /d/TF2_Native_Worktrees/_shared/hostlock.sh run card-char bash build-target.sh demo_open_probe`，
  改前/改后各一次，均 `rc=0`。
- 主树产品 exe 构建前后各核对一次，均为 `75dae10e60740cd2c3e780ef68c72eb100e6f4221f8c234227a907a99d0607ab`。
- 四个 demo 的 sha256 记录在 `scan/demos.sha256`；pl_upward_f12 为
  `7e047aff1f7743915e355eac907a95dc3d981aa0fae5591b6b15346fb77dc4a3`。

## 9. 合并构建上的产品读数 —— STATUS: executed on merged-tree build (2026-11-16 17:02–17:06): PASS

### 9.1 事实与前提（2026-11-16 16:39）

- 修复 commit `d25798ad` 已并入 `candidate/e5`（merge `7706acaf`，`Merge branch 'work/card-char-n27a' into candidate/e5`）；主树 `native/` 里 `recordDroppedSoundMessage` / `PayloadTooLarge` / `MessageCap` grep 命中 10 处。
- 主树 exe 现在是 E1 合并窗口产物：`a14ea9678be54e079a448541afe1ddad25ce6f47a709d95ad094d415e329f29f`，3,057,152 B，mtime 2026-11-16 16:37:08，identity `sourceTree=014da3588791`、`dirty=0`、`buildUtc=2026-11-16T08:35:23Z`。旧的 `75dae…` 已被替换（旁注见 D75 文档 §7）。
- 产品 TITLE 行只打印 `sounds=`（`soundMessageCount`）、`soundevents=`（`soundEventCount`）、`sounddecoded=`、`sounddecodefail=`（`native/src/main.cpp:7354-7357`），**不打印 `sound_dropped*`**。因此证据分工是：
  - 「`sounddecodefail` 四个 demo = 0/2/2/2」只能由**产品**读数证明（Phase A）；
  - 「`sound_dropped` 与 `message_cap` 的恒等式 I1/I2」只能由 **probe** 证明（Phase B），产品侧看不到这两个字段。
- 执行前提：先拿到 hostlock（`bash /d/TF2_Native_Worktrees/_shared/hostlock.sh run card-char <cmd>`）。**2026-11-16 16:39 时锁归 E1 合并窗口，本节命令一律不执行。**

### 9.2 期望读数（产品 TITLE 行）

| demo（执行顺序） | `sounds`(=messages) | `soundevents` | `sounddecoded` | `sounddecodefail`（本次断言） |
|---|---:|---:|---:|---:|
| koth_bagel_rc13 | 15114 | 19289 | 5234 | **0** |
| pl_upward_f12 | 25017 | 35278 | 5528 | **2** |
| cp_snakewater_final1 | 12402 | 15942 | 5292 | **2** |
| koth_bagel_rc11 | 22382 | 28637 | 5244 | **2** |

`sounds`/`soundevents`/`sounddecoded` 的期望来自 probe 的 `messages`/`sounds`/`decoded`（§2 表、`verify/*.txt`），属交叉核对，不是新阈值；`sounddecodefail` 的 0/2/2/2 是本轮唯一新增产品断言。

### 9.3 命令块（本轮已执行；保留供复跑）

```bash
# 1) 落一份脚本（内容与下一段 heredoc 完全相同；仓库里没有新增文件，避免把工具脚本塞进合并树）
cat > /d/_shared/EXEC-2026-11-16/INST3/taskB-merged/sound_product_check.sh <<'SCRIPT'
#!/usr/bin/env bash
# P3b product-side sound accounting check on the merged build.
# STATUS: prepared, not yet executed on merged build (docs/P3B-SOUND-ACCOUNTING-SPLIT-2026-11-16.md §9).
set -uo pipefail
export LC_ALL=C
cd /d/TF2_Native_Worktrees/t105-e5
EXE=native/build-nmake/tf2_demo_native.exe
OUT=D:/_shared/EXEC-2026-11-16/INST3/taskB-merged
EXPECT_EXE_SHA=a14ea9678be54e079a448541afe1ddad25ce6f47a709d95ad094d415e329f29f
TF="D:/SteamLibrary/steamapps/common/Team Fortress 2/tf"
mkdir -p "$OUT/product" "$OUT/iso"
: > "$OUT/iso/settings.ini"
: > "$OUT/iso/ui.ini"
echo "started=$(date -Is)" | tee -a "$OUT/manifest.txt"
bash /d/TF2_Native_Worktrees/_shared/hostlock.sh status | head -3 | tee -a "$OUT/manifest.txt"
sha_before=$(sha256sum "$EXE" | cut -d' ' -f1)
echo "exe=$EXE" | tee -a "$OUT/manifest.txt"
echo "exe_sha_before=$sha_before" | tee -a "$OUT/manifest.txt"
if [ "$sha_before" != "$EXPECT_EXE_SHA" ]; then
  echo "STOP: exe sha $sha_before != pinned $EXPECT_EXE_SHA; re-pin docs §9.1 before running" | tee -a "$OUT/manifest.txt"
  exit 2
fi
ROWS=(
 'koth_bagel_rc13|D:/TF2_Demo_Player/testdata/demos/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem|15114|19289|5234|0'
 'pl_upward_f12|D:/TF2_Demo_Player/testdata/demos/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem|25017|35278|5528|2'
 'cp_snakewater_final1|D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem|12402|15942|5292|2'
 'koth_bagel_rc11|D:/TF2_Demo_Player/testdata/demos/dfbce608c80a4d72a390c70c597f0377_match-20261101-1959-koth_bagel_rc11.dem|22382|28637|5244|2'
)
fail=0
for row in "${ROWS[@]}"; do
  IFS='|' read -r name demo exp_sounds exp_events exp_dec exp_fail <<< "$row"
  prefix="$OUT/product/$name"
  rm -f "$prefix.bmp" "$prefix.trace" "$prefix.driver.txt"
  python - "$EXE" 300 "$prefix.bmp" 240 "$TF" "$demo" "$OUT/iso/settings.ini" "$OUT/iso/ui.ini" "$prefix.trace" > "$prefix.driver.txt" <<'PYEOF'
import ctypes, ctypes.wintypes as wt, os, subprocess, sys, time
exe, timeout_s, bmp, tick, tf, demo, settings, ui, trace = sys.argv[1:10]
env = dict(os.environ); env['TF2_NATIVE_TRACE'] = trace
args = [exe, '--tf-root', tf, '--demo', demo, '--hidden-window', '--audio-disabled',
        '--settings-file', settings, '--ui-settings-file', ui,
        '--capture-frame', bmp, '--capture-tick', tick, '--window-size', '1280x720']
proc = subprocess.Popen(args, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
u32 = ctypes.windll.user32
def title_of(pid):
    found = []
    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def cb(hwnd, _):
        owner = wt.DWORD()
        u32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value != pid: return True
        n = u32.GetWindowTextLengthW(hwnd)
        if not n: return True
        buf = ctypes.create_unicode_buffer(n + 1)
        u32.GetWindowTextW(hwnd, buf, n + 1)
        if buf.value.startswith('TF2 Demo Player'): found.append(buf.value)
        return True
    u32.EnumWindows(cb, 0)
    return found[0] if found else ''
last = ''; polls = 0; deadline = time.time() + float(timeout_s)
while True:
    text = title_of(proc.pid)
    if 'HUD[tick=' in text: last = text; polls += 1
    if proc.poll() is not None: break
    if time.time() > deadline: proc.kill(); proc.wait(); break
    time.sleep(0.1)
print('RC=' + str(proc.returncode)); print('TITLE_POLLS=' + str(polls)); print('TITLE=' + last)
PYEOF
  title=$(grep -oE 'TITLE=.*' "$prefix.driver.txt" | head -1 | cut -d= -f2-)
  rc=$(grep -oE 'RC=[0-9]+' "$prefix.driver.txt" | head -1 | cut -d= -f2)
  getf() { printf '%s\n' "$title" | grep -oE " $1=[0-9]+" | head -1 | cut -d= -f2; }
  sounds=$(getf sounds); events=$(getf soundevents); dec=$(getf sounddecoded); dfail=$(getf sounddecodefail)
  echo "$name rc=${rc:-?} sounds=${sounds:-MISSING} soundevents=${events:-MISSING} sounddecoded=${dec:-MISSING} sounddecodefail=${dfail:-MISSING} expect=sounds:$exp_sounds,events:$exp_events,decoded:$exp_dec,decodefail:$exp_fail" | tee -a "$OUT/manifest.txt"
  if [ "${sounds:-x}" != "$exp_sounds" ] || [ "${events:-x}" != "$exp_events" ] || [ "${dec:-x}" != "$exp_dec" ] || [ "${dfail:-x}" != "$exp_fail" ]; then
    fail=1; echo "FAIL $name" | tee -a "$OUT/manifest.txt"
  fi
done
sha_after=$(sha256sum "$EXE" | cut -d' ' -f1)
echo "exe_sha_after=$sha_after" | tee -a "$OUT/manifest.txt"
[ "$sha_after" = "$sha_before" ] || fail=1
if [ "$fail" -eq 0 ]; then echo 'VERDICT: PASS (product prints split sound accounting on merged build)'; else echo 'VERDICT: FAIL'; fi
exit "$fail"
SCRIPT

# 2) 拿到锁后执行（跑前先确认 §9.1 的 exe pin 仍成立；脚本自己会再校验一次）
bash /d/TF2_Native_Worktrees/_shared/hostlock.sh run card-char bash /d/_shared/EXEC-2026-11-16/INST3/taskB-merged/sound_product_check.sh
```

**Phase B（恒等式，需要构建窗口；本次不跑）**

```bash
# 只在 lead 放行构建窗口时执行；从主树根目录跑
cd /d/TF2_Native_Worktrees/t105-e5
bash /d/TF2_Native_Worktrees/_shared/hostlock.sh run card-char bash build-target.sh demo_open_probe
probe=native/build-nmake/demo_open_probe.exe
OUT=D:/_shared/EXEC-2026-11-16/INST3/taskB-merged
sha256sum "$probe" | tee -a "$OUT/manifest.txt"
for d in \
  D:/TF2_Demo_Player/testdata/demos/4a9bfb9276509d0ec5f5fdc722a95b17_match-20260927-0239-koth_bagel_rc13.dem \
  D:/TF2_Demo_Player/testdata/demos/a9630c6557468b24f0b8c2e7dab38ed8_match-20261030-2145-pl_upward_f12.dem \
  D:/TF2_Demo_Player/testdata/demos/bb841c6d379ff7c40d0c8baf99f59d8d_matcha-20260927-1347-cp_snakewater_final1.dem \
  D:/TF2_Demo_Player/testdata/demos/dfbce608c80a4d72a390c70c597f0377_match-20261101-1959-koth_bagel_rc11.dem; do
  bash native/tools/sound_accounting_verify.sh "$probe" "$d" | tee -a "$OUT/probe.txt"
done
grep -c 'VERDICT: PASS' "$OUT/probe.txt"   # expect 4
```

兜底（无构建窗口时）：worktree `t105-e5-n27a` 里已有修复 commit 构建的 probe `314ab6b201d6dfb0a5dde61c6f931795e3c87eb7bbefd53d08f50b9e01e0eabe`，其 `verify/` 输出已在 §2；它能证明**该 commit** 的账务，但**不是**合并树的二进制，引用时必须写明这一点。

### 9.4 执行时必须记录

- 跑前/跑后 exe sha256（脚本打印 `exe_sha_before` / `exe_sha_after`，两者都必须等于 §9.1 的 pin；不等就停，不改期望值）；
- hostlock owner 与时间戳、完整命令全文；
- 四份 `product/<demo>.driver.txt` 原始输出（含 `RC=` / `TITLE_POLLS=` / `TITLE=` 全行）；
- `manifest.txt` 里每行的原始字段与 PASS/FAIL；
- 判定：全绿 `VERDICT: PASS`；任一字段不等即 `FAIL`，按新现象记录并报 lead。

### 9.5 证据落点

`D:/_shared/EXEC-2026-11-16/INST3/taskB-merged/`：`sound_product_check.sh`、`manifest.txt`、`product/<demo>.{driver.txt,bmp,trace}`、`probe.txt`、`verdict.md`（执行后写）。

### 9.6 失败判读（先看这几条，别改口径）

- `sounddecodefail` 回到旧值（11018 / 20923 / 8308 / 18288）⇒ 合并构建没带上修复，或跑的不是 §9.1 的 exe：先核 sha 与 merge commit。
- `sounddecodefail` 是别的值（例如 4096 或 16384 的残留）⇒ 记为 FAIL 并带原始 TITLE 行报 lead，不放宽。
- `TITLE` 为空或 `TITLE_POLLS=0` ⇒ 抓图 tick 太早/窗口标题未更新：把 `--capture-tick` 由 240 提到 1200 重跑，判定口径不变。

### 9.7 执行结果（2026-11-16 17:02–17:06，合并树 worktree 构建）—— PASS

构建与身份：
- 树：worktree `D:/TF2_Native_Worktrees/t105-e5-n27a`，`git merge candidate/e5`（candidate/e5 = `0ada1d81`，含 `014da358`），merge commit `d5336cb9`；`native/` 与 candidate 相同（差异只在 docs）。
- 构建：`bash build-target.sh tf2_demo_native demo_open_probe`，在 hostlock 内执行（owner=card-char，17:00:13 获取，rc=0，17:02 完成）。
- 产品 exe（本轮被测）：`eda6889bc45f97e4166b6652d4d269f554be46135788d2ab1a4c439ad7f407f2`，3,057,152 B，mtime 17:02；跑前=跑后 sha 一致。
- 主树门禁 exe 未动：仍是 `a14ea9678be54e079a448541afe1ddad25ce6f47a709d95ad094d415e329f29f`（构建前后各核一次）。两者大小相同、sha 不同（构建路径/调试串差异），主树 exe 未被替换。
- probe：`314ab6b201d6dfb0a5dde61c6f931795e3c87eb7bbefd53d08f50b9e01e0eabe`，663,552 B，mtime 17:02，由上述合并树现场构建。该 sha 与早先修复 commit 的构建相同（可复现），但**本轮引用的是 17:02 从合并树重建的这份**，不是把 worktree 旧二进制拿来冒充。

Phase A（产品 TITLE 行，四 demo 全部 rc=0；`sounds`/`soundevents`/`sounddecoded`/`sounddecodefail`）：

| demo | 实测四元组 | 期望 | 判定 |
|---|---|---|---|
| koth_bagel_rc13 | 15114 / 19289 / 5234 / **0** | 15114 / 19289 / 5234 / 0 | PASS |
| pl_upward_f12 | 25017 / 35278 / 5528 / **2** | 25017 / 35278 / 5528 / 2 | PASS |
| cp_snakewater_final1 | 12402 / 15942 / 5292 / **2** | 12402 / 15942 / 5292 / 2 | PASS |
| koth_bagel_rc11 | 22382 / 28637 / 5244 / **2** | 22382 / 28637 / 5244 / 2 | PASS |

原始行（`merged-run/manifest.txt` 摘录）：
```
koth_bagel_rc13 rc=0 sounds=15114 soundevents=19289 sounddecoded=5234 sounddecodefail=0 expect=sounds:15114,events:19289,decoded:5234,decodefail:0
pl_upward_f12 rc=0 sounds=25017 soundevents=35278 sounddecoded=5528 sounddecodefail=2 expect=sounds:25017,events:35278,decoded:5528,decodefail:2
cp_snakewater_final1 rc=0 sounds=12402 soundevents=15942 sounddecoded=5292 sounddecodefail=2 expect=sounds:12402,events:15942,decoded:5292,decodefail:2
koth_bagel_rc11 rc=0 sounds=22382 soundevents=28637 sounddecoded=5244 sounddecodefail=2 expect=sounds:22382,events:28637,decoded:5244,decodefail:2
exe_sha_before=eda6889bc45f97e4166b6652d4d269f554be46135788d2ab1a4c439ad7f407f2
exe_sha_after=eda6889bc45f97e4166b6652d4d269f554be46135788d2ab1a4c439ad7f407f2
VERDICT: PASS (product prints split sound accounting on merged build)
```

Phase B（合并树 probe，`merged-run/probe.txt`）：四 demo 各一行读数 + I1–I4，逐条 PASS；`pass_verdicts=4 (expect 4)`，`PROBE_VERDICT: PASS`。关键恒等式：
- I1 `dropped == payload_too_large + message_cap`：11018/20921/8306/18286 全等（payload_too_large 恒 0，结构不可达见 §3）；
- I2 `messages - dropped == 4096`：四 demo 全 4096 ⇒ 4096 上限仍在、仍按设计丢弃；
- I3 `failures <= 4096`：0/2/2/2 ≤ 4096；
- I4 `failures < dropped`：0<11018 / 2<20921 / 2<8306 / 2<18286。

判定：**Phase A PASS（产品读数 0/2/2/2，三列交叉读数全对）+ Phase B PASS（I1–I4，上限未动）⇒ 合并后账务已验证。** 仍然**不声称**：没有丢音频、产品功能/听感通过、N27 导出入口存在（见 §7）；`sound_dropped*` 仍不出现在产品 TITLE 行，Phase B 的数字来自 probe。

证据：`D:/_shared/EXEC-2026-11-16/INST3/taskB-merged/`——`merged-run.log`、`merged-run/manifest.txt`、`merged-run/product/<demo>.{driver.txt,bmp,trace}`、`merged-run/probe.txt`、`build-merged.log`、`sound_product_check.sh`、`probe_identity_check.sh`。
