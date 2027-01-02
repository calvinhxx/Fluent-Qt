#pragma once

#include <QEvent>

#include "OverlayGeometry.h"
#include "OverlayPresentation_p.h"

namespace fluent::overlay {

inline bool fieldPopupAnchorGeometryMayChange(QObject* watched, QEvent* event, QWidget* anchor, const QWidget* popup)
{
    const auto* widget = qobject_cast<QWidget*>(watched);
    if (event && event->type() == QEvent::Wheel && widget && (widget == popup || popup->isAncestorOf(widget)))
        return false;
    return anchorGeometryMayChange(watched, event, anchor);
}

struct AlignedPopupRows {
    int first = 0;
    int count = 0;
    int selectedCenter = -1;
};

// Field dropdowns align to the field's leading edge; general Flyouts center on their anchor.
struct FieldPopupSpace {
    QRect bounds;
    int below = 0;
    int above = 0;

    bool opensAbove(int desiredHeight) const { return below < desiredHeight && above > below; }
    int capacity(int desiredHeight) const { return opensAbove(desiredHeight) ? above : below; }
    int boundedWidth(int desiredWidth) const { return qMax(1, qMin(desiredWidth, bounds.width())); }

    // Fit whole rows on each side of the field, then shift the range at either end of the model.
    // zh_CN: 先按输入框上下两侧的空间计算完整行数，再在列表首尾平移可见范围。
    AlignedPopupRows alignedRows(const QRect& anchor, int rowHeight, int inset, int total, int selected, int limit)
        const
    {
        const int center = inset + (rowHeight - 1) / 2;
        const int top = anchor.center().y() - center;
        const int before = qMax(0, top - bounds.top()) / rowHeight;
        const int after = qMax(0, bounds.bottom() + 1 - top - 2 * inset - rowHeight) / rowHeight;
        const int count = qMin(limit, before + 1 + after);
        const int slot = qBound(qMax(0, count - 1 - after), count / 2, qMin(before, count - 1));
        const int first = qBound(0, selected - slot, total - count);
        return {first, count, center + (selected - first) * rowHeight};
    }
};

inline FieldPopupSpace fieldPopupSpace(const QRect& anchor,
    const QRect& surface,
    int gap = ::Spacing::Gap::Normal,
    int margin = ::Spacing::XSmall)
{
    const QRect bounds = surface.adjusted(margin, margin, -margin, -margin);
    return {bounds, qMax(0, bounds.bottom() - anchor.bottom() - gap), qMax(0, anchor.top() - gap - bounds.top())};
}

inline QPoint fieldPopupCardTopLeft(const QRect& anchor,
    const QSize& cardSize,
    const QRect& surface,
    Qt::LayoutDirection direction,
    bool above,
    int gap = ::Spacing::Gap::Normal,
    int margin = ::Spacing::XSmall,
    bool clamp = true,
    int alignedRowCenter = -1)
{
    const int x = direction == Qt::RightToLeft ? anchor.right() + 1 - cardSize.width() : anchor.left();
    const int y = alignedRowCenter >= 0
        ? anchor.center().y() - alignedRowCenter
        : (above ? anchor.top() - gap - cardSize.height() : anchor.bottom() + 1 + gap);
    return clamp ? clampCardTopLeft(QPoint(x, y), cardSize, surface, margin) : QPoint(x, y);
}

} // namespace fluent::overlay
