#pragma once

#include <QCursor>
#include <QGuiApplication>
#include <QWidget>
#include <QWindow>
#include <QtTest/QTest>

namespace tests::support {

// On Wayland QWidget mouse moves try to warp the global cursor. Deliver the
// same path through the popup's QWindow so Qt still routes each move.
// zh_CN: Wayland 禁止移动全局指针，通过浮层窗口投递相同路径，保留 Qt 的鼠标事件分发。
class PopupTestPointer {
public:
    PopupTestPointer() = default;
    ~PopupTestPointer()
    {
        if (!m_windowEvents)
            QCursor::setPos(m_original);
    }

    void move(QWidget* surface, const QPoint& localPoint, int delay = -1) const
    {
        if (m_windowEvents) {
            auto* window = surface->window();
            QTest::mouseMove(window->windowHandle(), surface->mapTo(window, localPoint), delay);
        } else {
            QTest::mouseMove(surface, localPoint, delay);
        }
    }

private:
    Q_DISABLE_COPY(PopupTestPointer)
    const bool m_windowEvents = QGuiApplication::platformName().startsWith(QStringLiteral("wayland"),
        Qt::CaseInsensitive);
    const QPoint m_original = m_windowEvents ? QPoint() : QCursor::pos();
};

} // namespace tests::support
