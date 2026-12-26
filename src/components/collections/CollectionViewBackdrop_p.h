#pragma once

#include <QAbstractItemView>
#include <QLabel>
#include <QPainter>
#include <QPalette>
#include <algorithm>

#include "components/foundation/FluentElement.h"

#include "components/windowing/WindowBackdrop.h"

namespace fluent::collections::detail {

inline QColor blendOpaque(const QColor& a, const QColor& b, qreal weightB)
{
    const qreal w = std::clamp(weightB, 0.0, 1.0);
    return QColor(qRound((a.redF() + (b.redF() - a.redF()) * w) * 255.0),
        qRound((a.greenF() + (b.greenF() - a.greenF()) * w) * 255.0),
        qRound((a.blueF() + (b.blueF() - a.blueF()) * w) * 255.0));
}

inline QColor alternateRowBackground(const FluentElement::Colors& colors)
{
    if (colors.bgLayer == colors.bgLayerAlt)
        return colors.bgLayer;
    // Light mode stripes softly toward bgCanvas; dark mode steps subtly above bgLayer without reaching selection tint.
    if (colors.bgLayer.lightness() > colors.bgLayerAlt.lightness())
        return blendOpaque(colors.bgLayerAlt, colors.bgCanvas, 0.4);
    return blendOpaque(colors.bgLayer, colors.bgLayerAlt, 0.35);
}

inline QColor alternateRowStripe(const FluentElement::Colors& colors, bool backgroundVisible)
{
    if (backgroundVisible)
        return alternateRowBackground(colors);
    if (colors.bgLayer == colors.bgLayerAlt)
        return QColor(Qt::transparent);
    return colors.subtleTertiary;
}

inline bool preservesParentSurface(const QAbstractItemView* view)
{
    return view
        && (view->property("fluentPreserveParentSurface").toBool()
            || (view->viewport() && view->viewport()->property("fluentPreserveParentSurface").toBool()));
}

inline bool shouldClearCompositedViewport(const QAbstractItemView* view)
{
    const QWidget* hostWindow = view ? view->window() : nullptr;
    return view && !preservesParentSurface(view) && hostWindow
        && hostWindow->testAttribute(Qt::WA_TranslucentBackground)
        && windowing::windowBackdropRequiresTransparentClear(hostWindow);
}

// Clear stale pixels only on composited backdrops. A translucent window flag alone
// does not imply an alpha surface. Keep the placeholder out of Source composition.
// zh_CN: 只有合成背景才需要透明清底。占位文本不能沿用清底的 Source 合成模式。
template <typename View>
void paintCollectionBackdrop(const View& view, const FluentElement::Colors& colors, const QString& placeholder)
{
    auto* viewport = view.viewport();
    if (view.backgroundVisible()) {
        QPainter painter(viewport);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(viewport->rect(), colors.bgLayer);
    } else if (shouldClearCompositedViewport(&view)) {
        QPainter painter(viewport);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(viewport->rect(), Qt::transparent);
    }

    if (placeholder.isEmpty() || (view.model() && view.model()->rowCount() != 0))
        return;

    QPainter painter(viewport);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(colors.textTertiary);
    painter.setFont(view.themeFont(view.fontRole()).toQFont());
    painter.drawText(viewport->rect(), Qt::AlignCenter, placeholder);
}

template <typename View>
void applyCollectionPalette(View& view,
    const FluentElement::Colors& colors,
    bool refreshFonts,
    const QColor& highlight = Qt::transparent)
{
    QPalette palette = view.palette();
    palette.setColor(QPalette::Base, Qt::transparent);
    palette.setColor(QPalette::Window, Qt::transparent);
    palette.setColor(QPalette::Active, QPalette::Highlight, highlight);
    palette.setColor(QPalette::Inactive, QPalette::Highlight, highlight);
    palette.setColor(QPalette::Disabled, QPalette::Highlight, Qt::transparent);
    for (const auto role : {QPalette::Text, QPalette::HighlightedText}) {
        palette.setColor(QPalette::Active, role, colors.textPrimary);
        palette.setColor(QPalette::Inactive, role, colors.textPrimary);
        palette.setColor(QPalette::Disabled, role, colors.textDisabled);
    }
    view.setPalette(palette);

    if (refreshFonts)
        view.setFont(view.themeFont(view.fontRole()).toQFont());

    if (auto* viewport = view.viewport()) {
        viewport->setAutoFillBackground(false);
        QPalette background = viewport->palette();
        background.setColor(QPalette::Base, Qt::transparent);
        background.setColor(QPalette::Window, Qt::transparent);
        viewport->setPalette(background);
    }
}

// Only view-owned labels get a local stylesheet, so an ancestor's style cannot override their text.
inline void styleCollectionLabel(QLabel* label,
    const FluentElement& theme,
    const QColor& color,
    Typography::FontRole role,
    bool refreshFonts)
{
    if (!label)
        return;
    if (refreshFonts)
        label->setFont(theme.themeFont(role).toQFont());
    const QString style =
        QStringLiteral("color: rgba(%1, %2, %3, %4); background: transparent;")
            .arg(color.red())
            .arg(color.green())
            .arg(color.blue())
            .arg(color.alpha());
    if (label->styleSheet() != style)
        label->setStyleSheet(style);
}

} // namespace fluent::collections::detail
