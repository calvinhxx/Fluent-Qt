#ifndef FLUENT_OKLCH_H
#define FLUENT_OKLCH_H

#include "../compatibility/LibraryExport.h"
#include <QColor>
#include <QString>
#include <QVector>

/**
 * @brief Perceptual OKLCH color math, WCAG 2.1 contrast helpers, and adaptive accent derivation.
 * zh_CN: 提供 OKLCH 感知均匀色彩空间转换、WCAG 2.1 对比度计算及自适应品牌强调色推导。
 */
namespace Oklch {

/**
 * @brief Color represented in perceptual OKLCH coordinates with opacity.
 * zh_CN: 使用 OKLCH 感知坐标与透明度表示的颜色。
 */
struct Color {
    double l = 0.0;     // Perceptual lightness in [0, 1]. zh_CN: 感知明度，范围 [0, 1]。
    double c = 0.0;     // Chroma >= 0. zh_CN: 彩度，>= 0。
    double h = 0.0;     // Hue angle in degrees [0, 360). zh_CN: 色相角，单位度 [0, 360)。
    double alpha = 1.0; // Opacity in [0, 1]. zh_CN: 不透明度，范围 [0, 1]。
};

/**
 * @brief Derived Light or Dark Fluent accent ramp with guaranteed contrast pairs.
 * zh_CN: 为 Light 或 Dark 主题推导的 Fluent 强调色阶与可读性前景配对。
 */
struct AccentRamp {
    QColor accentDefault;     // Primary interactive accent fill. zh_CN: 主交互强调色填充。
    QColor accentSecondary;   // Hover accent fill. zh_CN: 悬停态强调色填充。
    QColor accentTertiary;    // Pressed accent fill. zh_CN: 按下态强调色填充。
    QColor textAccentPrimary; // Accent link text on surface background. zh_CN: 表面背景上的强调色文本链接。
    QColor textOnAccent;      // Foreground text rendered on accent fills. zh_CN: 强调色背景上的前景色。
};

/**
 * @brief Converts a Qt sRGB color into perceptual OKLCH coordinates.
 * zh_CN: 将 Qt sRGB 颜色转换为 OKLCH 感知坐标。
 */
FLUENT_QT_EXPORT Color fromRgb(const QColor& color);

/**
 * @brief Converts OKLCH coordinates back to an in-gamut sRGB QColor while preserving hue and lightness.
 * zh_CN: 将 OKLCH 坐标转换为 sRGB QColor；超出色域时在保持明度和色相的前提下二进制收窄彩度。
 */
FLUENT_QT_EXPORT QColor toRgb(const Color& color);

/**
 * @brief Formats an OKLCH color as CSS Color 4 syntax, e.g. oklch(0.55 0.16 256.3).
 * zh_CN: 将 OKLCH 颜色格式化为 CSS Color 4 字符串（例如 oklch(0.55 0.16 256.3)）。
 */
FLUENT_QT_EXPORT QString toCssString(const Color& color);

/**
 * @brief Parses CSS Color 4 oklch(L C H [/ A]) syntax into OKLCH coordinates.
 * zh_CN: 解析 CSS Color 4 oklch(L C H [/ A]) 语法；无效输入返回 false。
 */
FLUENT_QT_EXPORT bool parseCssString(const QString& text, Color* out);

/**
 * @brief Computes the WCAG 2.1 relative luminance in [0, 1] for an opaque sRGB color.
 * zh_CN: 按 WCAG 2.1 规范计算 sRGB 颜色的相对亮度，范围 [0, 1]。
 */
FLUENT_QT_EXPORT double relativeLuminance(const QColor& color);

/** @brief Composites a translucent color onto an opaque sRGB surface.
 * zh_CN: 将半透明颜色叠加到不透明 sRGB 表面。 */
FLUENT_QT_EXPORT QColor compositeOverOpaque(const QColor& foreground, const QColor& background);

/**
 * @brief Computes the WCAG 2.1 contrast ratio between foreground and background (1.0 to 21.0).
 * Semi-transparent foregrounds are alpha-composited over opaque backgrounds before calculation.
 * zh_CN: 计算前景与背景之间的 WCAG 2.1 对比度（1.0 至 21.0）；半透明前景色会先与背景合成再计算。
 */
FLUENT_QT_EXPORT double contrastRatio(const QColor& foreground, const QColor& background);

/**
 * @brief Selects the candidate foreground color with higher WCAG contrast on @p background.
 * zh_CN: 在给定背景上选择 WCAG 对比度更高的候选前景色（默认黑/白）。
 */
FLUENT_QT_EXPORT QColor accessibleForeground(const QColor& background,
    const QColor& darkCandidate = QColor(Qt::black),
    const QColor& lightCandidate = QColor(Qt::white));

/**
 * @brief Adjusts OKLCH lightness at constant hue until @p seed reaches @p minContrast against @p background.
 * zh_CN: 在保持色相不变的前提下调整 OKLCH 明度，使前景色对背景至少达到指定 WCAG 对比度。
 */
FLUENT_QT_EXPORT QColor adjustLightnessForContrast(const QColor& seed,
    const QColor& background,
    double minContrast = 4.5,
    bool preferLighter = false);

/**
 * @brief Derives a Fluent accent ramp for Light or Dark mode from one brand seed color.
 * zh_CN: 根据单个品牌种子色推导 Light 或 Dark 模式下的完整 Fluent 强调色阶与文本对比色。
 */
FLUENT_QT_EXPORT AccentRamp deriveAccentRamp(const QColor& seed,
    bool dark,
    const QColor& surfaceBackground = QColor(),
    const QColor& canvasBackground = QColor());

/**
 * @brief Generates a perceptually uniform @p steps tonal palette (lightest to darkest) from @p seed.
 * zh_CN: 基于 @p seed 生成从浅到深的感知均匀 @p steps 阶色调色板。
 */
FLUENT_QT_EXPORT QVector<QColor> generateTonalScale(const QColor& seed, int steps = 11);

} // namespace Oklch

#endif // FLUENT_OKLCH_H
