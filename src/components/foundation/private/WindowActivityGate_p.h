#ifndef FLUENTQT_COMPONENTS_FOUNDATION_PRIVATE_WINDOWACTIVITYGATE_P_H
#define FLUENTQT_COMPONENTS_FOUNDATION_PRIVATE_WINDOWACTIVITYGATE_P_H

#include <QApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QObject>
#include <QPointer>
#include <QWidget>

#include <functional>
#include <utility>
#include <vector>

namespace fluent::detail {

// Observes top-level window minimization, per-window deactivation, and application state
// transitions so continuous animations can pause when invisible or unfocused.
class WindowActivityGate final : public QObject {
public:
    enum class Mode {
        // In an active application, an unassigned active window does not pause a status control.
        EventDriven,
        // Also suspend continuous status animations outside their ancestor clip.
        ViewportAware,
        // Treats an inactive application or inactive host window as paused (ParticleBackdrop).
        Strict,
    };

    static WindowActivityGate* attach(QWidget* host, Mode mode, std::function<void()> onChanged)
    {
        if (!host)
            return nullptr;
        return new WindowActivityGate(host, mode, std::move(onChanged));
    }

    static const WindowActivityGate* find(const QWidget* host)
    {
        if (!host)
            return nullptr;
        for (const QObject* child : host->children()) {
            if (const auto* gate = dynamic_cast<const WindowActivityGate*>(child))
                return gate;
        }
        return nullptr;
    }

    static bool isPausedFor(const QWidget* host)
    {
        if (const auto* gate = find(host))
            return gate->isPaused();
        const QWidget* win = host ? host->window() : nullptr;
        return win && (win->isMinimized() || (win->windowState() & Qt::WindowMinimized));
    }

    static void detach(QWidget* host)
    {
        if (!host)
            return;
        for (QObject* child : host->children()) {
            if (auto* gate = dynamic_cast<WindowActivityGate*>(child))
                gate->detach();
        }
    }

    ~WindowActivityGate() override { detach(); }

    void detach()
    {
        if (m_detached)
            return;
        m_detached = true;
        m_onChanged = nullptr;
        if (m_appStateConnection)
            QObject::disconnect(m_appStateConnection);
        if (m_host)
            m_host->removeEventFilter(this);
        for (const auto& ancestor : m_watchedAncestors) {
            if (ancestor)
                ancestor->removeEventFilter(this);
        }
        m_watchedAncestors.clear();
        m_watchedWindow.clear();
    }

    bool isWindowMinimized() const
    {
        if (!m_host)
            return false;
        const QWidget* win = m_watchedWindow ? m_watchedWindow.data() : m_host->window();
        return win && (win->isMinimized() || (win->windowState() & Qt::WindowMinimized));
    }

    bool isInactive() const
    {
        if (!m_host)
            return false;
        const QWidget* win = m_watchedWindow ? m_watchedWindow.data() : m_host->window();
        if (!m_appActive)
            return true;
        if (m_windowActiveOverride >= 0)
            return m_windowActiveOverride == 0;
        if (m_mode == Mode::Strict)
            return !win || !win->isActiveWindow();
        const QWidget* activeWin = QApplication::activeWindow();
        return activeWin != nullptr && activeWin != win;
    }

    bool isPaused() const { return m_clipped || isWindowMinimized() || isInactive(); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (m_detached || !m_host)
            return false;

        switch (event->type()) {
        case QEvent::Move:
        case QEvent::Resize:
            if (m_mode == Mode::ViewportAware && !m_geometryQueued && m_host->isVisible()) {
                m_geometryQueued = true;
                QMetaObject::invokeMethod(
                    this,
                    [this] {
                        m_geometryQueued = false;
                        notifyIfStateChanged();
                    },
                    Qt::QueuedConnection);
            }
            return false;
        case QEvent::WindowActivate:
        case QEvent::WindowDeactivate:
            if (watched != m_watchedWindow)
                return false;
            m_windowActiveOverride = event->type() == QEvent::WindowActivate ? 1 : 0;
            break;
        case QEvent::WindowStateChange:
            if (watched != m_watchedWindow)
                return false;
            break;
        case QEvent::Hide:
            if (watched != m_watchedWindow)
                return false;
            m_windowActiveOverride = -1;
            break;
        case QEvent::ParentChange:
            rebindAncestors();
            break;
        case QEvent::Show:
            if (watched != m_host && watched != m_watchedWindow)
                return false;
            rebindAncestors();
            break;
        case QEvent::WinIdChange:
            if (watched != m_host)
                return false;
            rebindAncestors();
            break;
        default:
            return false;
        }
        return notifyIfStateChanged(watched);
    }

private:
    WindowActivityGate(QWidget* host, Mode mode, std::function<void()> onChanged)
        : QObject(host), m_host(host), m_mode(mode), m_onChanged(std::move(onChanged))
    {
        m_appActive = !qGuiApp || qGuiApp->applicationState() == Qt::ApplicationActive;
        m_host->installEventFilter(this);
        rebindAncestors();
        m_lastMinimized = isWindowMinimized();
        m_lastInactive = isInactive();

        if (qGuiApp) {
            m_appStateConnection = QObject::connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
                [this](Qt::ApplicationState state) {
                    m_appActive = (state == Qt::ApplicationActive);
                    notifyIfStateChanged();
                });
        }
    }

    void rebindAncestors()
    {
        for (const auto& ancestor : m_watchedAncestors) {
            if (ancestor)
                ancestor->removeEventFilter(this);
        }
        m_watchedAncestors.clear();

        QWidget* newWindow = m_host ? m_host->window() : nullptr;
        if (m_host && !m_host->isWindow()) {
            for (QWidget* parent = m_host->parentWidget(); parent; parent = parent->parentWidget()) {
                parent->installEventFilter(this);
                m_watchedAncestors.push_back(parent);
                if (parent->isWindow()) {
                    newWindow = parent;
                    break;
                }
            }
        }
        if (newWindow != m_watchedWindow) {
            m_watchedWindow = newWindow;
            m_windowActiveOverride = -1;
        }
    }

    bool outsideViewport() const
    {
        if (m_mode != Mode::ViewportAware || !m_host->isVisible())
            return false;
        // Only geometry changes require ancestor traversal. Timer ticks read the cached flag.
        // zh_CN: 按祖先几何变化合并裁剪检查，动画帧只读缓存。
        QRect visible = m_host->rect();
        const QWidget* child = m_host;
        for (const auto& parent : m_watchedAncestors) {
            if (!parent)
                break;
            visible.translate(child->pos());
            visible &= parent->rect();
            if (visible.isEmpty())
                return true;
            child = parent.data();
        }
        return false;
    }

    bool notifyIfStateChanged(QObject* watched = nullptr)
    {
        if (m_detached || !m_host || !m_onChanged)
            return false;
        const bool minimized = isWindowMinimized();
        const bool inactive = isInactive();
        const bool clipped = outsideViewport();
        if (minimized == m_lastMinimized && inactive == m_lastInactive && clipped == m_clipped)
            return false;
        m_clipped = clipped;
        m_lastMinimized = minimized;
        m_lastInactive = inactive;
        // A synchronous listener can close both the host and the observed window.
        const QPointer<QObject> watchedGuard(watched);
        const auto callback = m_onChanged;
        callback();
        return watched && watchedGuard.isNull();
    }

    QPointer<QWidget> m_host;
    QPointer<QWidget> m_watchedWindow;
    std::vector<QPointer<QWidget>> m_watchedAncestors;
    QMetaObject::Connection m_appStateConnection;
    Mode m_mode = Mode::EventDriven;
    std::function<void()> m_onChanged;
    // -1 = defer to Qt window active state, 0 = deactivated via event, 1 = activated via event.
    int m_windowActiveOverride = -1;
    bool m_appActive = true;
    bool m_lastMinimized = false;
    bool m_lastInactive = false;
    bool m_clipped = false;
    bool m_geometryQueued = false;
    bool m_detached = false;
};

} // namespace fluent::detail

#endif // FLUENTQT_COMPONENTS_FOUNDATION_PRIVATE_WINDOWACTIVITYGATE_P_H
