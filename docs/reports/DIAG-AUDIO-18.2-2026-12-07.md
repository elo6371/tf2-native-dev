# §18.2 声音"不管多远都很大" — 实测诊断（2026-12-07）

只读+实测诊断记录，**不改代码**。目的：把 §18.2 里"听者位置无效是唯一嫌疑"的静态推测换成实测读数。

## 输入

| 项 | 值 |
| --- | --- |
| 分支 | `task/merge-all` @ `8b877109` |
| 可执行 | `native/build-nmake/tf2_demo_native.exe`（4806656 B, 2026-12-07 11:17 构建，本次未重建） |
| demo | `D:/TF2_Demo_Player/testdata/demos/autorecord_2026-06-16_21-42-44.dem`（cp_sultry_b8a **POV**，硬编码 185878 ticks，POV 录制） |
| tf-root | `D:/SteamLibrary/steamapps/common/Team Fortress 2/tf` |
| 音频模式 | `audio_mode=device`（未传 `--audio-disabled`），master volume=0.25 来自默认 settings |
| trace | `TF2_NATIVE_TRACE=<win path>`，CRT 文本模式（读前需 `tr -d "\r"`） |

命令（照 `pane-pip-check.sh:102-125` 的跑法，去掉 `--audio-disabled` 才能进音频分支）：

```bash
TF2_NATIVE_TRACE='...\diag18\a.trace' timeout -k 5 300 ./native/build-nmake/tf2_demo_native.exe \
  --tf-root "D:/SteamLibrary/steamapps/common/Team Fortress 2/tf" \
  --demo "D:/TF2_Demo_Player/testdata/demos/autorecord_2026-06-16_21-42-44.dem" \
  --hidden-window --playback-speed 4 --capture-tick 1200 --capture-frame <bmp> \
  --settings-file <ini> --ui-settings-file <ini>
```

## 读数（原文）

```
mode: window_created=1 window_visible=0 hidden=1 audio_mode=device
audio: master applied volume=0.25 muted=0
audio: listener tick=128  valid=0 src=none model=linear pos=(0.00,0.00,0.25)
audio: listener tick=256  valid=1 src=pov  model=linear pos=(-112.62,1050.55,846.81)
audio: listener tick=384  valid=1 src=pov  model=linear pos=(-192.11,710.51,972.78)
audio: listener tick=512  valid=1 src=pov  model=linear pos=(-619.52,96.43,899.49)
audio: listener tick=640  valid=1 src=pov  model=linear pos=(-144.81,537.05,1259.16)
audio: listener tick=768  valid=1 src=pov  model=linear pos=(-170.32,520.64,1085.32)
audio: listener tick=896  valid=1 src=pov  model=linear pos=(-226.21,281.85,1113.54)
audio: listener tick=1024 valid=1 src=pov  model=linear pos=(-259.65,277.34,1072.12)
audio: listener tick=1152 valid=1 src=pov  model=linear pos=(-132.13,433.86,1113.27)
audio: advance tick=1200 cursor=1200 seen=110 played=60 skippedVoice=30 missing=17 dup=0 inaudible=17 skippedDisabled=0
```

## 结论

1. **"听者长期无效 ⇒ 全程满音量"这条假设在 POV 稳态下不成立**：tick 256 起 `valid=1 src=pov`，位置随相机移动，模型 `linear`。
2. **听者无效只出现在开头**：tick 128 时 `valid=0 src=none`（`g_cameraDemoViewUsable`/`g_scenePovEye.hasOrigin` 尚未成立），此期间按 `audio_player.cpp:498-501` 刻意返回 `{gain=1, pan=0}`。
3. **衰减确实在发生**：`inaudible=17`（tick≤1200 累计）说明有事件被判出耳距之外而被丢弃；所以不是"完全没衰减"。
4. **仍成立的机制缺口（静态，非本次实测）**：`mixFor()` 调 `computeSpatialMix(origin, listener_)` **用默认 `maxDistance=2048, rolloff=1.0`**（`audio_timeline.h:106-107`），逐事件/音效脚本的衰减参数**从未被读取**（`VoiceSource` `audio_player.h:269-277` 无衰减字段，`SoundPlaybackEvent` 同样没有）。因此曲线形状对任何声音都是同一条 (1-d/2048)^1，远松于 Source/TF2 的 SNDLVL 曲线——**TF2 soundmixer 未开源，曲线数值 UNVERIFIED**。
5. `spatialReference_`（`audio_player.h:260-264`，默认 false，true 时走 36u inverse 参考模型）是现成的第二套曲线，但默认关闭。

## 未验证 / 未测

- 第三人称/自由视角/双窗格下 `renderer.cameraPoseMapWorld()` 是否总能给出有效听者（`main.cpp:16676-16686` 的回退分支）——**NOT MEASURED**。
- 一次带 `--camera-script freefly on` 的尝试在 `tick 640` 后没走到预期步骤，跑出 67 MB trace 后被 120 s 取消，脚本是否生效未确认；该产物已删除。
- `skippedVoice=30`（tick≤1200）说明有 30 个事件因语音槽耗尽被丢——与"听不清/被截断"是不同现象，未在本条追查。
