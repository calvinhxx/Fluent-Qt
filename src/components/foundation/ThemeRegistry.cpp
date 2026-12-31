#include "components/foundation/ThemeRegistry.h"

#include <QFontDatabase>

#include "design/CornerRadius.h"
#include "design/ThemeColors.h"

namespace fluent {
namespace {

using Colors = FluentElement::Colors;
struct DefaultColor {
    QColor Colors::* member;
    const QColor& light;
    const QColor& dark;
    const QColor& contrast;
};

// Seeding and change detection must cover the same fields. The user override
// allowlist in ThemeColorFields_p.h is intentionally narrower.
// zh_CN: 默认值和变化检测共用字段映射。允许用户覆盖的字段另由 ThemeColorFields_p.h 限定。
#define FLUENT_QT_DEFAULT_COLOR(field, token)                                                                          \
    {&Colors::field, ThemeColors::Light::token, ThemeColors::Dark::token, ThemeColors::Contrast::token}
constexpr DefaultColor kDefaultColors[] = {
    FLUENT_QT_DEFAULT_COLOR(accentDefault, Fill::AccentDefault),
    FLUENT_QT_DEFAULT_COLOR(accentSecondary, Fill::AccentSecondary),
    FLUENT_QT_DEFAULT_COLOR(accentTertiary, Fill::AccentTertiary),
    FLUENT_QT_DEFAULT_COLOR(accentDisabled, Fill::AccentDisabled),
    FLUENT_QT_DEFAULT_COLOR(controlDefault, Fill::ControlDefault),
    FLUENT_QT_DEFAULT_COLOR(controlSecondary, Fill::ControlSecondary),
    FLUENT_QT_DEFAULT_COLOR(controlTertiary, Fill::ControlTertiary),
    FLUENT_QT_DEFAULT_COLOR(controlDisabled, Fill::ControlDisabled),
    FLUENT_QT_DEFAULT_COLOR(controlAltSecondary, Fill::ControlAltSecondary),
    FLUENT_QT_DEFAULT_COLOR(controlAltTertiary, Fill::ControlAltTertiary),
    FLUENT_QT_DEFAULT_COLOR(subtleTransparent, Fill::SubtleTransparent),
    FLUENT_QT_DEFAULT_COLOR(subtleSecondary, Fill::SubtleSecondary),
    FLUENT_QT_DEFAULT_COLOR(subtleTertiary, Fill::SubtleTertiary),
    FLUENT_QT_DEFAULT_COLOR(strokeDefault, Stroke::ControlDefault),
    FLUENT_QT_DEFAULT_COLOR(strokeSecondary, Stroke::ControlSecondary),
    FLUENT_QT_DEFAULT_COLOR(strokeStrong, Stroke::ControlStrong),
    FLUENT_QT_DEFAULT_COLOR(strokeCard, Stroke::CardDefault),
    FLUENT_QT_DEFAULT_COLOR(strokeDivider, Stroke::DividerDefault),
    FLUENT_QT_DEFAULT_COLOR(strokeSurface, Stroke::SurfaceDefault),
    FLUENT_QT_DEFAULT_COLOR(strokeFocusOuter, Stroke::FocusOuter),
    FLUENT_QT_DEFAULT_COLOR(strokeFocusInner, Stroke::FocusInner),
    FLUENT_QT_DEFAULT_COLOR(textPrimary, Text::Primary),
    FLUENT_QT_DEFAULT_COLOR(textSecondary, Text::Secondary),
    FLUENT_QT_DEFAULT_COLOR(textTertiary, Text::Tertiary),
    FLUENT_QT_DEFAULT_COLOR(textDisabled, Text::Disabled),
    {&Colors::textOnAccent, ThemeColors::Light::Text::OnAccentPrimary, ThemeColors::Dark::Text::OnAccentPrimary,
        ThemeColors::Contrast::Text::OnAccent},
    FLUENT_QT_DEFAULT_COLOR(textAccentPrimary, Text::AccentPrimary),
    FLUENT_QT_DEFAULT_COLOR(bgCanvas, BackgroundCanvas),
    FLUENT_QT_DEFAULT_COLOR(bgLayer, BackgroundLayer),
    FLUENT_QT_DEFAULT_COLOR(bgLayerAlt, BackgroundLayerAlt),
    FLUENT_QT_DEFAULT_COLOR(bgSolid, BackgroundSolid),
    FLUENT_QT_DEFAULT_COLOR(grey10, Grey10),
    FLUENT_QT_DEFAULT_COLOR(grey20, Grey20),
    FLUENT_QT_DEFAULT_COLOR(grey30, Grey30),
    FLUENT_QT_DEFAULT_COLOR(grey40, Grey40),
    FLUENT_QT_DEFAULT_COLOR(grey50, Grey50),
    FLUENT_QT_DEFAULT_COLOR(grey60, Grey60),
    FLUENT_QT_DEFAULT_COLOR(grey90, Grey90),
    FLUENT_QT_DEFAULT_COLOR(grey130, Grey130),
    FLUENT_QT_DEFAULT_COLOR(grey160, Grey160),
    FLUENT_QT_DEFAULT_COLOR(grey190, Grey190),
    FLUENT_QT_DEFAULT_COLOR(systemCritical, System::Critical),
    FLUENT_QT_DEFAULT_COLOR(systemCriticalBg, System::CriticalBackground),
    FLUENT_QT_DEFAULT_COLOR(systemCaution, System::Caution),
    FLUENT_QT_DEFAULT_COLOR(systemCautionBg, System::CautionBackground),
    FLUENT_QT_DEFAULT_COLOR(systemInfo, System::Informational),
    FLUENT_QT_DEFAULT_COLOR(systemInfoBg, System::InfoBackground),
    FLUENT_QT_DEFAULT_COLOR(systemSuccess, System::Success),
    FLUENT_QT_DEFAULT_COLOR(systemSuccessBg, System::SuccessBackground),
    FLUENT_QT_DEFAULT_COLOR(bgLayerOverlay, BackgroundLayerOverlay),
};
#undef FLUENT_QT_DEFAULT_COLOR

bool colorsEqual(const Colors& lhs, const Colors& rhs)
{
    for (const auto& color : kDefaultColors) {
        if (lhs.*color.member != rhs.*color.member)
            return false;
    }
    return lhs.charts == rhs.charts;
}

bool snapshotsEqual(const ThemeRegistry::Snapshot& lhs, const ThemeRegistry::Snapshot& rhs)
{
    return colorsEqual(lhs.lightColors, rhs.lightColors) && colorsEqual(lhs.darkColors, rhs.darkColors)
        && lhs.radius.none == rhs.radius.none && lhs.radius.control == rhs.radius.control
        && lhs.radius.overlay == rhs.radius.overlay && lhs.fontFamilyOverride == rhs.fontFamilyOverride
        && qFuzzyCompare(lhs.fontScale, rhs.fontScale);
}

bool extendedSnapshotsEqual(const ThemeRegistry::ExtendedSnapshot& lhs, const ThemeRegistry::ExtendedSnapshot& rhs)
{
    return snapshotsEqual(lhs.base, rhs.base) && colorsEqual(lhs.contrastColors, rhs.contrastColors);
}

bool snapshotIsValid(const ThemeRegistry::Snapshot& snapshot)
{
    return snapshot.radius.none >= 0 && snapshot.radius.control >= 0 && snapshot.radius.overlay >= 0
        && snapshot.fontScale > 0.0 && qIsFinite(snapshot.fontScale);
}

} // namespace

ThemeRegistry& ThemeRegistry::instance()
{
    static ThemeRegistry registry;
    return registry;
}

ThemeRegistry::ThemeRegistry()
{
    seedDefaults();
}

ThemeRegistry::ThemeRegistry(UninitializedTag) {}

ThemeRegistry::Snapshot ThemeRegistry::snapshot() const
{
    Snapshot result;
    result.lightColors = m_light;
    result.darkColors = m_dark;
    result.radius = radius();
    result.fontFamilyOverride = m_fontFamily;
    result.fontScale = m_fontScale;
    return result;
}

ThemeRegistry::ExtendedSnapshot ThemeRegistry::extendedSnapshot() const
{
    return {snapshot(), m_contrast};
}

ThemeRegistry::Snapshot ThemeRegistry::defaultSnapshot()
{
    ThemeRegistry defaults(UninitializedTag{});
    defaults.seedDefaults();
    return defaults.snapshot();
}

ThemeRegistry::ExtendedSnapshot ThemeRegistry::defaultExtendedSnapshot()
{
    ThemeRegistry defaults(UninitializedTag{});
    defaults.seedDefaults();
    return defaults.extendedSnapshot();
}

FluentElement::FontStyle ThemeRegistry::resolvedFontStyle(Typography::FontRole role) const
{
    const Typography::FontStyle& base = Typography::fontStyle(role);
    const QString family = m_fontFamily.isEmpty() ? base.family : m_fontFamily;
    const QString styleName = m_fontFamily.isEmpty() ? base.styleName : QString();
    return {family, styleName, qRound(base.size * m_fontScale), base.weight, qRound(base.lineHeight * m_fontScale)};
}

const FluentElement::Colors& ThemeRegistry::colors(FluentElement::Theme theme) const
{
    switch (theme) {
    case FluentElement::Light:
        return m_light;
    case FluentElement::Dark:
        return m_dark;
    case FluentElement::HighContrast:
        return m_contrast;
    }
    return m_light;
}

bool ThemeRegistry::applySnapshot(const Snapshot& next)
{
    if (!snapshotIsValid(next) || snapshotsEqual(snapshot(), next))
        return false;

    m_light = next.lightColors;
    m_dark = next.darkColors;
    m_radiusNone = next.radius.none;
    m_radiusControl = next.radius.control;
    m_radiusOverlay = next.radius.overlay;
    m_fontFamily = next.fontFamilyOverride;
    m_fontScale = next.fontScale;
    ++m_revision;

    FluentElement::refreshTheme();
    return true;
}

bool ThemeRegistry::applyExtendedSnapshot(const ExtendedSnapshot& next)
{
    if (!snapshotIsValid(next.base) || extendedSnapshotsEqual(extendedSnapshot(), next))
        return false;

    m_light = next.base.lightColors;
    m_dark = next.base.darkColors;
    m_contrast = next.contrastColors;
    m_radiusNone = next.base.radius.none;
    m_radiusControl = next.base.radius.control;
    m_radiusOverlay = next.base.radius.overlay;
    m_fontFamily = next.base.fontFamilyOverride;
    m_fontScale = next.base.fontScale;
    ++m_revision;

    FluentElement::refreshTheme();
    return true;
}

void ThemeRegistry::seedDefaults()
{
    for (const auto& color : kDefaultColors) {
        m_light.*color.member = color.light;
        m_dark.*color.member = color.dark;
        m_contrast.*color.member = color.contrast;
    }

    const auto charts = [](const std::vector<QColor>& tokens) { return QList<QColor>(tokens.begin(), tokens.end()); };
    m_light.charts = charts(ThemeColors::Light::Charts);
    m_dark.charts = charts(ThemeColors::Dark::Charts);
    m_contrast.charts = charts(ThemeColors::Contrast::Charts);
    m_radiusNone = ::CornerRadius::None;
    m_radiusControl = ::CornerRadius::Control;
    m_radiusOverlay = ::CornerRadius::Overlay;
    m_fontFamily.clear();
    m_fontScale = 1.0;
}

void ThemeRegistry::setColors(bool dark, const FluentElement::Colors& colors)
{
    setColors(dark ? FluentElement::Dark : FluentElement::Light, colors);
}

void ThemeRegistry::setColors(FluentElement::Theme theme, const FluentElement::Colors& colors)
{
    ExtendedSnapshot next = extendedSnapshot();
    switch (theme) {
    case FluentElement::Light:
        next.base.lightColors = colors;
        break;
    case FluentElement::Dark:
        next.base.darkColors = colors;
        break;
    case FluentElement::HighContrast:
        next.contrastColors = colors;
        break;
    }
    applyExtendedSnapshot(next);
}

void ThemeRegistry::setRadius(int none, int control, int overlay)
{
    Snapshot next = snapshot();
    next.radius = {none, control, overlay};
    applySnapshot(next);
}

void ThemeRegistry::setFontFamilyOverride(const QString& family)
{
    Snapshot next = snapshot();
    next.fontFamilyOverride = family;
    applySnapshot(next);
}

QString ThemeRegistry::codeFontFamilyOverride() const
{
    return m_codeFontFamily;
}

void ThemeRegistry::setCodeFontFamilyOverride(const QString& family)
{
    const auto trimmed = family.trimmed();
    if (m_codeFontFamily == trimmed)
        return;
    m_codeFontFamily = trimmed;
    ++m_revision;
    FluentElement::refreshTheme();
}

QFont ThemeRegistry::resolvedCodeFont(int basePixelSize) const
{
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    if (!m_codeFontFamily.isEmpty()) {
        font.setFamily(m_codeFontFamily);
        font.setStyleName(QString());
        font.setStyleHint(QFont::Monospace);
    } else if (font.family().isEmpty()) {
        font.setFamily(QStringLiteral("Consolas"));
    }
    font.setPixelSize(qMax(1, qRound(basePixelSize * m_fontScale)));
    return font;
}

void ThemeRegistry::setFontScale(qreal scale)
{
    Snapshot next = snapshot();
    next.fontScale = scale;
    applySnapshot(next);
}

void ThemeRegistry::resetToDefaults()
{
    const bool codeFontChanged = !m_codeFontFamily.isEmpty();
    m_codeFontFamily.clear();
    if (!applyExtendedSnapshot(defaultExtendedSnapshot()) && codeFontChanged) {
        ++m_revision;
        FluentElement::refreshTheme();
    }
}

} // namespace fluent
