#include "compatibility/InputEventCompat.h"
#include "compatibility/private/WidgetPlatformCompat_p.h"
#include "ScrollView.h"

#include "ScrollBar.h"

#include <algorithm>
#include <cmath>
#include <QBrush>
#include <QCoreApplication>
#include <QDynamicPropertyChangeEvent>
#include <QEvent>
#include <QGestureEvent>
#include <QPalette>
#include <QPaintEvent>
#include <QPinchGesture>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QWheelEvent>
#include <QWidget>

#include "components/foundation/private/MotionPolicy_p.h"

namespace fluent::scrolling {

namespace {

constexpr qint64 NativeZoomPinchSuppressionMs = 350;
constexpr char PreserveParentSurface[] = "fluentPreserveParentSurface";

bool shouldSyncFloatingScrollBarAfter(QEvent::Type type)
{
    return type == QEvent::Resize || type == QEvent::Show || type == QEvent::Move || type == QEvent::LayoutRequest;
}

class TransparentCornerWidget : public QWidget {
public:
    explicit TransparentCornerWidget(QWidget* parent = nullptr) : QWidget(parent)
    {
        setObjectName(QStringLiteral("FluentScrollViewTransparentCorner"));
        setAutoFillBackground(false);
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

protected:
    void paintEvent(QPaintEvent*) override {}
};

} // namespace

ScrollView::ScrollView(QWidget* parent) : QScrollArea(parent)
{
    init();
}

ScrollView::~ScrollView()
{
    releaseContentWidget(true, true);
}

void ScrollView::init()
{
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(false);
    setAutoFillBackground(false);
    setHorizontalScrollBar(new ScrollBar(Qt::Horizontal, this));
    setVerticalScrollBar(new ScrollBar(Qt::Vertical, this));
    m_cornerWidget = new TransparentCornerWidget(this);
    setCornerWidget(m_cornerWidget);

    // Overlay bar used for vertical Visible mode so the viewport spans the full width without a scrollbar gutter.
    m_floatingVerticalBar = new ScrollBar(Qt::Vertical, viewport());
    m_floatingVerticalBar->setObjectName(QStringLiteral("fluentScrollViewFloatingVerticalBar"));
    m_floatingVerticalBar->hide();
    connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, [this](int, int) { syncFloatingScrollBar(); });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int v) {
        if (m_floatingVerticalBar && m_floatingVerticalBar->value() != v)
            m_floatingVerticalBar->setValue(v);
    });
    connect(m_floatingVerticalBar, &QScrollBar::valueChanged, this, [this](int v) {
        if (verticalScrollBar()->value() != v)
            verticalScrollBar()->setValue(v);
    });
    ::compatibility::detail::registerPinchGesture(this);
    installEventFilter(this);
    ::compatibility::detail::registerPinchGesture(viewport());
    viewport()->installEventFilter(this);

    m_horizontalAnimation = new QPropertyAnimation(horizontalScrollBar(), "value", this);
    m_verticalAnimation = new QPropertyAnimation(verticalScrollBar(), "value", this);
    m_zoomAnimation = new QPropertyAnimation(this, "zoomFactor", this);
    connect(m_zoomAnimation, &QPropertyAnimation::finished, this, [this]() {
        m_zoomAnimationAnchor = QPointF(-1.0, -1.0);
    });

    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
        emit scrollPositionChanged(horizontalOffset(), verticalOffset());
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
        emit scrollPositionChanged(horizontalOffset(), verticalOffset());
    });

    applyScrollPolicies();
    updateViewportPalette();
    updateCornerWidget();
}

void ScrollView::setWidget(QWidget* content)
{
    setContentWidget(content, WidgetOwnership::Owned);
}

QWidget* ScrollView::takeWidget()
{
    return takeContentWidget();
}

QWidget* ScrollView::contentWidget() const
{
    const_cast<ScrollView*>(this)->synchronizeContentWidget();
    return QScrollArea::widget();
}

WidgetOwnership ScrollView::contentOwnership() const
{
    const_cast<ScrollView*>(this)->synchronizeContentWidget();
    return m_contentOwnership;
}

void ScrollView::setContentWidget(QWidget* content)
{
    setContentWidget(content, WidgetOwnership::Owned);
}

bool ScrollView::setContentWidget(QWidget* content, WidgetOwnership ownership)
{
    synchronizeContentWidget();
    QWidget* current = QScrollArea::widget();
    if (current == content) {
        if (!content || m_contentOwnership == ownership)
            return true;
        m_contentOwnership = ownership;
        emit contentOwnershipChanged(m_contentOwnership);
        return true;
    }

    QWidget* originalParent = content ? content->parentWidget() : nullptr;
    const WidgetOwnership previousOwnership = m_contentOwnership;
    stopZoomAnimation();
    releaseContentWidget(true, true);

    if (content) {
        m_contentMutationInProgress = true;
        QScrollArea::setWidget(content);
        m_contentMutationInProgress = false;
    }
    observeContentWidget(content, originalParent, ownership, false);
    emit contentWidgetChanged(content);
    if (previousOwnership != m_contentOwnership)
        emit contentOwnershipChanged(m_contentOwnership);
    return true;
}

QWidget* ScrollView::takeContentWidget()
{
    synchronizeContentWidget();
    const WidgetOwnership previousOwnership = m_contentOwnership;
    QWidget* content = releaseContentWidget(false, false);
    if (content) {
        emit contentWidgetChanged(nullptr);
        if (previousOwnership != m_contentOwnership)
            emit contentOwnershipChanged(m_contentOwnership);
    }
    return content;
}

void ScrollView::synchronizeContentWidget(bool notify)
{
    if (m_contentMutationInProgress)
        return;
    QWidget* content = QScrollArea::widget();
    if (content == m_observedContentWidget.data())
        return;

    // Direct QScrollArea::setWidget() calls use Owned semantics; the base class may have already deleted the prior widget.
    observeContentWidget(content, nullptr, WidgetOwnership::Owned, notify);
}

void ScrollView::observeContentWidget(QWidget* content, QWidget* originalParent, WidgetOwnership ownership, bool notify)
{
    QWidget* previous = m_observedContentWidget.data();
    const WidgetOwnership previousOwnership = m_contentOwnership;
    if (previous)
        previous->removeEventFilter(this);

    m_observedContentWidget = content;
    m_originalContentParent = originalParent;
    m_contentOwnership = ownership;
    m_zoomAwareContent = dynamic_cast<ScrollViewZoomAware*>(content);
    if (content) {
        content->installEventFilter(this);
        ::compatibility::detail::registerPinchGesture(content);
        content->setAttribute(Qt::WA_AcceptTouchEvents);
    }
    captureContentBaseSize();
    applyZoomToContent();
    syncFloatingScrollBar();

    if (notify && previous != content)
        emit contentWidgetChanged(content);
    if (notify && previousOwnership != m_contentOwnership)
        emit contentOwnershipChanged(m_contentOwnership);
}

QWidget* ScrollView::releaseContentWidget(bool deleteOwned, bool restoreParent)
{
    synchronizeContentWidget(false);
    QWidget* content = QScrollArea::widget();
    if (!content) {
        m_observedContentWidget = nullptr;
        m_originalContentParent = nullptr;
        m_zoomAwareContent = nullptr;
        m_contentOwnership = WidgetOwnership::Owned;
        m_unscaledContentSize = QSizeF();
        return nullptr;
    }

    content->removeEventFilter(this);
    const WidgetOwnership ownership = m_contentOwnership;
    QWidget* originalParent = m_originalContentParent.data();
    m_contentMutationInProgress = true;
    QScrollArea::takeWidget();
    m_contentMutationInProgress = false;
    m_observedContentWidget = nullptr;
    m_zoomAwareContent = nullptr;
    m_unscaledContentSize = QSizeF();

    m_originalContentParent = nullptr;
    m_contentOwnership = WidgetOwnership::Owned;

    content->hide();
    if (ownership == WidgetOwnership::Owned && deleteOwned) {
        delete content;
        return nullptr;
    }
    if (restoreParent && ownership == WidgetOwnership::Reparented)
        content->setParent(originalParent);
    else
        content->setParent(nullptr);
    return content;
}

void ScrollView::setHorizontalScrollMode(ScrollMode mode)
{
    if (m_horizontalScrollMode == mode)
        return;
    m_horizontalScrollMode = mode;
    applyAxisPolicy(Axis::Horizontal);
    emit horizontalScrollModeChanged();
}

void ScrollView::setVerticalScrollMode(ScrollMode mode)
{
    if (m_verticalScrollMode == mode)
        return;
    m_verticalScrollMode = mode;
    applyAxisPolicy(Axis::Vertical);
    emit verticalScrollModeChanged();
}

void ScrollView::setHorizontalScrollBarVisibility(ScrollBarVisibility visibility)
{
    if (m_horizontalScrollBarVisibility == visibility)
        return;
    m_horizontalScrollBarVisibility = visibility;
    applyAxisPolicy(Axis::Horizontal);
    emit horizontalScrollBarVisibilityChanged();
}

void ScrollView::setVerticalScrollBarVisibility(ScrollBarVisibility visibility)
{
    if (m_verticalScrollBarVisibility == visibility)
        return;
    m_verticalScrollBarVisibility = visibility;
    applyAxisPolicy(Axis::Vertical);
    emit verticalScrollBarVisibilityChanged();
}

void ScrollView::setZoomMode(ZoomMode mode)
{
    if (m_zoomMode == mode)
        return;
    m_zoomMode = mode;
    emit zoomModeChanged();
}

void ScrollView::setScrollChainingEnabled(bool enabled)
{
    if (m_scrollChainingEnabled == enabled)
        return;
    m_scrollChainingEnabled = enabled;
    emit scrollChainingEnabledChanged();
}

void ScrollView::setZoomFactor(qreal factor)
{
    setZoomFactorAt(factor, effectiveZoomAnchor(m_zoomAnimationAnchor));
}

void ScrollView::setMinZoomFactor(qreal factor)
{
    factor = std::max(0.01, factor);
    if (qFuzzyCompare(m_minZoomFactor, factor))
        return;

    m_minZoomFactor = factor;
    if (m_maxZoomFactor < m_minZoomFactor) {
        m_maxZoomFactor = m_minZoomFactor;
        emit maxZoomFactorChanged();
    }
    emit minZoomFactorChanged();
    setZoomFactor(m_zoomFactor);
}

void ScrollView::setMaxZoomFactor(qreal factor)
{
    factor = std::max(0.01, factor);
    if (qFuzzyCompare(m_maxZoomFactor, factor))
        return;

    m_maxZoomFactor = factor;
    if (m_minZoomFactor > m_maxZoomFactor) {
        m_minZoomFactor = m_maxZoomFactor;
        emit minZoomFactorChanged();
    }
    emit maxZoomFactorChanged();
    setZoomFactor(m_zoomFactor);
}

int ScrollView::horizontalOffset() const
{
    return horizontalScrollBar()->value();
}

int ScrollView::verticalOffset() const
{
    return verticalScrollBar()->value();
}

int ScrollView::scrollableWidth() const
{
    return horizontalScrollBar()->maximum();
}

int ScrollView::scrollableHeight() const
{
    return verticalScrollBar()->maximum();
}

void ScrollView::scrollTo(int x, int y, bool animated)
{
    QScrollBar* horizontal = horizontalScrollBar();
    QScrollBar* vertical = verticalScrollBar();

    const int targetX = isAxisEnabled(Axis::Horizontal) ? clampedTarget(horizontal, x) : horizontal->value();
    const int targetY = isAxisEnabled(Axis::Vertical) ? clampedTarget(vertical, y) : vertical->value();

    if (animated) {
        animateScrollBar(horizontal, m_horizontalAnimation, targetX);
        animateScrollBar(vertical, m_verticalAnimation, targetY);
        return;
    }

    stopAnimations();
    horizontal->setValue(targetX);
    vertical->setValue(targetY);
}

void ScrollView::scrollBy(int dx, int dy, bool animated)
{
    scrollTo(horizontalOffset() + dx, verticalOffset() + dy, animated);
}

void ScrollView::zoomTo(qreal factor, bool animated)
{
    const QPointF anchor = defaultZoomAnchor();
    if (!animated) {
        stopZoomAnimation();
        setZoomFactorAt(factor, anchor);
        return;
    }

    const qreal target = clampedZoomFactor(factor);
    if (qFuzzyCompare(m_zoomFactor, target))
        return;

    const auto anim = themeAnimation();
    m_zoomAnimationAnchor = anchor;
    m_zoomAnimation->stop();
    m_zoomAnimation->setDuration(anim.normal);
    m_zoomAnimation->setEasingCurve(anim.decelerate);
    m_zoomAnimation->setStartValue(m_zoomFactor);
    m_zoomAnimation->setEndValue(target);
    ::fluent::detail::startMotionTransition(m_zoomAnimation, anim.normal);
}

void ScrollView::zoomBy(qreal factorMultiplier, bool animated)
{
    if (factorMultiplier <= 0.0)
        return;
    zoomTo(m_zoomFactor * factorMultiplier, animated);
}

void ScrollView::resetZoom(bool animated)
{
    zoomTo(1.0, animated);
}

void ScrollView::onThemeUpdated()
{
    updateViewportPalette();
    updateCornerWidget();
    update();
    viewport()->update();
    if (m_cornerWidget)
        m_cornerWidget->update();
}

bool ScrollView::event(QEvent* event)
{
    synchronizeContentWidget();
    if (event->type() == QEvent::NativeGesture && handleNativeGesture(event, this))
        return true;

    if (event->type() == QEvent::Gesture && handlePinchGesture(event, this))
        return true;

    const QEvent::Type type = event->type();
    const QPointer<ScrollView> guard(this);
    const bool handled = QScrollArea::event(event);
    // QObject::event() destroys this widget synchronously on DeferredDelete; guard before querying content.
    if (!guard)
        return handled;
    synchronizeContentWidget();
    if (shouldSyncFloatingScrollBarAfter(type))
        syncFloatingScrollBar();
    return handled;
}

bool ScrollView::eventFilter(QObject* watched, QEvent* event)
{
    synchronizeContentWidget();
    if (event->type() == QEvent::DynamicPropertyChange && (watched == this || watched == viewport())
        && static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == PreserveParentSurface) {
        updateViewportPalette();
    }
    const bool syncAfter =
        (watched == viewport() || (m_observedContentWidget && watched == m_observedContentWidget.data()))
        && shouldSyncFloatingScrollBarAfter(event->type());

    if (watched == this || watched == viewport()
        || (m_observedContentWidget && watched == m_observedContentWidget.data())) {
        if (event->type() == QEvent::Wheel) {
            auto* wheel = static_cast<QWheelEvent*>(event);
            if (handleZoomWheel(wheel, watched))
                return true;
            if (shouldSuppressScrollWheel()) {
                wheel->accept();
                return true;
            }
        }

        if (event->type() == QEvent::NativeGesture && handleNativeGesture(event, watched))
            return true;

        if (event->type() == QEvent::Gesture && handlePinchGesture(event, watched))
            return true;
    }

    const bool handled = QScrollArea::eventFilter(watched, event);
    if (syncAfter)
        syncFloatingScrollBar();
    return handled;
}

bool ScrollView::viewportEvent(QEvent* event)
{
    const bool syncAfter = shouldSyncFloatingScrollBarAfter(event->type());

    if (event->type() == QEvent::Wheel) {
        auto* wheel = static_cast<QWheelEvent*>(event);
        if (handleZoomWheel(wheel, viewport()))
            return true;
        if (shouldSuppressScrollWheel()) {
            wheel->accept();
            return true;
        }
    }

    if (event->type() == QEvent::NativeGesture && handleNativeGesture(event, viewport()))
        return true;

    if (event->type() == QEvent::Gesture && handlePinchGesture(event, viewport()))
        return true;

    const bool handled = QScrollArea::viewportEvent(event);
    if (syncAfter)
        syncFloatingScrollBar();
    return handled;
}

void ScrollView::wheelEvent(QWheelEvent* event)
{
    if (handleZoomWheel(event, this))
        return;

    if (shouldSuppressScrollWheel()) {
        event->accept();
        return;
    }

    // Mouse wheels and WSL/RDP commonly arrive as angle-only, no-phase
    // events. Preserve Qt's native wheel-distance calculation, but animate the
    // resulting scrollbar target so a single notch is presented across
    // several frames. Pixel/phase-based touchpad input remains native.
    if (handleDiscreteWheel(event))
        return;

    // Direct manipulation must win immediately over an in-flight discrete
    // wheel animation.
    stopAnimations();
    // A disabled or exhausted native scrollbar can accept trackpad events without moving.
    // zh_CN: 被禁用或到达边界的原生滚动条可能接收触控板事件却不移动。
    const QPoint delta = event->pixelDelta().isNull() ? event->angleDelta() : event->pixelDelta();
    // A gesture can begin or end without a delta. Let Qt handle those phase changes.
    if (!delta.isNull()) {
        const bool horizontal = qAbs(delta.x()) > qAbs(delta.y());
        const Axis axis = horizontal ? Axis::Horizontal : Axis::Vertical;
        const auto* bar = horizontal ? horizontalScrollBar() : verticalScrollBar();
        if (!isAxisEnabled(axis) || !bar->isEnabled() || bar->maximum() <= bar->minimum()) {
            event->setAccepted(!m_scrollChainingEnabled && hasScrollableRange());
            return;
        }
        // Qt already accounts for natural scrolling in the event delta.
        const int distance = horizontal ? delta.x() : delta.y();
        const bool towardsMinimum = (distance > 0) == bar->invertedControls();
        if (m_scrollChainingEnabled && bar->value() == (towardsMinimum ? bar->minimum() : bar->maximum())) {
            event->ignore();
            return;
        }
    }

    QScrollArea::wheelEvent(event);

    // Consume boundary wheel events when chaining is disabled and a scrollable range exists,
    // preventing nested scrollers from panning an outer host page mid-gesture.
    if (!m_scrollChainingEnabled && !event->isAccepted() && hasScrollableRange())
        event->accept();
}

bool ScrollView::handleDiscreteWheel(QWheelEvent* event)
{
    if (!event || fluentWheelInputKind(event) != FluentWheelInputKind::NoPhaseDiscrete
        || event->angleDelta().isNull()) {
        return false;
    }

    const bool horizontal = qAbs(event->angleDelta().x()) > qAbs(event->angleDelta().y());
    const Axis axis = horizontal ? Axis::Horizontal : Axis::Vertical;
    QScrollBar* scrollBar = horizontal ? horizontalScrollBar() : verticalScrollBar();
    QPropertyAnimation* animation = horizontal ? m_horizontalAnimation : m_verticalAnimation;

    event->ignore();
    if (!scrollBar || !isAxisEnabled(axis)) {
        if (!m_scrollChainingEnabled && hasScrollableRange())
            event->accept();
        return true;
    }

    const int currentValue = scrollBar->value();
    int nativeWheelValue = currentValue;
    {
        // Let QScrollBar retain Qt's platform wheel-line, modifier, inverted,
        // and fractional-delta behavior without exposing its immediate jump.
        // Blocking signals keeps QAbstractScrollArea's content stationary
        // while the target is sampled and the current value is restored.
        const QSignalBlocker blocker(scrollBar);
        QCoreApplication::sendEvent(scrollBar, event);
        nativeWheelValue = scrollBar->value();
        scrollBar->setValue(currentValue);
    }

    const int wheelStep = nativeWheelValue - currentValue;
    if (wheelStep != 0) {
        int baseValue = currentValue;
        if (animation && animation->state() == QAbstractAnimation::Running) {
            const int pendingValue = clampedTarget(scrollBar, animation->endValue().toInt());
            const int pendingStep = pendingValue - currentValue;
            const bool sameDirection = (pendingStep > 0 && wheelStep > 0) || (pendingStep < 0 && wheelStep < 0);
            if (sameDirection)
                baseValue = pendingValue;
        }

        const qint64 extendedTarget = static_cast<qint64>(baseValue) + static_cast<qint64>(wheelStep);
        const int targetValue = static_cast<int>(std::clamp<qint64>(extendedTarget,
            static_cast<qint64>(scrollBar->minimum()), static_cast<qint64>(scrollBar->maximum())));

        const bool alreadyHeadingThere = animation && animation->state() == QAbstractAnimation::Running
            && clampedTarget(scrollBar, animation->endValue().toInt()) == targetValue;
        if (targetValue != currentValue && !alreadyHeadingThere)
            animateScrollBar(scrollBar, animation, targetValue, true);
        event->accept();
        return true;
    }

    // Match the existing ScrollView chaining contract at an edge while still
    // preserving QScrollBar's accepted state for fractional wheel deltas.
    if (!m_scrollChainingEnabled && !event->isAccepted() && hasScrollableRange()) {
        event->accept();
    }
    return true;
}

bool ScrollView::hasScrollableRange() const
{
    const QScrollBar* vertical = verticalScrollBar();
    const QScrollBar* horizontal = horizontalScrollBar();
    return (isAxisEnabled(Axis::Vertical) && vertical && vertical->maximum() > vertical->minimum())
        || (isAxisEnabled(Axis::Horizontal) && horizontal && horizontal->maximum() > horizontal->minimum());
}

void ScrollView::applyScrollPolicies()
{
    applyAxisPolicy(Axis::Horizontal);
    applyAxisPolicy(Axis::Vertical);
}

void ScrollView::applyAxisPolicy(Axis axis)
{
    const ScrollBarVisibility visibility = visibilityForAxis(axis);
    const bool enabled = isAxisEnabled(axis);

    // Vertical Visible mode hides the native bar (no gutter) and floats a synced ScrollBar over the right edge
    // so full-width content never reflows; horizontal bars keep standard policies.
    const bool verticalOverlay = axis == Axis::Vertical && enabled && visibility == ScrollBarVisibility::Visible;

    Qt::ScrollBarPolicy policy = Qt::ScrollBarAsNeeded;
    if (!enabled || visibility == ScrollBarVisibility::Disabled || visibility == ScrollBarVisibility::Hidden) {
        policy = Qt::ScrollBarAlwaysOff;
    } else if (visibility == ScrollBarVisibility::Visible) {
        policy = verticalOverlay ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAlwaysOn;
    }

    QScrollBar* scrollBar = axis == Axis::Horizontal ? horizontalScrollBar() : verticalScrollBar();
    scrollBar->setEnabled(enabled);
    if (!enabled)
        scrollBar->setValue(scrollBar->minimum());

    if (axis == Axis::Horizontal) {
        setHorizontalScrollBarPolicy(policy);
    } else {
        setVerticalScrollBarPolicy(policy);
        syncFloatingScrollBar();
    }
}

void ScrollView::syncFloatingScrollBar()
{
    if (!m_floatingVerticalBar)
        return;

    QScrollBar* real = verticalScrollBar();
    const bool overlay = isAxisEnabled(Axis::Vertical)
        && visibilityForAxis(Axis::Vertical) == ScrollBarVisibility::Visible;
    const bool scrollable = real->maximum() > real->minimum();

    m_floatingVerticalBar->setRange(real->minimum(), real->maximum());
    m_floatingVerticalBar->setPageStep(real->pageStep());
    m_floatingVerticalBar->setSingleStep(real->singleStep());
    if (m_floatingVerticalBar->value() != real->value())
        m_floatingVerticalBar->setValue(real->value());

    m_floatingVerticalBar->setVisible(overlay && scrollable);
    positionFloatingScrollBar();
}

void ScrollView::positionFloatingScrollBar()
{
    if (!m_floatingVerticalBar)
        return;
    QWidget* area = viewport();
    if (!area)
        return;
    const int thickness = m_floatingVerticalBar->thickness();
    const QRect target(qMax(0, area->width() - thickness), 0, thickness, qMax(0, area->height()));
    if (m_floatingVerticalBar->geometry() != target)
        m_floatingVerticalBar->setGeometry(target);
    // Keep overlay above content even when rendered off-screen with a hidden ancestor.
    if (!m_floatingVerticalBar->isHidden())
        m_floatingVerticalBar->raise();
}

void ScrollView::updateViewportPalette()
{
    QWidget* area = viewport();
    if (!area)
        return;

    const bool preserve = property(PreserveParentSurface).toBool() || area->property(PreserveParentSurface).toBool();
    const QBrush background = preserve ? QBrush(Qt::NoBrush) : QBrush(themeColorsRef().bgCanvas);
    QPalette pal = area->palette();
    pal.setBrush(QPalette::Window, background);
    pal.setBrush(QPalette::Base, background);
    area->setPalette(pal);
    area->setAutoFillBackground(!preserve);
}

void ScrollView::updateCornerWidget()
{
    if (!m_cornerWidget)
        return;

    m_cornerWidget->setAutoFillBackground(false);
    m_cornerWidget->setAttribute(Qt::WA_NoSystemBackground);
    m_cornerWidget->update();
}

void ScrollView::stopAnimations()
{
    if (m_horizontalAnimation)
        m_horizontalAnimation->stop();
    if (m_verticalAnimation)
        m_verticalAnimation->stop();
}

void ScrollView::stopZoomAnimation()
{
    if (m_zoomAnimation)
        m_zoomAnimation->stop();
    m_zoomAnimationAnchor = QPointF(-1.0, -1.0);
}

void ScrollView::animateScrollBar(QScrollBar* scrollBar, QPropertyAnimation* animation, int targetValue, bool fast)
{
    if (!scrollBar || !animation)
        return;

    if (scrollBar->value() == targetValue) {
        animation->stop();
        return;
    }

    const auto anim = themeAnimation();
    animation->stop();
    animation->setTargetObject(scrollBar);
    animation->setPropertyName("value");
    animation->setDuration(fast ? anim.fast : anim.normal);
    animation->setEasingCurve(anim.decelerate);
    animation->setStartValue(scrollBar->value());
    animation->setEndValue(targetValue);
    ::fluent::detail::startMotionTransition(animation, fast ? anim.fast : anim.normal);
}

int ScrollView::clampedTarget(QScrollBar* scrollBar, int value) const
{
    if (!scrollBar)
        return 0;
    return std::clamp(value, scrollBar->minimum(), scrollBar->maximum());
}

bool ScrollView::isAxisEnabled(Axis axis) const
{
    return modeForAxis(axis) != ScrollMode::Disabled && visibilityForAxis(axis) != ScrollBarVisibility::Disabled;
}

ScrollView::ScrollMode ScrollView::modeForAxis(Axis axis) const
{
    return axis == Axis::Horizontal ? m_horizontalScrollMode : m_verticalScrollMode;
}

ScrollView::ScrollBarVisibility ScrollView::visibilityForAxis(Axis axis) const
{
    return axis == Axis::Horizontal ? m_horizontalScrollBarVisibility : m_verticalScrollBarVisibility;
}

void ScrollView::captureContentBaseSize()
{
    QWidget* content = QScrollArea::widget();
    if (!content) {
        m_unscaledContentSize = QSizeF();
        return;
    }

    if (m_zoomAwareContent) {
        const QSizeF size = m_zoomAwareContent->scrollViewUnscaledSize();
        if (size.isValid() && !size.isEmpty()) {
            m_unscaledContentSize = QSizeF(std::max(1.0, size.width()), std::max(1.0, size.height()));
            return;
        }
    }

    QSize size = content->size();
    if (size.isEmpty())
        size = content->sizeHint();
    if (size.isEmpty())
        size = content->minimumSizeHint();

    m_unscaledContentSize = QSizeF(std::max(1, size.width()), std::max(1, size.height()));
}

void ScrollView::applyZoomToContent()
{
    QWidget* content = QScrollArea::widget();
    if (!content || m_unscaledContentSize.isEmpty())
        return;

    // Let QScrollArea manage widgetResizable content; pinning a fixed zoom size would collapse flow layouts.
    if (widgetResizable())
        return;

    const QSize scaledSize(std::max(1, qRound(m_unscaledContentSize.width() * m_zoomFactor)),
        std::max(1, qRound(m_unscaledContentSize.height() * m_zoomFactor)));
    if (m_zoomAwareContent)
        m_zoomAwareContent->setScrollViewZoomFactor(m_zoomFactor);
    content->setFixedSize(scaledSize);
    content->update();
}

void ScrollView::setZoomFactorAt(qreal factor, const QPointF& viewportAnchor)
{
    const qreal target = clampedZoomFactor(factor);
    if (qFuzzyCompare(m_zoomFactor, target))
        return;

    const qreal previous = std::max(0.01, m_zoomFactor);
    const QPointF anchor = effectiveZoomAnchor(viewportAnchor);
    const QPointF contentAnchor((horizontalOffset() + anchor.x()) / previous,
        (verticalOffset() + anchor.y()) / previous);

    m_zoomFactor = target;
    applyZoomToContent();

    horizontalScrollBar()->setValue(
        clampedTarget(horizontalScrollBar(), qRound(contentAnchor.x() * target - anchor.x())));
    verticalScrollBar()->setValue(clampedTarget(verticalScrollBar(), qRound(contentAnchor.y() * target - anchor.y())));
    emit zoomFactorChanged();
}

QPointF ScrollView::defaultZoomAnchor() const
{
    const QRect area = viewport() ? viewport()->rect() : rect();
    return QPointF(area.width() / 2.0, area.height() / 2.0);
}

QPointF ScrollView::effectiveZoomAnchor(const QPointF& viewportAnchor) const
{
    if (viewportAnchor.x() >= 0.0 && viewportAnchor.y() >= 0.0)
        return viewportAnchor;
    return defaultZoomAnchor();
}

qreal ScrollView::clampedZoomFactor(qreal factor) const
{
    if (!std::isfinite(factor))
        return m_zoomFactor;
    return std::clamp(factor, m_minZoomFactor, m_maxZoomFactor);
}

bool ScrollView::handleZoomWheel(QWheelEvent* event, QObject* source)
{
    if (!event || m_zoomMode != ZoomMode::Enabled)
        return false;
    if (!(event->modifiers() & Qt::ControlModifier))
        return false;

    qreal wheelSteps = 0.0;
    if (!event->pixelDelta().isNull()) {
        wheelSteps = event->pixelDelta().y() / 120.0;
    } else if (!event->angleDelta().isNull()) {
        wheelSteps = event->angleDelta().y() / 120.0;
    }
    if (qFuzzyIsNull(wheelSteps))
        return false;

    const QPointF anchor = mapEventPositionToViewport(source, fluentWheelPosition(event));
    stopZoomAnimation();
    setZoomFactorAt(m_zoomFactor * std::pow(1.1, wheelSteps), anchor);
    event->accept();
    return true;
}

bool ScrollView::shouldSuppressScrollWheel() const
{
    if (m_zoomMode != ZoomMode::Enabled)
        return false;
    if (m_nativeZoomGestureActive && m_nativeZoomGestureHasZoomed)
        return true;
    return m_lastNativeZoomGestureTime.isValid()
        && m_lastNativeZoomGestureTime.elapsed() < NativeZoomPinchSuppressionMs;
}

bool ScrollView::handleNativeGesture(QEvent* event, QObject* source)
{
    if (!event || m_zoomMode != ZoomMode::Enabled)
        return false;

    auto* gesture = static_cast<FluentNativeGestureEvent*>(event);
    switch (gesture->gestureType()) {
    case Qt::BeginNativeGesture:
        stopZoomAnimation();
        m_nativeZoomGestureActive = true;
        m_nativeZoomGestureHasZoomed = false;
        gesture->accept();
        return true;
    case Qt::ZoomNativeGesture: {
        const QPointF anchor = mapEventPositionToViewport(source, fluentNativeGesturePosition(gesture));
        m_lastNativeZoomGestureTime.restart();
        m_nativeZoomGestureActive = true;
        m_nativeZoomGestureHasZoomed = true;
        const qreal scale = std::clamp(1.0 + gesture->value(), 0.25, 4.0);
        setZoomFactorAt(m_zoomFactor * scale, anchor);
        gesture->accept();
        return true;
    }
    case Qt::SmartZoomNativeGesture:
        if (!shouldSuppressScrollWheel()) {
            const qreal target = gesture->value() > 0.0 ? std::min(2.0, m_maxZoomFactor) : 1.0;
            zoomTo(target, true);
        }
        gesture->accept();
        return true;
    case Qt::EndNativeGesture:
        if (m_nativeZoomGestureHasZoomed)
            m_lastNativeZoomGestureTime.restart();
        m_nativeZoomGestureActive = false;
        m_nativeZoomGestureHasZoomed = false;
        gesture->accept();
        return true;
    default:
        return false;
    }
}

bool ScrollView::handlePinchGesture(QEvent* event, QObject* source)
{
    if (!event || m_zoomMode != ZoomMode::Enabled)
        return false;

    auto* gestureEvent = static_cast<QGestureEvent*>(event);
    auto* pinch = static_cast<QPinchGesture*>(gestureEvent->gesture(Qt::PinchGesture));
    if (!pinch)
        return false;

    if (::compatibility::detail::usesNativePinchGestures()) {
        gestureEvent->accept(pinch);
        return true;
    }

    if (shouldSuppressScrollWheel()) {
        gestureEvent->accept(pinch);
        return true;
    }

    if (pinch->state() == Qt::GestureStarted)
        stopZoomAnimation();

    if (pinch->state() == Qt::GestureFinished || pinch->state() == Qt::GestureCanceled) {
        gestureEvent->accept(pinch);
        return true;
    }

    if (pinch->changeFlags() & QPinchGesture::ScaleFactorChanged) {
        qreal scale = pinch->scaleFactor();
        if (pinch->lastScaleFactor() > 0.0)
            scale /= pinch->lastScaleFactor();
        setZoomFactorAt(m_zoomFactor * scale, mapEventPositionToViewport(source, pinch->centerPoint()));
    }
    gestureEvent->accept(pinch);
    return true;
}

QPointF ScrollView::mapEventPositionToViewport(QObject* source, const QPointF& position) const
{
    QWidget* area = viewport();
    if (!area)
        return position;

    auto* sourceWidget = qobject_cast<QWidget*>(source);
    if (!sourceWidget || sourceWidget == area)
        return position;

    return QPointF(area->mapFromGlobal(sourceWidget->mapToGlobal(position.toPoint())));
}

} // namespace fluent::scrolling
