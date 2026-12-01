#ifndef FLUENTPAINTEDSURFACE_P_H
#define FLUENTPAINTEDSURFACE_P_H

#include <QColor>
#include <QPainter>
#include <QVariant>
#include <QWidget>

namespace fluent::painting {

// NavigationView publishes this on each chrome root while its sibling flyout card is underneath.
inline constexpr char kFloatingPaneUnderlay[] = "fluentNavPaneFloating";
// A translucent fill rendered with its children in a separate alpha layer.
inline constexpr char kIsolatedSurfaceFill[] = "_fluentIsolatedSurfaceFill";

struct SurroundingSurface {
    QColor color;
    QPainter::CompositionMode composition = QPainter::CompositionMode_SourceOver;
};

inline SurroundingSurface surroundingSurface(const QWidget* widget, const QColor& fallback)
{
    for (const QWidget* current = widget; current && !current->isWindow();) {
        current = current->parentWidget();
        if (!current)
            break;
        const QColor surface = current->property("fluentSurfaceColor").value<QColor>();
        if (surface.isValid() && surface.alpha() > 0)
            return {surface};
        const QColor isolated = current->property(kIsolatedSurfaceFill).value<QColor>();
        if (isolated.isValid())
            return {isolated, QPainter::CompositionMode_Source};
        // Plain layout containers inherit a palette without painting it.
        if (current->autoFillBackground()) {
            const QColor fill = current->palette().color(current->backgroundRole());
            if (fill.alpha() > 0)
                return {fill};
        }
    }
    return {fallback};
}

} // namespace fluent::painting

#endif // FLUENTPAINTEDSURFACE_P_H
