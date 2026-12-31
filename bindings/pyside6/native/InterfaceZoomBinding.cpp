#include "BindingApi.h"

#include <FluentQt/InterfaceZoom.h>

// The Python Gallery reaches the shared interface-zoom backend through these
// private forwarders; the backend owns every Qt private API call.
// zh_CN: Python Gallery 通过这些私有转发函数调用共享界面缩放后端；Qt 私有 API 调用均由后端负责。

bool supportsInterfaceZoomForBinding()
{
    return fluent::interfacezoom::isSupported();
}

bool applyInterfaceZoomForBinding(qreal zoom)
{
    return fluent::interfacezoom::applyAnimated(zoom);
}

void queueInterfaceZoomForBinding(QWidget* window, int percent, QObject* controller)
{
    fluent::interfacezoom::queueLevel(window, percent, [receiver = QPointer<QObject>(controller)](int level) {
        if (receiver)
            QMetaObject::invokeMethod(receiver, "_commit_zoom", Qt::DirectConnection, Q_ARG(int, level));
    });
}

bool prepareInterfaceZoomForBinding(qreal zoom)
{
    return fluent::interfacezoom::prepareStartup(zoom);
}

qreal appliedInterfaceZoomForBinding()
{
    return fluent::interfacezoom::appliedZoom();
}
