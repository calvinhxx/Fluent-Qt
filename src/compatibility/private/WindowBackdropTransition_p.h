#ifndef FLUENTWINDOWBACKDROPTRANSITION_P_H
#define FLUENTWINDOWBACKDROPTRANSITION_P_H

#include "TestExport_p.h"
#include "compatibility/WindowBackdropTypes.h"

class QWidget;
class QColor;

namespace compatibility::detail {

// Seed Qt and native surfaces before exposure; only a resolved compositor may clear them.
void prepareWindowBackdropSurface(QWidget* window,
    const QColor& activeColor,
    const QColor& inactiveColor,
    bool active,
    fluent::windowing::BackdropSurfaceMode mode);
FLUENT_QT_TEST_EXPORT QColor windowBackdropSurfaceColor(const QWidget* window);

FLUENT_QT_TEST_EXPORT bool windowBackdropSurfaceWasPainted(const QWidget* window);
void markWindowBackdropSurfacePainted(QWidget* window);
FLUENT_QT_TEST_EXPORT void resetWindowBackdropSurfacePaint(QWidget* window);

// Native material teardown must not race a still-transparent client frame.
FLUENT_QT_TEST_EXPORT bool requiresOpaqueBackdropCommit(const QWidget* window,
    const fluent::windowing::BackdropState& previous,
    fluent::windowing::BackdropSurfaceMode next);

// Flush a submitted opaque frame without dispatching input or arbitrary events.
bool flushWindowBackdropSurface(QWidget* window);

} // namespace compatibility::detail

#endif // FLUENTWINDOWBACKDROPTRANSITION_P_H
