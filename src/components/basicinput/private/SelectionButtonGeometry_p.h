#pragma once

#include <QAbstractButton>
#include <QStyle>

namespace fluent::basicinput::detail {

// The Fluent size hint includes the indicator, gap, label and padding. A layout
// can stretch the row or clip it, so only its leading content is interactive.
inline bool hitSelectionButton(const QAbstractButton& button, const QPoint& pos)
{
    const QRect bounds = button.rect();
    if (!bounds.contains(pos))
        return false;
    const int leading = QStyle::visualPos(button.layoutDirection(), bounds, pos).x();
    return leading < button.sizeHint().width();
}

} // namespace fluent::basicinput::detail
