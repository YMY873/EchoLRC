// EchoLRC 桌面端界面语言/主题/统一调色板
#pragma once

#include <QColor>
#include <QPalette>
#include <QString>

class QSettings;

namespace ui {

// 应用设置（组织/应用名 lymemm/EchoLRC）。测试时设置 ECHOLRC_UI_SETTINGS_INI 可重定向到隔离的 ini 文件。
QSettings *appSettings();

// 界面语言：false = 简体中文（源语言），true = English
bool english();
void setEnglish(bool english);

// 外观主题：true = 深色，false = 浅色
bool dark();
void setDark(bool dark);

// 以简体中文原文为 key 查表翻译；缺英文条目时回退中文原文。
QString tr(const char *zhSource);

// 语义化配色（供 QSS 与自绘控件共用，保证顶栏/工作区/时间轴配色一致）
enum class Tone {
    Window, Panel, PanelAlt, Border, BorderStrong, Text, TextMuted, TextFaint,
    Accent, AccentHover, AccentPressed, Hover, Selection, InputBg, InputBorder,
    ItemHover, StatusBg, TooltipBg, SuccessBg, SuccessText, PillBg, PillText, PillBorder,
    Danger, DisabledBg, DisabledText, DisabledBorder, ScrollHandle, White,
    TimelineTop, TimelineBottom, TimelineBorder, TimelineRuler, TimelineEmptyText,
    SegNormalA, SegNormalB, SegHoverA, SegHoverB, SegSelectedA, SegSelectedB, SegText, SegSelectedText, SegBorder,
    PrimaryDisabledBg, PrimaryDisabledText, CheckIndicatorBg, CheckIndicatorBorder
};
QColor color(Tone tone);
QPalette palette();

// 返回按当前主题展开的完整 QSS（应用级），切换主题时重新设置到 qApp。
QString styleSheet();

}  // namespace ui
