// UI-10 (2026-11-24): the UI text table and its lookups.
//
// One row per UiTextId. The row carries its own id, so moving text around in
// this file cannot renumber the enum: the table is indexed by id at first use,
// not by source order. A duplicate row would leave an id unmapped, which is
// what ui_strings_probe fails on, so the file cannot silently lose a string.
//
// The table holds UTF-16 because that is what the shell's Direct2D/DirectWrite
// text and the Win32 controls consume. The UTF-8 column of uiText() is derived
// from it once, on the first call, and kept for the process lifetime: the
// pointers uiText() returns are stable, so a caller may hold one across frames.

#include "ui_strings.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

namespace tf2::native {
namespace {

struct UiTextRow {
  UiTextId id;
  const char* key;
  const wchar_t* zh;
  const wchar_t* en;
};

const UiTextRow kRows[] = {
  // Menu bar: the seven top-level menus (design doc section 1/2).
  {UiTextId::MenuFile, "menu.file", L"文件", L"File"},
  {UiTextId::MenuPlay, "menu.play", L"播放", L"Playback"},
  {UiTextId::MenuView, "menu.view", L"视图", L"View"},
  {UiTextId::MenuCamera, "menu.camera", L"镜头", L"Camera"},
  {UiTextId::MenuEffects, "menu.effects", L"特效", L"Effects"},
  {UiTextId::MenuTools, "menu.tools", L"工具", L"Tools"},
  {UiTextId::MenuHelp, "menu.help", L"帮助", L"Help"},

  // File menu.
  {UiTextId::MenuFileOpen, "menu.file.open", L"打开录像…", L"Open Demo..."},
  {UiTextId::MenuFileRecent, "menu.file.recent", L"最近打开", L"Recent Demos"},
  {UiTextId::MenuFileConfirmImport, "menu.file.confirmImport", L"导入确认", L"Confirm Import"},
  {UiTextId::MenuFileExit, "menu.file.exit", L"退出", L"Exit"},

  // Playback menu.
  {UiTextId::MenuPlayPause, "menu.play.pause", L"播放/暂停", L"Play/Pause"},
  {UiTextId::MenuPlayStepBack, "menu.play.stepBack", L"上一 tick", L"Previous Tick"},
  {UiTextId::MenuPlayStepForward, "menu.play.stepForward", L"下一 tick", L"Next Tick"},
  {UiTextId::MenuPlaySecondBack, "menu.play.secondBack", L"后退 1 秒", L"Back 1 Second"},
  {UiTextId::MenuPlaySecondForward, "menu.play.secondForward", L"前进 1 秒", L"Forward 1 Second"},
  {UiTextId::MenuPlayJumpStart, "menu.play.jumpStart", L"跳到开头", L"Jump to Start"},
  {UiTextId::MenuPlayJumpEnd, "menu.play.jumpEnd", L"跳到结尾", L"Jump to End"},
  {UiTextId::MenuPlayReverse, "menu.play.reverse", L"倒放", L"Reverse"},
  {UiTextId::MenuPlaySlower, "menu.play.slower", L"减速", L"Slower"},
  {UiTextId::MenuPlayFaster, "menu.play.faster", L"加速", L"Faster"},
  {UiTextId::MenuPlayVolumeDown, "menu.play.volumeDown", L"音量 −", L"Volume Down"},
  {UiTextId::MenuPlayVolumeUp, "menu.play.volumeUp", L"音量 +", L"Volume Up"},
  {UiTextId::MenuPlayMute, "menu.play.mute", L"静音", L"Mute"},

  // View menu.
  {UiTextId::MenuViewFullscreen, "menu.view.fullscreen", L"全屏", L"Fullscreen"},
  {UiTextId::MenuViewShowHud, "menu.view.showHud", L"显示 HUD", L"Show HUD"},
  {UiTextId::MenuViewHudPreview, "menu.view.hudPreview", L"HUD 预览", L"HUD Preview"},
  {UiTextId::MenuViewHudReset, "menu.view.hudReset", L"重置 HUD", L"Reset HUD"},
  {UiTextId::MenuViewMinimap, "menu.view.minimap", L"小地图（总览）", L"Minimap (Overview)"},
  {UiTextId::MenuViewOutline, "menu.view.outline", L"队伍轮廓（透视）", L"Team Outlines"},
  {UiTextId::MenuViewSplit, "menu.view.split", L"分屏", L"Split View"},
  {UiTextId::MenuViewPlayerPanel, "menu.view.playerPanel", L"玩家面板", L"Player Panel"},

  // Camera menu.
  {UiTextId::MenuCameraCycle, "menu.camera.cycle", L"第一 → 第三 → 自由", L"First / Third / Free"},
  {UiTextId::MenuCameraFreeFly, "menu.camera.freeFly", L"自由飞行", L"Free-fly"},
  {UiTextId::MenuCameraResetToPlayer, "menu.camera.resetToPlayer", L"回到玩家", L"To Player"},
  {UiTextId::MenuCameraResetView, "menu.camera.resetView", L"重置视角", L"Reset View"},
  {UiTextId::MenuCameraBookmarkJump, "menu.camera.bookmarkJump", L"书签跳转", L"Jump to Bookmark"},
  {UiTextId::MenuCameraBookmarkSave, "menu.camera.bookmarkSave", L"保存书签", L"Save Bookmark"},
  {UiTextId::MenuCameraBookmarkDelete, "menu.camera.bookmarkDelete", L"删除书签", L"Delete Bookmark"},
  {UiTextId::MenuCameraFollow, "menu.camera.follow", L"跟随…", L"Follow..."},
  {UiTextId::MenuCameraFollowSticky, "menu.camera.followSticky", L"死亡后跟到复活", L"Follow Through Death"},

  // Effects menu.
  {UiTextId::MenuEffectsMaster, "menu.effects.master", L"总开关", L"Master Switch"},
  {UiTextId::MenuEffectsBeam, "menu.effects.beam", L"治疗束", L"Heal Beam"},
  {UiTextId::MenuEffectsFlame, "menu.effects.flame", L"火焰", L"Flame"},
  {UiTextId::MenuEffectsUber, "menu.effects.uber", L"Uber", L"Uber"},
  {UiTextId::MenuEffectsCrit, "menu.effects.crit", L"暴击", L"Critical Hit"},
  {UiTextId::MenuEffectsViewmodelGlow, "menu.effects.viewmodelGlow", L"第一人称发光", L"Viewmodel Glow"},
  {UiTextId::MenuEffectsProjectiles, "menu.effects.projectiles", L"投射物轨迹", L"Projectile Trails"},

  // Tools menu.
  {UiTextId::MenuToolsSettings, "menu.tools.settings", L"设置", L"Settings"},
  {UiTextId::MenuToolsDiagnostics, "menu.tools.diagnostics", L"诊断", L"Diagnostics"},
  {UiTextId::MenuToolsExport, "menu.tools.export", L"导出", L"Export"},
  {UiTextId::MenuToolsHudImport, "menu.tools.hudImport", L"HUD 导入", L"Import HUD"},
  {UiTextId::MenuToolsResetKeys, "menu.tools.resetKeys", L"重置按键", L"Reset Keys"},

  // Help menu.
  {UiTextId::MenuHelpShortcuts, "menu.help.shortcuts", L"快捷键", L"Keyboard Shortcuts"},
  {UiTextId::MenuHelpAbout, "menu.help.about", L"关于", L"About"},

  // Toolbar (design doc section 1: 打开 / transport / camera / view toggles).
  {UiTextId::ToolbarOpen, "toolbar.open", L"打开", L"Open"},
  {UiTextId::ToolbarPlayPause, "toolbar.playPause", L"播放/暂停", L"Play/Pause"},
  {UiTextId::ToolbarStop, "toolbar.stop", L"停止", L"Stop"},
  {UiTextId::ToolbarBack, "toolbar.back", L"后退", L"Back"},
  {UiTextId::ToolbarForward, "toolbar.forward", L"前进", L"Forward"},
  {UiTextId::ToolbarReverse, "toolbar.reverse", L"倒放", L"Reverse"},
  {UiTextId::ToolbarSpeed, "toolbar.speed", L"速度", L"Speed"},
  {UiTextId::ToolbarCameraMode, "toolbar.cameraMode", L"镜头", L"Camera"},
  {UiTextId::ToolbarToPlayer, "toolbar.toPlayer", L"回到玩家", L"To Player"},
  {UiTextId::ToolbarBookmark, "toolbar.bookmark", L"书签", L"Bookmark"},
  {UiTextId::ToolbarMinimap, "toolbar.minimap", L"小地图", L"Minimap"},
  {UiTextId::ToolbarSplit, "toolbar.split", L"分屏", L"Split"},
  {UiTextId::ToolbarFullscreen, "toolbar.fullscreen", L"全屏", L"Fullscreen"},

  // Playback dock / timeline chrome (design doc section 1 and 9.2).
  {UiTextId::DockPlay, "dock.play", L"播放", L"Play"},
  {UiTextId::DockPause, "dock.pause", L"暂停", L"Pause"},
  {UiTextId::DockStepBack, "dock.stepBack", L"上一 tick", L"Previous Tick"},
  {UiTextId::DockStepForward, "dock.stepForward", L"下一 tick", L"Next Tick"},
  {UiTextId::DockSpeed, "dock.speed", L"速度", L"Speed"},
  {UiTextId::DockTime, "dock.time", L"时间", L"Time"},
  {UiTextId::DockVolume, "dock.volume", L"音量", L"Volume"},
  {UiTextId::DockMute, "dock.mute", L"静音", L"Mute"},
  {UiTextId::DockAddBookmark, "dock.addBookmark", L"添加书签", L"Add Bookmark"},
  {UiTextId::DockLegendUber, "dock.legend.uber", L"Uber", L"Uber"},
  {UiTextId::DockLegendKill, "dock.legend.kill", L"击杀", L"Kills"},
  {UiTextId::DockLegendBookmark, "dock.legend.bookmark", L"书签", L"Bookmarks"},
  {UiTextId::DockTimeline, "dock.timeline", L"时间轴", L"Timeline"},
  {UiTextId::DockSpeedCurve, "dock.speedCurve", L"视角转速", L"Turn Rate"},
  {UiTextId::DockPresence, "dock.presence", L"在场", L"Presence"},
  {UiTextId::DockAnomalyTrack, "dock.anomalyTrack", L"异常", L"Anomalies"},
  {UiTextId::DockTickStrip, "dock.tickStrip", L"逐 tick", L"Tick by Tick"},
  {UiTextId::DockHoverHint, "dock.hoverHint", L"滚轮缩放，拖动平移", L"Scroll to zoom, drag to pan"},
  {UiTextId::DockLayers, "dock.layers", L"图层", L"Layers"},
  {UiTextId::DockCameraMode, "dock.cameraMode", L"镜头", L"Camera"},

  // Status bar (design doc section 1: tick / server / speed / camera / effects / frame time).
  {UiTextId::StatusBarTick, "status.tick", L"tick", L"tick"},
  {UiTextId::StatusBarServer, "status.server", L"server", L"server"},
  {UiTextId::StatusBarSpeed, "status.speed", L"速度", L"Speed"},
  {UiTextId::StatusBarCamera, "status.camera", L"镜头", L"Camera"},
  {UiTextId::StatusBarEffects, "status.effects", L"特效", L"Effects"},
  {UiTextId::StatusBarFrameTime, "status.frameTime", L"帧时间", L"Frame Time"},
  {UiTextId::StatusBarPlaying, "status.playing", L"播放中", L"Playing"},
  {UiTextId::StatusBarPaused, "status.paused", L"已暂停", L"Paused"},
  {UiTextId::StatusBarReverse, "status.reverse", L"倒放", L"Reverse"},
  {UiTextId::StatusBarNoDemo, "status.noDemo", L"未打开录像", L"No Demo"},

  // Camera mode names. The trace keeps its English names (cameraModeName); these are the labels.
  {UiTextId::CameraFirstPerson, "camera.firstPerson", L"第一人称", L"First Person"},
  {UiTextId::CameraThirdPerson, "camera.thirdPerson", L"第三人称", L"Third Person"},
  {UiTextId::CameraFreeLook, "camera.freeLook", L"自由视角", L"Free Look"},

  // Player panel: two team rosters, the anomaly list and its filter (design doc 9.2).
  {UiTextId::PanelPlayers, "panel.players", L"玩家", L"Players"},
  {UiTextId::PanelTeamRed, "panel.team.red", L"RED", L"RED"},
  {UiTextId::PanelTeamBlu, "panel.team.blu", L"BLU", L"BLU"},
  {UiTextId::PanelAnomalies, "panel.anomalies", L"异常", L"Anomalies"},
  {UiTextId::PanelFilter, "panel.filter", L"筛选", L"Filter"},
  {UiTextId::PanelFilterAll, "panel.filter.all", L"全部", L"All"},
  {UiTextId::PanelKindStall, "panel.kind.stall", L"卡顿", L"Stall"},
  {UiTextId::PanelKindTeleport, "panel.kind.teleport", L"瞬移", L"Teleport"},
  {UiTextId::PanelKindSharpTurn, "panel.kind.sharpTurn", L"急转", L"Sharp Turn"},
  {UiTextId::PanelColumnName, "panel.column.name", L"名字", L"Name"},
  {UiTextId::PanelColumnHealth, "panel.column.health", L"血量", L"Health"},
  {UiTextId::PanelColumnUber, "panel.column.uber", L"Uber", L"Uber"},
  {UiTextId::PanelColumnClass, "panel.column.class", L"兵种", L"Class"},
  {UiTextId::PanelCollapse, "panel.collapse", L"收起", L"Collapse"},
  {UiTextId::PanelExpand, "panel.expand", L"展开", L"Expand"},
  {UiTextId::PanelNoPlayers, "panel.noPlayers", L"无玩家", L"No Players"},
  {UiTextId::PanelNoAnomalies, "panel.noAnomalies", L"无异常", L"No Anomalies"},
  {UiTextId::PanelUberCell, "panel.uberCell", L"Ü %d%% ×%d", L"U %d%% x%d"},
  {UiTextId::PanelAnomalyCount, "panel.anomalyCount", L"异常 %d 条", L"%d anomalies"},
  {UiTextId::PanelDead, "panel.dead", L"死亡", L"Dead"},
  {UiTextId::PanelFollow, "panel.follow", L"跟随", L"Follow"},

  // Analysis window (design doc 9.1).
  {UiTextId::AnalysisTitle, "analysis.title", L"录像分析", L"Demo Analysis"},
  {UiTextId::AnalysisOpen, "analysis.open", L"打开录像…", L"Open Demo..."},
  {UiTextId::AnalysisDropHint, "analysis.dropHint", L"拖入 .dem 文件，或点击打开", L"Drop a .dem file here, or click Open"},
  {UiTextId::AnalysisRecent, "analysis.recent", L"最近打开", L"Recent Demos"},
  {UiTextId::AnalysisStages, "analysis.stages", L"分析阶段", L"Analysis Stages"},
  {UiTextId::AnalysisStageRead, "analysis.stage.read", L"读头", L"Read Header"},
  {UiTextId::AnalysisStageParse, "analysis.stage.parse", L"解析数据包", L"Parse Packets"},
  {UiTextId::AnalysisStageIntegrity, "analysis.stage.integrity", L"完整性", L"Integrity"},
  {UiTextId::AnalysisStageMotion, "analysis.stage.motion", L"流畅性", L"Motion"},
  {UiTextId::AnalysisScanning, "analysis.scanning", L"正在分析…", L"Scanning..."},
  {UiTextId::AnalysisIntegrity, "analysis.integrity", L"完整性", L"Integrity"},
  {UiTextId::AnalysisTabAnomalies, "analysis.tab.anomalies", L"异常", L"Anomalies"},
  {UiTextId::AnalysisTabHints, "analysis.tab.hints", L"提示", L"Hints"},
  {UiTextId::AnalysisTabAll, "analysis.tab.all", L"全部", L"All"},
  {UiTextId::AnalysisColumnRange, "analysis.column.range", L"起 → 止 tick", L"Start to End Tick"},
  {UiTextId::AnalysisColumnDuration, "analysis.column.duration", L"持续 tick 数", L"Duration (ticks)"},
  {UiTextId::AnalysisColumnTime, "analysis.column.time", L"时间", L"Time"},
  {UiTextId::AnalysisColumnKind, "analysis.column.kind", L"类型", L"Kind"},
  {UiTextId::AnalysisColumnPlayers, "analysis.column.players", L"相关玩家", L"Players"},
  {UiTextId::AnalysisEmpty, "analysis.empty", L"没有结果", L"No Results"},
  {UiTextId::AnalysisCancel, "analysis.cancel", L"取消", L"Cancel"},

  // Review mode (design doc 9.2: the one-at-a-time replay).
  {UiTextId::ReviewPosition, "review.position", L"第 %d / %d 条", L"Item %d of %d"},
  {UiTextId::ReviewKind, "review.kind", L"类型", L"Kind"},
  {UiTextId::ReviewPlayer, "review.player", L"玩家", L"Player"},
  {UiTextId::ReviewValue, "review.value", L"测到的数值", L"Measured Value"},
  {UiTextId::ReviewPrev, "review.prev", L"上一条", L"Previous"},
  {UiTextId::ReviewReplay, "review.replay", L"重放", L"Replay"},
  {UiTextId::ReviewNext, "review.next", L"下一条", L"Next"},
  {UiTextId::ReviewAutoNext, "review.autoNext", L"自动下一条", L"Auto Next"},
  {UiTextId::ReviewFalsePositive, "review.falsePositive", L"误报", L"False Positive"},
  {UiTextId::ReviewConfirm, "review.confirm", L"确认", L"Confirm"},
  {UiTextId::ReviewExit, "review.exit", L"退出复查", L"Exit Review"},
  {UiTextId::ReviewStageSlow, "review.stage.slow", L"慢放", L"Slow Motion"},
  {UiTextId::ReviewStageCountdown, "review.stage.countdown", L"倒计时", L"Countdown"},
  {UiTextId::ReviewStageHold, "review.stage.hold", L"停住", L"Hold"},
  {UiTextId::ReviewStagePlayback, "review.stage.playback", L"正常播放", L"Playback"},

  // Dialogs (titles, bodies and the standard buttons).
  {UiTextId::DialogOpenDemo, "dialog.openDemo", L"打开录像", L"Open Demo"},
  {UiTextId::DialogOpenDemoFilter, "dialog.openDemoFilter", L"录像文件 (*.dem)", L"Demo Files (*.dem)"},
  {UiTextId::DialogImportConfirm, "dialog.importConfirm", L"导入确认", L"Confirm Import"},
  {UiTextId::DialogError, "dialog.error", L"错误", L"Error"},
  {UiTextId::DialogBookmarkName, "dialog.bookmarkName", L"书签名称", L"Bookmark Name"},
  {UiTextId::DialogSettings, "dialog.settings", L"设置", L"Settings"},
  {UiTextId::DialogDiagnostics, "dialog.diagnostics", L"诊断", L"Diagnostics"},
  {UiTextId::DialogExport, "dialog.export", L"导出", L"Export"},
  {UiTextId::DialogHudImport, "dialog.hudImport", L"HUD 导入", L"Import HUD"},
  {UiTextId::DialogResetKeys, "dialog.resetKeys", L"重置按键", L"Reset Keys"},
  {UiTextId::DialogResetKeysBody, "dialog.resetKeysBody", L"把所有按键恢复成默认绑定？", L"Restore every key to its default binding?"},
  {UiTextId::DialogAbout, "dialog.about", L"关于", L"About"},
  {UiTextId::DialogOk, "dialog.ok", L"确定", L"OK"},
  {UiTextId::DialogCancel, "dialog.cancel", L"取消", L"Cancel"},
  {UiTextId::DialogClose, "dialog.close", L"关闭", L"Close"},
  {UiTextId::DialogApply, "dialog.apply", L"应用", L"Apply"},
  {UiTextId::DialogReset, "dialog.reset", L"重置", L"Reset"},
  {UiTextId::DialogYes, "dialog.yes", L"是", L"Yes"},
  {UiTextId::DialogNo, "dialog.no", L"否", L"No"},

  // Generic words and printf-style templates the shell composes with values.
  {UiTextId::TextNone, "text.none", L"无", L"None"},
  {UiTextId::TextUnknown, "text.unknown", L"未知", L"Unknown"},
  {UiTextId::TextAll, "text.all", L"全部", L"All"},
  {UiTextId::TextOn, "text.on", L"开", L"On"},
  {UiTextId::TextOff, "text.off", L"关", L"Off"},
  {UiTextId::TextSpeedFormat, "text.speedFormat", L"%s×", L"%sx"},
  {UiTextId::TextTickFormat, "text.tickFormat", L"tick %d/%d", L"tick %d/%d"},
  {UiTextId::TextFrameMsFormat, "text.frameMsFormat", L"%.1f ms", L"%.1f ms"},
  {UiTextId::TextCountFormat, "text.countFormat", L"%d 条", L"%d items"},
  {UiTextId::TextSecondsFormat, "text.secondsFormat", L"%.1f 秒", L"%.1f s"},
};

constexpr std::size_t kRowCount = sizeof(kRows) / sizeof(kRows[0]);
static_assert(kRowCount == kUiTextIdCount, "one row per UiTextId");

// id -> row. Built once; an id whose row is missing stays null, which the probe
// reads as a missing string rather than a plausible empty one.
struct UiTextIndex {
  const UiTextRow* rows[kUiTextIdCount];
};

UiTextIndex buildIndex() {
  UiTextIndex index{};
  for (const UiTextRow& row : kRows) {
    const auto slot = static_cast<std::size_t>(row.id);
    if (slot < kUiTextIdCount && index.rows[slot] == nullptr) index.rows[slot] = &row;
  }
  return index;
}

const UiTextIndex& index() {
  static const UiTextIndex built = buildIndex();
  return built;
}

const UiTextRow* rowFor(UiTextId id) {
  const auto slot = static_cast<std::size_t>(id);
  if (slot >= kUiTextIdCount) return nullptr;
  return index().rows[slot];
}

// UTF-16 -> UTF-8. Lone surrogates become U+FFFD instead of an invalid byte.
void appendUtf8(std::string& out, std::uint32_t code) {
  if (code <= 0x7Fu) {
    out.push_back(static_cast<char>(code));
  } else if (code <= 0x7FFu) {
    out.push_back(static_cast<char>(0xC0u | (code >> 6)));
    out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  } else if (code <= 0xFFFFu) {
    out.push_back(static_cast<char>(0xE0u | (code >> 12)));
    out.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
    out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  } else {
    out.push_back(static_cast<char>(0xF0u | (code >> 18)));
    out.push_back(static_cast<char>(0x80u | ((code >> 12) & 0x3Fu)));
    out.push_back(static_cast<char>(0x80u | ((code >> 6) & 0x3Fu)));
    out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
  }
}

std::string toUtf8(const wchar_t* text) {
  std::string out;
  if (!text) return out;
  for (std::size_t at = 0; text[at] != 0; ++at) {
    std::uint32_t code = static_cast<std::uint32_t>(text[at]);
    if (code >= 0xD800u && code <= 0xDBFFu) {
      const std::uint32_t low = static_cast<std::uint32_t>(text[at + 1]);
      if (low >= 0xDC00u && low <= 0xDFFFu) {
        code = 0x10000u + ((code - 0xD800u) << 10) + (low - 0xDC00u);
        ++at;
      } else {
        code = 0xFFFDu;
      }
    } else if (code >= 0xDC00u && code <= 0xDFFFu) {
      code = 0xFFFDu;
    }
    appendUtf8(out, code);
  }
  return out;
}

struct Utf8Table {
  std::string text[kUiTextIdCount];
};

Utf8Table buildUtf8Table(UiLanguage language) {
  Utf8Table table;
  for (const UiTextRow& row : kRows) {
    const auto slot = static_cast<std::size_t>(row.id);
    if (slot >= kUiTextIdCount) continue;
    table.text[slot] = toUtf8(language == UiLanguage::En ? row.en : row.zh);
  }
  return table;
}

const Utf8Table& utf8Table(UiLanguage language) {
  static const Utf8Table zh = buildUtf8Table(UiLanguage::Zh);
  static const Utf8Table en = buildUtf8Table(UiLanguage::En);
  return language == UiLanguage::En ? en : zh;
}

std::atomic<int>& languageSlot() {
  static std::atomic<int> slot{static_cast<int>(UiLanguage::Zh)};
  return slot;
}

}  // namespace

const char* uiTextKey(UiTextId id) {
  const UiTextRow* row = rowFor(id);
  return row ? row->key : "";
}

const wchar_t* uiTextWideFor(UiTextId id, UiLanguage language) {
  const UiTextRow* row = rowFor(id);
  if (!row) return L"";
  return language == UiLanguage::En ? row->en : row->zh;
}

const wchar_t* uiTextWide(UiTextId id) { return uiTextWideFor(id, uiLanguage()); }

const char* uiTextFor(UiTextId id, UiLanguage language) {
  const auto slot = static_cast<std::size_t>(id);
  if (slot >= kUiTextIdCount) return "";
  return utf8Table(language).text[slot].c_str();
}

const char* uiText(UiTextId id) { return uiTextFor(id, uiLanguage()); }

UiLanguage uiLanguage() {
  const int slot = languageSlot().load(std::memory_order_relaxed);
  return slot == static_cast<int>(UiLanguage::En) ? UiLanguage::En : UiLanguage::Zh;
}

void setUiLanguage(UiLanguage language) {
  languageSlot().store(static_cast<int>(language), std::memory_order_relaxed);
}

const char* uiLanguageName(UiLanguage language) {
  return language == UiLanguage::En ? "en" : "zh";
}

bool uiLanguageFromName(std::string_view name, UiLanguage& language) {
  const auto lower = [](char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
  };
  std::string folded;
  folded.reserve(name.size());
  for (const char c : name) folded.push_back(lower(c));
  if (folded == "zh") { language = UiLanguage::Zh; return true; }
  if (folded == "en") { language = UiLanguage::En; return true; }
  return false;
}

}  // namespace tf2::native
