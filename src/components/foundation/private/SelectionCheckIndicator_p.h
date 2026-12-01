#pragma once

#include <QPainter>
#include "components/foundation/FluentElement.h"
#include "design/Typography.h"

namespace fluent::detail {

// Shared check indicator painter for model-backed views without per-row widgets.
inline void paintSelectionCheckIndicator(QPainter& painter,
    const QRect& rect,
    const FluentElement::Colors& colors,
    qreal radius,
    Qt::CheckState checkState,
    bool hovered,
    bool enabled,
    const QColor& idleStroke)
{
    const bool active = checkState != Qt::Unchecked;
    const QColor fill = !enabled ? colors.controlDisabled
        : active
        ? (hovered ? colors.accentSecondary : colors.accentDefault)
        : (hovered ? colors.controlSecondary : colors.controlDefault);
    const QColor stroke = !enabled ? colors.strokeDivider
        : active
        ? QColor(Qt::transparent)
        : (hovered ? colors.strokeStrong : idleStroke);
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    painter.drawRoundedRect(rect, radius, radius);
    if (stroke != Qt::transparent) {
        painter.setPen(QPen(stroke, 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    }
    if (active) {
        painter.setPen(enabled ? colors.textOnAccent : colors.textDisabled);
        const QString glyph =
            checkState == Qt::PartiallyChecked ? Typography::Icons::Hyphen : Typography::Icons::CheckMark;
        Typography::Icons::paintGlyph(painter, QRectF(rect), glyph, Typography::IconSize::Compact, Qt::AlignCenter);
    }
}

inline void paintSelectionCheckIndicator(QPainter& painter,
    const QRect& rect,
    const FluentElement::Colors& colors,
    qreal radius,
    bool selected,
    bool hovered,
    bool enabled)
{
    paintSelectionCheckIndicator(painter, rect, colors, radius, selected ? Qt::Checked : Qt::Unchecked, hovered,
        enabled, colors.strokeDefault);
}

} // namespace fluent::detail
