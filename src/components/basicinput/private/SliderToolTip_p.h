#pragma once

#include "components/foundation/overlay/OverlayPresentation_p.h"
#include "components/status_info/ToolTip.h"

namespace fluent::basicinput::detail {

inline void positionSliderToolTip(status_info::ToolTip* tip,
    const QWidget* slider,
    Qt::Orientation orientation,
    const QPoint& thumb,
    int gap)
{
    const QPoint center = overlay::presentedPointToGlobal(slider, thumb);
    tip->move(orientation == Qt::Horizontal
            ? QPoint(center.x() - tip->width() / 2, center.y() - tip->height() - gap)
            : QPoint(center.x() + gap, center.y() - tip->height() / 2));
}

} // namespace fluent::basicinput::detail
