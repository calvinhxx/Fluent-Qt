#pragma once

// Only the compiled InterfaceZoom module and its private tests use these Qt internals.
// zh_CN: 只有编译后的 InterfaceZoom 模块及其内部测试使用这些 Qt 私有接口。
#include <QApplication>
#include <QEvent>
#include <QPointer>
#include <QVector>
#include <QWidget>
#include <QWindow>
#include <QWindowStateChangeEvent>

#include <QtGui/private/qhighdpiscaling_p.h>
#include <qpa/qplatformwindow.h>
#include <qpa/qwindowsysteminterface.h>

namespace compatibility::detail {

inline QtMessageHandler& forwardedInterfaceZoomMessageHandler()
{
    static QtMessageHandler handler = nullptr;
    return handler;
}

inline void dropInterfaceZoomFactorWarning(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    if (type == QtWarningMsg && message.startsWith(QLatin1String("QHighDpiScaling::setFactor")))
        return;
    forwardedInterfaceZoomMessageHandler()(type, context, message);
}

// Wayland may feed the logical frame back into native geometry during the
// resize or on activation. Retain the exact size across fractional rounding.
// zh_CN: Wayland 在缩放或激活时可能把逻辑外框写回原生几何。保存原生尺寸以避免分数缩放的取整误差。
struct WaylandZoomGeometry {
    QPointer<QWindow> window;
    QPointer<QWidget> widget;
    QSize nativeSize;

    void reconcile() const
    {
        if (!window || !widget || widget->windowHandle() != window || !window->handle()
            || window->windowState() != Qt::WindowNoState)
            return;
        auto* platform = window->handle();
        const QRect current = platform->geometry();
        if (current.size() == nativeSize || widget->size() != QHighDpi::fromNativePixels(nativeSize, window.data()))
            return;
        QRect frame = QRect(QPoint(), widget->size()).marginsAdded(window->frameMargins());
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        frame.setSize(QHighDpi::toNativePixels(frame.size(), window.data()));
#endif
        if (current.size() == frame.marginsRemoved(platform->frameMargins()).size())
            platform->setGeometry(QRect(current.topLeft(), nativeSize));
    }
};

// Only the latest zoom is relevant. Neither the widget nor its native window is owned.
// zh_CN: 只保留最近一次缩放的弱引用，不延长控件或原生窗口的生命周期。
inline QVector<WaylandZoomGeometry>& waylandZoomGeometries()
{
    static QVector<WaylandZoomGeometry> geometries;
    return geometries;
}

inline void reconcileWaylandActivation(QWindow* window, const QWindowStateChangeEvent* event)
{
    if (!window || !window->isExposed() || event->oldState() != Qt::WindowNoState)
        return;
    const auto& geometries = waylandZoomGeometries();
    for (const auto& geometry : geometries) {
        if (geometry.window == window) {
            geometry.reconcile();
            return;
        }
    }
}

inline void applyInterfaceZoomFactor(qreal factor)
{
    // Qt warns because setGlobalFactor() does not notify existing windows;
    // the loop below delivers those notifications itself.
    // zh_CN: Qt 的警告源于 setGlobalFactor() 不通知已有窗口；下方循环会自行补发。
    forwardedInterfaceZoomMessageHandler() = qInstallMessageHandler(dropInterfaceZoomFactorWarning);
    QHighDpiScaling::setGlobalFactor(factor);
    qInstallMessageHandler(forwardedInterfaceZoomMessageHandler());
    const bool wayland = QGuiApplication::platformName().startsWith(QLatin1String("wayland"), Qt::CaseInsensitive);
    if (wayland)
        waylandZoomGeometries().clear();
    QVector<QPointer<QWindow>> windows;
    for (QWindow* window : QGuiApplication::topLevelWindows())
        windows.append(window);
    for (const QPointer<QWindow>& window : windows) {
        if (!window || !window->handle())
            continue;
#ifdef FLUENT_QT_INTERFACE_ZOOM_HAS_DPR_EVENT
        QWindowSystemInterface::handleWindowDevicePixelRatioChanged<QWindowSystemInterface::SynchronousDelivery>(
            window);
#endif
        if (!window || !window->handle())
            continue;
        auto* platform = window->handle();
        const QRect nativeGeometry = platform->geometry();
        QWindowSystemInterface::handleGeometryChange<QWindowSystemInterface::SynchronousDelivery>(window,
            nativeGeometry);
        if (wayland && window && window->handle() == platform) {
            for (QWidget* widget : QApplication::topLevelWidgets()) {
                if (widget->windowHandle() != window)
                    continue;
                WaylandZoomGeometry geometry{window, widget, nativeGeometry.size()};
                geometry.reconcile();
                // A synchronous callback may have deliberately resized the widget.
                if (window && window->handle() == platform) {
                    geometry.nativeSize = platform->geometry().size();
                    waylandZoomGeometries().append(geometry);
                }
                break;
            }
        }
        if (window && window->handle())
            window->handle()->propagateSizeHints();
    }
#ifndef FLUENT_QT_INTERFACE_ZOOM_HAS_DPR_EVENT
    // Earlier Qt refreshes backing-store DPR during painting. Notify widget caches
    // even though the physical screen is unchanged; guard deletion during delivery.
    // zh_CN: 旧版 Qt 在绘制时刷新缓冲区 DPR。物理屏幕未变时仍需通知控件缓存，
    // 并防护事件投递期间的控件销毁。
    QVector<QPointer<QWidget>> widgets;
    for (QWidget* widget : QApplication::allWidgets())
        widgets.append(widget);
    for (const QPointer<QWidget>& widget : widgets) {
        if (!widget)
            continue;
        QEvent event(QEvent::ScreenChangeInternal);
        QCoreApplication::sendEvent(widget, &event);
        if (widget)
            widget->update();
    }
#endif
}
} // namespace compatibility::detail
