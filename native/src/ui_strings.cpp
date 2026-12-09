#include "ui_strings.h"

#include <Windows.h>

#include <iterator>

namespace tf2::native {

const wchar_t* uiText(UiTextId id) {
  static constexpr const wchar_t* kTable[] = {
    L"文件(&F)",
    L"打开录像…",
    L"确认导入",
    L"退出",

    L"播放(&P)",
    L"播放 / 暂停",
    L"停止",
    L"上一 tick",
    L"下一 tick",
    L"后退 1 秒",
    L"前进 1 秒",
    L"跳到开头",
    L"跳到结尾",
    L"倒放",
    L"减速",
    L"加速",
    L"音量 -",
    L"音量 +",
    L"静音",

    L"视图(&V)",
    L"全屏",
    L"显示 HUD",
    L"HUD 预览",
    L"重置 HUD",
    L"小地图总览",
    L"队伍轮廓（透视）",
    L"分屏视图",
    L"玩家面板",

    L"镜头(&C)",
    L"切换视角（第一 / 第三人称）",
    L"自由飞行",
    L"回到玩家",
    L"重置视角",
    L"保存当前书签",
    L"删除当前书签",

    L"特效(&E)",
    L"玩法特效（治疗束 / 火焰 / Uber）",
    L"投射物轨迹",
    L"弹道拖尾",
    L"玩家饰品",

    L"工具(&T)",
    L"功能设置…",
    L"导入 HUD…",
    L"重置 HUD 布局",
    L"恢复默认按键",

    L"帮助(&H)",
    L"快捷键说明",
    L"空格：第一/第三人称（双击自由视角） | P：播放/暂停 | F11：全屏 | M：小地图 | Shift+H：HUD | Q：透视 | Ctrl+,：设置",

    L"打开",
    L"播放/暂停",
    L"停止",
    L"上帧",
    L"下帧",
    L"倒放",
    L"视角",
    L"回玩家",
    L"小地图",
    L"分屏",
    L"全屏",
    L"设置",

    L"未加载录像",
    L"播放中",
    L"已暂停",
    L"倒放中",
    L"第一人称",
    L"第三人称",
    L"自由视角",
    L"·自由飞行",
    L"特效 开",
    L"特效 关",
    L"F11 全屏 | Ctrl+, 设置",

    L"队伍",
    L"玩家",
    L"兵种",
    L"生命",
    L"RED",
    L"BLU",
    L"未知",
    L"侦察",
    L"士兵",
    L"火兵",
    L"爆破",
    L"重机",
    L"工程",
    L"医生",
    L"狙击",
    L"间谍",
    L"阵亡",

    L"退出全屏 (F11)",
    L"F11 退出全屏 · Tab 选人 · Shift+H 隐藏界面",
    L"击杀",
    L"Uber",
    L"HP",
  };
  static_assert(std::size(kTable) == static_cast<std::size_t>(UiTextId::Count),
    "ui_strings kTable size must match UiTextId::Count");
  const std::size_t index = static_cast<std::size_t>(id);
  if (index >= std::size(kTable)) return L"";
  return kTable[index];
}

std::string uiTextUtf8(UiTextId id) {
  const wchar_t* wide = uiText(id);
  if (!wide || !*wide) return {};
  const int needed = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
  if (needed <= 1) return {};
  std::string utf8(static_cast<std::size_t>(needed - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide, -1, &utf8[0], needed, nullptr, nullptr);
  return utf8;
}

std::wstring formatMenuItemLabel(UiTextId labelId, const std::string& shortcut) {
  std::wstring label(uiText(labelId));
  if (shortcut.empty()) return label;
  label.push_back(L'\t');
  for (const unsigned char ch : shortcut) {
    label.push_back(static_cast<wchar_t>(ch));
  }
  return label;
}

}  // namespace tf2::native
