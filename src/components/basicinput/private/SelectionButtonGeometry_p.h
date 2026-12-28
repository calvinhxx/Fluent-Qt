#pragma once

#include <QAbstractButton>
#include <QStyle>

namespace fluent::basicinput::detail {

// The Fluent size hint includes the indicator, gap, label and padding. A layout
// can stretch the row or clip it, so only its leading content is interactive.
inline QRect selectionHitRect(const QAbstractButton& button)
{
    const QRect bounds = button.rect();
    const int width = qMin(bounds.width(), button.sizeHint().width());
    return QStyle::visualRect(button.layoutDirection(), bounds, QRect(0, 0, width, bounds.height()));
}

inline bool hitSelectionButton(const QAbstractButton& button, const QPoint& pos)
{
    return button.rect().contains(pos) && selectionHitRect(button).contains(pos);
}

inline int radioInset(int width, int contentWidth, int desiredInset)
{
    return qBound(0, (width - contentWidth) / 2, desiredInset);
}

inline QRect selectionTextRect(const QAbstractButton& button, int inset, int indicatorSize, int gap)
{
    const QRect bounds = button.rect();
    return QStyle::visualRect(button.layoutDirection(), bounds,
        bounds.adjusted(inset + indicatorSize + gap, 0, -inset, 0));
}

} // namespace fluent::basicinput::detail
