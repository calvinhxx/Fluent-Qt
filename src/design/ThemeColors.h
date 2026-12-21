#ifndef THEMECOLORS_H
#define THEMECOLORS_H

#include "../compatibility/LibraryExport.h"
#include <QColor>
#include <vector>

/**
 * @brief Defines Fluent color tokens for Light, Dark, and Contrast themes.
 * Key accents are #005FB8 (Light) and #60CDFF (Dark); System tokens pair foreground and background colors for Critical, Caution, Informational, and Success states.
 * zh_CN: 定义 Light、Dark 和 Contrast 主题下的 Fluent 颜色 token。主强调色为 Light #005FB8、Dark #60CDFF，System 分组包含 Critical、Caution、Informational 和 Success 的前景/背景配色。
 */
namespace ThemeColors {

// Light theme tokens.
// zh_CN: Light 主题 token。
namespace Light {

// --- Fill Colors ---
namespace Fill {
// Accent colors measured from Figma.
// zh_CN: 从 Figma 实测的强调色。
extern FLUENT_QT_EXPORT const QColor AccentDefault;
extern FLUENT_QT_EXPORT const QColor AccentSecondary;
extern FLUENT_QT_EXPORT const QColor AccentTertiary;
extern FLUENT_QT_EXPORT const QColor AccentDisabled;

// Control background fills.
// zh_CN: 控件背景填充色。
extern FLUENT_QT_EXPORT const QColor ControlDefault;
extern FLUENT_QT_EXPORT const QColor ControlSecondary;
extern FLUENT_QT_EXPORT const QColor ControlTertiary;
extern FLUENT_QT_EXPORT const QColor ControlDisabled;

// Alternate control fills.
// zh_CN: 交替控件背景填充色。
extern FLUENT_QT_EXPORT const QColor ControlAltTransparent;
extern FLUENT_QT_EXPORT const QColor ControlAltSecondary;
extern FLUENT_QT_EXPORT const QColor ControlAltTertiary;
extern FLUENT_QT_EXPORT const QColor ControlAltQuarternary;

// Subtle hover/pressed fills.
// zh_CN: 轻量 hover/pressed 填充色。
extern FLUENT_QT_EXPORT const QColor SubtleTransparent;
extern FLUENT_QT_EXPORT const QColor SubtleSecondary;
extern FLUENT_QT_EXPORT const QColor SubtleTertiary;
extern FLUENT_QT_EXPORT const QColor SubtleDisabled;
} // namespace Fill

// --- Stroke Colors ---
namespace Stroke {
extern FLUENT_QT_EXPORT const QColor ControlDefault;
extern FLUENT_QT_EXPORT const QColor ControlSecondary;
extern FLUENT_QT_EXPORT const QColor ControlStrong;
extern FLUENT_QT_EXPORT const QColor ControlOnImage;
extern FLUENT_QT_EXPORT const QColor CardDefault;
extern FLUENT_QT_EXPORT const QColor DividerDefault;
extern FLUENT_QT_EXPORT const QColor SurfaceDefault;
extern FLUENT_QT_EXPORT const QColor FocusOuter;
extern FLUENT_QT_EXPORT const QColor FocusInner;
} // namespace Stroke

// --- Text Colors ---
namespace Text {
extern FLUENT_QT_EXPORT const QColor Primary;
extern FLUENT_QT_EXPORT const QColor Secondary;
extern FLUENT_QT_EXPORT const QColor Tertiary;
extern FLUENT_QT_EXPORT const QColor Disabled;
extern FLUENT_QT_EXPORT const QColor OnAccentPrimary;
extern FLUENT_QT_EXPORT const QColor OnAccentSecondary;
extern FLUENT_QT_EXPORT const QColor OnAccentTertiary;
extern FLUENT_QT_EXPORT const QColor OnAccentDisabled;
// Accent foreground measured from Figma; used for text links on neutral backgrounds.
// zh_CN: 从 Figma 实测的强调色前景，用于中性背景上的文本链接。
extern FLUENT_QT_EXPORT const QColor AccentPrimary;
} // namespace Text

// --- System / Semantic Colors ---
// zh_CN: 系统/状态色。
namespace System {
extern FLUENT_QT_EXPORT const QColor Critical;
extern FLUENT_QT_EXPORT const QColor CriticalBackground;
// Remaining status colors follow WinUI references when not exported by the current Figma node.
// zh_CN: 当前 Figma node 未导出的状态色参考 WinUI。
extern FLUENT_QT_EXPORT const QColor Caution;
extern FLUENT_QT_EXPORT const QColor CautionBackground;
extern FLUENT_QT_EXPORT const QColor Informational;
extern FLUENT_QT_EXPORT const QColor InfoBackground;
extern FLUENT_QT_EXPORT const QColor Success;
extern FLUENT_QT_EXPORT const QColor SuccessBackground;
} // namespace System

// --- Backgrounds ---
extern FLUENT_QT_EXPORT const QColor BackgroundCanvas;
extern FLUENT_QT_EXPORT const QColor BackgroundLayer;
extern FLUENT_QT_EXPORT const QColor BackgroundLayerAlt;
extern FLUENT_QT_EXPORT const QColor BackgroundLayerOverlay;
extern FLUENT_QT_EXPORT const QColor BackgroundSolid;

// --- Neutral Palette ---
// zh_CN: 中性灰阶。
extern FLUENT_QT_EXPORT const QColor Grey10;
extern FLUENT_QT_EXPORT const QColor Grey20;
extern FLUENT_QT_EXPORT const QColor Grey30;
extern FLUENT_QT_EXPORT const QColor Grey40;
extern FLUENT_QT_EXPORT const QColor Grey50;
extern FLUENT_QT_EXPORT const QColor Grey60;
extern FLUENT_QT_EXPORT const QColor Grey80;
extern FLUENT_QT_EXPORT const QColor Grey90;
extern FLUENT_QT_EXPORT const QColor Grey100;
extern FLUENT_QT_EXPORT const QColor Grey110;
extern FLUENT_QT_EXPORT const QColor Grey120;
extern FLUENT_QT_EXPORT const QColor Grey130;
extern FLUENT_QT_EXPORT const QColor Grey140;
extern FLUENT_QT_EXPORT const QColor Grey150;
extern FLUENT_QT_EXPORT const QColor Grey160;
extern FLUENT_QT_EXPORT const QColor Grey170;
extern FLUENT_QT_EXPORT const QColor Grey180;
extern FLUENT_QT_EXPORT const QColor Grey190;
extern FLUENT_QT_EXPORT const QColor Grey200;

// --- Chart Colors ---
// zh_CN: Guidance & Charts 页面使用的图表色。
extern FLUENT_QT_EXPORT const std::vector<QColor> Charts;
} // namespace Light

// Dark theme tokens.
// zh_CN: Dark 主题 token。
namespace Dark {

// --- Fill Colors ---
namespace Fill {
extern FLUENT_QT_EXPORT const QColor AccentDefault;
extern FLUENT_QT_EXPORT const QColor AccentSecondary;
extern FLUENT_QT_EXPORT const QColor AccentTertiary;
extern FLUENT_QT_EXPORT const QColor AccentDisabled;

extern FLUENT_QT_EXPORT const QColor ControlDefault;
extern FLUENT_QT_EXPORT const QColor ControlSecondary;
extern FLUENT_QT_EXPORT const QColor ControlTertiary;
extern FLUENT_QT_EXPORT const QColor ControlDisabled;

extern FLUENT_QT_EXPORT const QColor ControlAltTransparent;
extern FLUENT_QT_EXPORT const QColor ControlAltSecondary;
extern FLUENT_QT_EXPORT const QColor ControlAltTertiary;
extern FLUENT_QT_EXPORT const QColor ControlAltQuarternary;

extern FLUENT_QT_EXPORT const QColor SubtleTransparent;
extern FLUENT_QT_EXPORT const QColor SubtleSecondary;
extern FLUENT_QT_EXPORT const QColor SubtleTertiary;
extern FLUENT_QT_EXPORT const QColor SubtleDisabled;
} // namespace Fill

// --- Stroke Colors ---
namespace Stroke {
extern FLUENT_QT_EXPORT const QColor ControlDefault;
extern FLUENT_QT_EXPORT const QColor ControlSecondary;
extern FLUENT_QT_EXPORT const QColor ControlStrong;
extern FLUENT_QT_EXPORT const QColor ControlOnImage;
extern FLUENT_QT_EXPORT const QColor CardDefault;
extern FLUENT_QT_EXPORT const QColor DividerDefault;
extern FLUENT_QT_EXPORT const QColor SurfaceDefault;
extern FLUENT_QT_EXPORT const QColor FocusOuter;
extern FLUENT_QT_EXPORT const QColor FocusInner;
} // namespace Stroke

// --- Text Colors ---
namespace Text {
extern FLUENT_QT_EXPORT const QColor Primary;
extern FLUENT_QT_EXPORT const QColor Secondary;
extern FLUENT_QT_EXPORT const QColor Tertiary;
extern FLUENT_QT_EXPORT const QColor Disabled;
extern FLUENT_QT_EXPORT const QColor OnAccentPrimary;
extern FLUENT_QT_EXPORT const QColor OnAccentSecondary;
extern FLUENT_QT_EXPORT const QColor OnAccentTertiary;
extern FLUENT_QT_EXPORT const QColor OnAccentDisabled;
// Dark-theme accent foreground measured from Figma.
// zh_CN: 从 Figma 实测的 Dark 主题强调色前景。
extern FLUENT_QT_EXPORT const QColor AccentPrimary;
} // namespace Text

// --- System / Semantic Colors ---
// zh_CN: 系统/语义色。
namespace System {
extern FLUENT_QT_EXPORT const QColor Critical;
extern FLUENT_QT_EXPORT const QColor CriticalBackground;
extern FLUENT_QT_EXPORT const QColor Caution;
extern FLUENT_QT_EXPORT const QColor CautionBackground;
extern FLUENT_QT_EXPORT const QColor Informational;
extern FLUENT_QT_EXPORT const QColor InfoBackground;
extern FLUENT_QT_EXPORT const QColor Success;
extern FLUENT_QT_EXPORT const QColor SuccessBackground;
} // namespace System

// --- Backgrounds ---
// zh_CN: 背景色；Canvas 基础值来自 Figma #202020。
extern FLUENT_QT_EXPORT const QColor BackgroundCanvas;
extern FLUENT_QT_EXPORT const QColor BackgroundLayer;
extern FLUENT_QT_EXPORT const QColor BackgroundLayerAlt;
extern FLUENT_QT_EXPORT const QColor BackgroundLayerOverlay;
extern FLUENT_QT_EXPORT const QColor BackgroundSolid;

// --- Neutral Palette ---
// zh_CN: 中性灰阶；Dark 下灰阶方向反转。
extern FLUENT_QT_EXPORT const QColor Grey10;
extern FLUENT_QT_EXPORT const QColor Grey20;
extern FLUENT_QT_EXPORT const QColor Grey30;
extern FLUENT_QT_EXPORT const QColor Grey40;
extern FLUENT_QT_EXPORT const QColor Grey50;
extern FLUENT_QT_EXPORT const QColor Grey60;
extern FLUENT_QT_EXPORT const QColor Grey90;
extern FLUENT_QT_EXPORT const QColor Grey130;
extern FLUENT_QT_EXPORT const QColor Grey160;
extern FLUENT_QT_EXPORT const QColor Grey190;

// --- Chart Colors ---
// zh_CN: 图表色。
extern FLUENT_QT_EXPORT const std::vector<QColor> Charts;
} // namespace Dark

// Deterministic cross-platform high-contrast palette based on the third Figma
// color-style group (does not import native OS system-color brushes).
// zh_CN: 基于 Figma 第三组颜色样式的跨平台高对比度调色板（不读取原生系统对比色画刷）。
namespace Contrast {

namespace Fill {
extern FLUENT_QT_EXPORT const QColor AccentDefault;
extern FLUENT_QT_EXPORT const QColor AccentSecondary;
extern FLUENT_QT_EXPORT const QColor AccentTertiary;
extern FLUENT_QT_EXPORT const QColor AccentDisabled;
extern FLUENT_QT_EXPORT const QColor AccentSelected;
extern FLUENT_QT_EXPORT const QColor ControlDefault;
extern FLUENT_QT_EXPORT const QColor ControlSecondary;
extern FLUENT_QT_EXPORT const QColor ControlTertiary;
extern FLUENT_QT_EXPORT const QColor ControlDisabled;
extern FLUENT_QT_EXPORT const QColor ControlAltSecondary;
extern FLUENT_QT_EXPORT const QColor ControlAltTertiary;
extern FLUENT_QT_EXPORT const QColor SubtleTransparent;
extern FLUENT_QT_EXPORT const QColor SubtleSecondary;
extern FLUENT_QT_EXPORT const QColor SubtleTertiary;
extern FLUENT_QT_EXPORT const QColor ControlFocus;
extern FLUENT_QT_EXPORT const QColor ButtonText;
} // namespace Fill

namespace Stroke {
extern FLUENT_QT_EXPORT const QColor ControlDefault;
extern FLUENT_QT_EXPORT const QColor ControlSecondary;
extern FLUENT_QT_EXPORT const QColor ControlStrong;
extern FLUENT_QT_EXPORT const QColor CardDefault;
extern FLUENT_QT_EXPORT const QColor DividerDefault;
extern FLUENT_QT_EXPORT const QColor SurfaceDefault;
extern FLUENT_QT_EXPORT const QColor FocusOuter;
extern FLUENT_QT_EXPORT const QColor FocusInner;
extern FLUENT_QT_EXPORT const QColor ControlFocused;
extern FLUENT_QT_EXPORT const QColor ButtonBorder;
} // namespace Stroke

namespace Text {
extern FLUENT_QT_EXPORT const QColor Primary;
extern FLUENT_QT_EXPORT const QColor Secondary;
extern FLUENT_QT_EXPORT const QColor Tertiary;
extern FLUENT_QT_EXPORT const QColor Disabled;
extern FLUENT_QT_EXPORT const QColor OnAccent;
extern FLUENT_QT_EXPORT const QColor AccentPrimary;
extern FLUENT_QT_EXPORT const QColor Hyperlink;
} // namespace Text

namespace System {
extern FLUENT_QT_EXPORT const QColor Critical;
extern FLUENT_QT_EXPORT const QColor CriticalBackground;
extern FLUENT_QT_EXPORT const QColor Caution;
extern FLUENT_QT_EXPORT const QColor CautionBackground;
extern FLUENT_QT_EXPORT const QColor Informational;
extern FLUENT_QT_EXPORT const QColor InfoBackground;
extern FLUENT_QT_EXPORT const QColor Success;
extern FLUENT_QT_EXPORT const QColor SuccessBackground;
} // namespace System

extern FLUENT_QT_EXPORT const QColor BackgroundCanvas;
extern FLUENT_QT_EXPORT const QColor BackgroundLayer;
extern FLUENT_QT_EXPORT const QColor BackgroundLayerAlt;
extern FLUENT_QT_EXPORT const QColor BackgroundLayerOverlay;
extern FLUENT_QT_EXPORT const QColor BackgroundSolid;

extern FLUENT_QT_EXPORT const QColor Grey10;
extern FLUENT_QT_EXPORT const QColor Grey20;
extern FLUENT_QT_EXPORT const QColor Grey30;
extern FLUENT_QT_EXPORT const QColor Grey40;
extern FLUENT_QT_EXPORT const QColor Grey50;
extern FLUENT_QT_EXPORT const QColor Grey60;
extern FLUENT_QT_EXPORT const QColor Grey90;
extern FLUENT_QT_EXPORT const QColor Grey130;
extern FLUENT_QT_EXPORT const QColor Grey160;
extern FLUENT_QT_EXPORT const QColor Grey190;

extern FLUENT_QT_EXPORT const std::vector<QColor> Charts;
} // namespace Contrast
} // namespace ThemeColors

#endif // THEMECOLORS_H
