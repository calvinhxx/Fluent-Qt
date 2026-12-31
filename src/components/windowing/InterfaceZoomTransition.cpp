#include <FluentQt/InterfaceZoom.h>

#include "Window.h"
#include "compatibility/private/InterfaceZoomRepaintCompat_p.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "design/Animation.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QMainWindow>
#include <QPainter>
#include <QPointer>
#include <QScopedValueRollback>
#include <QSplitter>
#include <QThread>
#include <QTimer>
#include <QVariantAnimation>
#include <utility>

namespace fluent::interfacezoom {
namespace {

// Keep the text on the live pixel grid. The tint fades once per gesture and
// never has to finish before the next layout can be displayed.
// zh_CN: 文字始终按原生像素绘制。每组操作只淡出一次底色，后续布局无需等待动画结束。
class ZoomTransition final : public QWidget, public FluentElement {
public:
    explicit ZoomTransition(QWidget* content, int duration)
        : QWidget(content->isWindow() ? content : content->parentWidget()), m_content(content)
    {
        setObjectName(QStringLiteral("fluentInterfaceZoomTransition"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFocusPolicy(Qt::NoFocus);
        // A plain top level owns its tint. Keep the tint beside a shell's
        // content so it cannot be adopted by a layout such as QSplitter.
        if (content != parentWidget())
            setProperty(overlay::themeOverridePropertyName(), content->property(overlay::themeOverridePropertyName()));
        syncGeometry();
        m_animation.setDuration(duration);
        m_animation.setStartValue(MotionPolicy::instance().mode() == MotionPolicy::Mode::Reduced ? 0.08 : 0.18);
        m_animation.setEndValue(0.0);
        m_animation.setEasingCurve(::Animation::getEasing(::Animation::EasingType::Decelerate));
        connect(&m_animation, &QVariantAnimation::valueChanged, this, [this] { update(); });
        connect(&m_animation, &QVariantAnimation::finished, this, &ZoomTransition::dismiss);
        connect(&MotionPolicy::instance(), &MotionPolicy::modeChanged, this, &ZoomTransition::dismiss);
        content->installEventFilter(this);
        connect(content, &QObject::destroyed, this, &ZoomTransition::dismiss);
        show();
        m_animation.start();
    }

    void dismiss()
    {
        m_animation.stop();
        hide();
        deleteLater();
    }

protected:
    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (object == m_content) {
            if (event->type() == QEvent::Resize || event->type() == QEvent::Move)
                syncGeometry();
            else if (event->type() == QEvent::Hide || event->type() == QEvent::ParentChange)
                dismiss();
        }
        return false;
    }

    void paintEvent(QPaintEvent*) override
    {
        auto color = themeColorsRef().bgCanvas;
        color.setAlphaF(m_animation.currentValue().toReal());
        QPainter(this).fillRect(rect(), color);
    }

private:
    void syncGeometry() { setGeometry(m_content == parentWidget() ? m_content->rect() : m_content->geometry()); }

    QPointer<QWidget> m_content;
    QVariantAnimation m_animation{this};
};

bool canApply()
{
    auto* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    return app && QThread::currentThread() == app->thread() && isSupported();
}

// The scale is process-wide. Coalesce only the steps that arrive before
// the next layout, and never push that deadline back on key repeat.
// zh_CN: 缩放倍率在进程内共享。只合并下一次布局前的输入，连按不会推迟已经安排的刷新。
class PendingLevel final : public QTimer {
public:
    using QTimer::QTimer;
    int percent = DefaultPercent;
    std::function<void(int)> commit;
};

QPointer<PendingLevel> pending;
QElapsedTimer lastStep;
QPointer<QWidget> lastWindow;
bool continuing = false;
QPointer<ZoomTransition> active;

void cancelPending()
{
    if (pending) {
        pending->stop();
        pending->deleteLater();
        pending.clear();
    }
}
} // namespace

int requestedLevel()
{
    return pending ? pending->percent : qRound(appliedZoom() * 100);
}

void queueLevel(QWidget* window, int percent, std::function<void(int)> commit)
{
    if (!window || !commit || !canApply())
        return;
    percent = nearestLevel(percent);
    if (pending && pending->parent() != window)
        cancelPending();
    if (qFuzzyCompare(appliedZoom(), percent / 100.0)) {
        cancelPending();
        return;
    }
    if (!pending) {
        auto* timer = new PendingLevel(window);
        pending = timer;
        pending->setSingleShot(true);
        pending->setTimerType(Qt::PreciseTimer);
        QObject::connect(timer, &QTimer::timeout, window, [window, timer] {
            if (pending != timer)
                return;
            const auto level = timer->percent;
            auto applyLevel = std::move(timer->commit);
            cancelPending();
            if (qFuzzyCompare(appliedZoom(), level / 100.0))
                return;
            const bool repeating = lastWindow == window && lastStep.isValid()
                && lastStep.elapsed() < Animation::Duration::Normal;
            lastWindow = window;
            lastStep.start();
            QScopedValueRollback<bool> gesture(continuing, repeating);
            applyLevel(level);
        });
        // Reserve time for the new layout to paint between expensive DPR changes.
        // zh_CN: 在两次高开销的 DPR 更新之间为新布局保留绘制时间。
        constexpr int layoutIntervalMs = 80;
        const auto elapsed = lastWindow == window && lastStep.isValid() ? lastStep.elapsed() : layoutIntervalMs;
        pending->start(int(qMax<qint64>(0, layoutIntervalMs - elapsed)));
    }
    pending->percent = percent;
    pending->commit = std::move(commit);
}

bool applyAnimated(qreal zoom, QWidget* window)
{
    if (!canApply())
        return false;
    cancelPending();
    if (qFuzzyCompare(appliedZoom(), zoom))
        return apply(zoom);

    QPointer<QWidget> host = window ? window : QApplication::activeWindow();
    if (!apply(zoom))
        return false;
    if (active && active->window() != host)
        active->dismiss();
    const int duration = MotionPolicy::instance().resolvedDuration(Animation::Duration::Normal);
    if (!duration || !host || !host->isActiveWindow() || continuing || (active && active->isVisible()))
        return true;

    QWidget* content = host.data();
    if (auto* shell = qobject_cast<windowing::Window*>(host.data()))
        content = shell->contentWidget();
    else if (auto* main = qobject_cast<QMainWindow*>(host.data()))
        content = main->centralWidget();
    // A top-level splitter would insert a child layer as an extra pane.
    if (content && !qobject_cast<QSplitter*>(content->isWindow() ? content : content->parentWidget())
        && ::compatibility::detail::canTransitionZoom(content))
        active = new ZoomTransition(content, duration);
    return true;
}

} // namespace fluent::interfacezoom
