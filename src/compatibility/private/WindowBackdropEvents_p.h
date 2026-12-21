#ifndef FLUENTWINDOWBACKDROPEVENTS_P_H
#define FLUENTWINDOWBACKDROPEVENTS_P_H

#include "TestExport_p.h"

class QEvent;
class QWidget;

namespace compatibility::detail {

// Internal platform-backend hook. Requests are posted and coalesced by Window.
FLUENT_QT_TEST_EXPORT void requestWindowBackdropReevaluation(QWidget* widget);
FLUENT_QT_TEST_EXPORT bool isWindowBackdropReevaluationEvent(const QEvent* event);

} // namespace compatibility::detail

#endif // FLUENTWINDOWBACKDROPEVENTS_P_H
