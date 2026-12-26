#pragma once

#include <FluentQt/FluentQt.h>
#include <FluentQt/Spatial.h>
#include <QEvent>

namespace fluent::gallery {

// Fit the same board to the projected surface or the padded native scroll view.
// zh_CN: 同一个面板既适配透视视口，也适配带边距的原生滚动视图。
class SpatialInstrument : public layout::Card {
public:
    explicit SpatialInstrument(spatial::SpatialView* view)
    {
        setLayoutDirection(Qt::LeftToRight);
        view->setObjectName(QStringLiteral("spatialPreviewView"));
        view->setFixedHeight(268);
        view->setPointerTrackingEnabled(false);
        view->setCameraDistance(1200);
        view->installEventFilter(this);
        connect(view, &spatial::SpatialView::spatialEnabledChanged, this, [this, view] { fit(view); });
        fit(view);
    }

protected:
    bool eventFilter(QObject* source, QEvent* event) override
    {
        if (event->type() == QEvent::Resize) {
            if (auto* view = qobject_cast<spatial::SpatialView*>(source))
                fit(view);
        }
        return layout::Card::eventFilter(source, event);
    }

private:
    void fit(spatial::SpatialView* view)
    {
        if (view->isSpatialEnabled())
            view->setZoom(qMin(1.0, view->width() / 464.0));
        setFixedSize(view->isSpatialEnabled() ? 420 : qBound(220, view->width() - 52, 420), 212);
    }
};

} // namespace fluent::gallery
