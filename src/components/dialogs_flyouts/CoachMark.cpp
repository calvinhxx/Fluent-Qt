#include "components/dialogs_flyouts/CoachMark.h"

#include <QApplication>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPoint>
#include <QPointer>
#include <QPolygon>
#include <QPolygonF>
#include <QPropertyAnimation>
#include <QRect>
#include <QResizeEvent>
#include <QTimer>
#include <algorithm>
#include <utility>

#include "components/dialogs_flyouts/private/TransientSurfaceAccessibility_p.h"
#include "components/foundation/overlay/OverlayCoordinator.h"
#include "components/foundation/overlay/OverlayPresentation_p.h"
#include "components/foundation/overlay/OverlayShadow.h"
#include "components/foundation/overlay/OverlayWindow.h"
#include "components/foundation/private/MotionPolicy_p.h"

namespace fluent::dialogs_flyouts {

namespace {

void refreshFluentDescendants(QWidget* root)
{
    if (!root)
        return;

    const auto children = root->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* child : children) {
        if (auto* fluentChild = dynamic_cast<FluentElement*>(child))
            fluentChild->onThemeUpdated();
        refreshFluentDescendants(child);
    }
}

constexpr int kTailSize = 9;
constexpr int kTargetGap = 10;

} // namespace

CoachMark::CoachMark(QWidget* owner, SurfaceMode /*surfaceMode*/) : QWidget(owner), m_owner(owner)
{
    detail::ensureTransientSurfaceAccessibilityFactory();
    m_overlayCoordinator = new ::fluent::overlay::OverlayCoordinator(this, this);
    connect(m_overlayCoordinator, &::fluent::overlay::OverlayCoordinator::hostGeometryChanged, this, [this]() {
        if (m_open)
            reposition(/*animated*/ false);
    });
    setObjectName(QStringLiteral("CoachMark"));
    attachToOwnerTopLevel();
    setWindowFlags(Qt::Widget);
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::NoFocus);

    m_opacityEffect = new QGraphicsOpacityEffect(this);
    m_opacityEffect->setOpacity(0.0);
    setGraphicsEffect(m_opacityEffect);

    m_contentHost = new QWidget(this);
    m_contentHost->setObjectName(QStringLiteral("CoachMarkContent"));

    m_fadeAnim = new QPropertyAnimation(this, "fadeOpacity", this);
    connect(m_fadeAnim, &QPropertyAnimation::finished, this, [this]() {
        if (!m_open) {
            hide();
            emit closed();
        } else {
            emit opened();
        }
    });
    m_moveAnim = new QPropertyAnimation(this, "pos", this);

    const int margin = ::fluent::overlay::defaultShadowMargin();
    resize(m_cardSize.width() + 2 * margin, m_cardSize.height() + 2 * margin);
    m_contentHost->setGeometry(cardRect());
    onThemeUpdated();
}

CoachMark::~CoachMark()
{
    cancelPendingTarget();
    if (qApp)
        qApp->removeEventFilter(this);
}

void CoachMark::onThemeUpdated()
{
    update();
    refreshFluentDescendants(this);
}

void CoachMark::setCardSize(const QSize& size)
{
    if (m_cardSize == size)
        return;
    m_cardSize = size;
    const int margin = ::fluent::overlay::defaultShadowMargin();
    resize(size.width() + 2 * margin, size.height() + 2 * margin);
    m_contentHost->setGeometry(cardRect());
    if (m_open)
        reposition(/*animated*/ false);
}

void CoachMark::setTarget(QWidget* target)
{
    if (m_target == target)
        return;
    m_target = target;
    detail::notifyTransientSurfaceAccessibilityRelationChanged(this);
    if (syncThemeOverrideFromSource())
        onThemeUpdated();
    if (m_open) {
        reposition(/*animated*/ true);
        m_overlayCoordinator->raiseStack();
    }
}

void CoachMark::setPlacement(Placement placement)
{
    if (m_placement == placement)
        return;
    m_placement = placement;
    if (m_open) {
        reposition(/*animated*/ true);
        m_overlayCoordinator->raiseStack();
    }
}

void CoachMark::setTargetTimeout(int timeoutMs)
{
    const int normalized = (std::max)(0, timeoutMs);
    if (m_targetTimeout == normalized)
        return;
    m_targetTimeout = normalized;
    emit targetTimeoutChanged(m_targetTimeout);
}

void CoachMark::cancelPendingTarget()
{
    if (m_pendingTargetTimer)
        m_pendingTargetTimer->stop();
    m_pendingTargetResolver = nullptr;
    m_pendingTimeoutMs = 0;
    m_pendingElapsed.invalidate();
}

void CoachMark::openWhenTargetReady(std::function<QWidget*()> resolver, int timeoutMs)
{
    cancelPendingTarget();
    const int effectiveTimeout = (timeoutMs >= 0) ? timeoutMs : m_targetTimeout;
    if (!resolver) {
        if (effectiveTimeout > 0)
            emit targetTimedOut();
        return;
    }

    auto isTargetReady = [](QWidget* candidate) {
        return candidate && !candidate->rect().isEmpty() && ::fluent::overlay::isAnchorVisibleInTopLevel(candidate);
    };

    QPointer<CoachMark> guard(this);
    QWidget* immediate = resolver();
    if (!guard)
        return;
    if (isTargetReady(immediate)) {
        setTarget(immediate);
        open();
        return;
    }

    m_pendingTargetResolver = std::move(resolver);
    m_pendingTimeoutMs = effectiveTimeout;
    m_pendingElapsed.start();
    if (!m_pendingTargetTimer) {
        m_pendingTargetTimer = new QTimer(this);
        m_pendingTargetTimer->setInterval(25);
        connect(m_pendingTargetTimer, &QTimer::timeout, this, &CoachMark::pollPendingTarget);
    }
    m_pendingTargetTimer->start();
}

void CoachMark::pollPendingTarget()
{
    if (!m_pendingTargetResolver) {
        cancelPendingTarget();
        return;
    }
    const auto resolver = m_pendingTargetResolver;
    QPointer<CoachMark> guard(this);
    QWidget* candidate = resolver();
    if (!guard)
        return;
    if (candidate && !candidate->rect().isEmpty() && ::fluent::overlay::isAnchorVisibleInTopLevel(candidate)) {
        cancelPendingTarget();
        setTarget(candidate);
        open();
        return;
    }
    if (m_pendingTimeoutMs > 0 && m_pendingElapsed.elapsed() >= m_pendingTimeoutMs) {
        cancelPendingTarget();
        emit targetTimedOut();
    }
}

void CoachMark::open()
{
    cancelPendingTarget();
    if (m_open)
        return;
    m_open = true;
    attachToOwnerTopLevel();
    if (syncThemeOverrideFromSource())
        onThemeUpdated();
    reposition(/*animated*/ false);
    setFadeOpacity(0.0);
    show();
    m_overlayCoordinator->raiseStack();
    if (qApp)
        qApp->installEventFilter(this);
    m_fadeAnim->stop();
    m_fadeAnim->setDuration(themeAnimation().normal);
    m_fadeAnim->setEasingCurve(themeAnimation().decelerate);
    m_fadeAnim->setStartValue(0.0);
    m_fadeAnim->setEndValue(1.0);
    QPointer<CoachMark> guard(this);
    emit openChanged(true);
    if (!guard || !m_open)
        return;
    detail::notifyCoachMarkAccessibilityOpenChanged(this, true);
    ::fluent::detail::startMotionTransition(m_fadeAnim, themeAnimation().normal);
}

void CoachMark::close()
{
    cancelPendingTarget();
    if (!m_open)
        return;
    m_open = false;
    if (qApp)
        qApp->removeEventFilter(this);
    m_moveAnim->stop();
    m_fadeAnim->stop();
    m_fadeAnim->setDuration(themeAnimation().normal);
    m_fadeAnim->setEasingCurve(themeAnimation().exit);
    m_fadeAnim->setStartValue(fadeOpacity());
    m_fadeAnim->setEndValue(0.0);
    QPointer<CoachMark> guard(this);
    emit openChanged(false);
    if (!guard || m_open)
        return;
    detail::notifyCoachMarkAccessibilityOpenChanged(this, false);
    ::fluent::detail::startMotionTransition(m_fadeAnim, themeAnimation().normal);
}

void CoachMark::setOpen(bool open)
{
    if (open)
        this->open();
    else
        close();
}

bool CoachMark::eventFilter(QObject* watched, QEvent* event)
{
    if (!event || !m_open)
        return QWidget::eventFilter(watched, event);

    if (event->type() == QEvent::Destroy && watched == m_target) {
        m_target = nullptr;
        detail::notifyTransientSurfaceAccessibilityRelationChanged(this);
        close();
        return false;
    }

    if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        QWidget* ownerTopLevel = m_overlayCoordinator ? m_overlayCoordinator->topLevelWidget() : nullptr;
        if (!ownerTopLevel)
            ownerTopLevel = m_owner ? ::fluent::overlay::presentedTopLevel(m_owner) : window();
        if (!ownerTopLevel || ::fluent::overlay::eventTopLevel(watched) != ownerTopLevel) {
            return QWidget::eventFilter(watched, event);
        }

        QWidget* eventWidget = qobject_cast<QWidget*>(watched);
        if (!eventWidget)
            eventWidget = QApplication::focusWidget();
        QWidget* eventSurface = ::fluent::overlay::enclosingOverlaySurface(eventWidget);
        if (eventSurface && eventSurface != this)
            return QWidget::eventFilter(watched, event);

        close();
        event->accept();
        return true;
    }

    QWidget* trackingAnchor = m_target ? m_target.data() : (m_owner ? m_owner.data() : parentWidget());
    if (::fluent::overlay::anchorGeometryMayChange(watched, event, trackingAnchor))
        queueTargetSync();
    return QWidget::eventFilter(watched, event);
}

void CoachMark::queueTargetSync()
{
    if (m_targetSyncPending)
        return;
    m_targetSyncPending = true;
    QTimer::singleShot(0, this, [this]() {
        m_targetSyncPending = false;
        syncToTarget();
    });
}

void CoachMark::syncToTarget()
{
    if (!m_open)
        return;
    if (syncThemeOverrideFromSource())
        onThemeUpdated();
    if (m_target && !::fluent::overlay::isAnchorVisibleInTopLevel(m_target)) {
        close();
        return;
    }
    reposition(/*animated*/ false);
    m_overlayCoordinator->raiseStack();
}

QRect CoachMark::cardRect() const
{
    return ::fluent::overlay::visibleCardRect(rect());
}

bool CoachMark::syncThemeOverrideFromSource()
{
    QWidget* source = m_target ? m_target.data() : m_owner.data();
    return ::fluent::overlay::syncInheritedThemeOverride(this, source);
}

void CoachMark::attachToOwnerTopLevel()
{
    QWidget* top = m_owner ? ::fluent::overlay::presentedTopLevel(m_owner) : parentWidget();
    if (!top)
        return;
    m_overlayCoordinator->attachTo(top);
}

double CoachMark::fadeOpacity() const
{
    return m_opacityEffect ? m_opacityEffect->opacity() : 1.0;
}

void CoachMark::setFadeOpacity(double opacity)
{
    const double clamped = qBound(0.0, opacity, 1.0);
    if (clamped >= 1.0 - 1e-6) {
        // Detach the idle opacity effect once settled so QWidget::render() composites cleanly.
        if (m_opacityEffect && graphicsEffect() == m_opacityEffect) {
            m_opacityEffect = nullptr;
            setGraphicsEffect(nullptr);
        } else {
            m_opacityEffect = nullptr;
        }
        update();
        return;
    }
    if (!m_opacityEffect || graphicsEffect() != m_opacityEffect) {
        m_opacityEffect = new QGraphicsOpacityEffect(this);
        setGraphicsEffect(m_opacityEffect);
    }
    m_opacityEffect->setOpacity(clamped);
    update();
}

void CoachMark::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_contentHost)
        m_contentHost->setGeometry(cardRect());
}

void CoachMark::reposition(bool animated)
{
    const int margin = ::fluent::overlay::defaultShadowMargin();
    const QSize win = size();
    QWidget* ownerWindow = m_overlayCoordinator->topLevelWidget();
    if (!ownerWindow)
        ownerWindow = m_owner ? ::fluent::overlay::presentedTopLevel(m_owner) : parentWidget();

    if (!m_target) {
        m_tailVisible = false;
        const QRect ref = ownerWindow ? ::fluent::overlay::overlaySurfaceRect(ownerWindow) : QRect(QPoint(0, 0), win);
        const QPoint centered(ref.center().x() - win.width() / 2, ref.center().y() - win.height() / 2);
        if (animated && isVisible()) {
            m_moveAnim->stop();
            m_moveAnim->setDuration(themeAnimation().normal);
            m_moveAnim->setEasingCurve(themeAnimation().decelerate);
            m_moveAnim->setStartValue(pos());
            m_moveAnim->setEndValue(centered);
            ::fluent::detail::startMotionTransition(m_moveAnim, themeAnimation().normal);
        } else {
            move(centered);
        }
        update();
        return;
    }

    const QRect targetRef = ::fluent::overlay::presentedTopLevel(m_target) == ownerWindow
        ? ::fluent::overlay::presentedRectInTopLevel(m_target)
        : QRect(ownerWindow->mapFromGlobal(::fluent::overlay::presentedPointToGlobal(m_target, QPoint())),
              ::fluent::overlay::presentedRectInTopLevel(m_target).size());
    const Placement p = (m_placement == Auto) ? Bottom : m_placement;

    QPoint topLeft;
    m_tailVisible = true;
    switch (p) {
    case Right:
        m_tailEdge = 3;
        topLeft = QPoint(targetRef.right() + kTargetGap + kTailSize - margin,
            targetRef.center().y() - win.height() / 2);
        break;
    case Left:
        m_tailEdge = 4;
        topLeft = QPoint(targetRef.left() - kTargetGap - kTailSize - (win.width() - margin),
            targetRef.center().y() - win.height() / 2);
        break;
    case Top:
        m_tailEdge = 2;
        topLeft = QPoint(targetRef.center().x() - win.width() / 2,
            targetRef.top() - kTargetGap - kTailSize - (win.height() - margin));
        break;
    default:
        m_tailEdge = 1;
        topLeft = QPoint(targetRef.center().x() - win.width() / 2,
            targetRef.bottom() + kTargetGap + kTailSize - margin);
        break;
    }

    if (ownerWindow)
        topLeft = ::fluent::overlay::clampCardTopLeft(topLeft, win, ::fluent::overlay::overlaySurfaceRect(ownerWindow),
            0);

    const QRect card = ::fluent::overlay::visibleCardRect(QRect(QPoint(0, 0), win));
    const int inset = themeRadius().overlay + kTailSize;
    const bool horizontalEdge = m_tailEdge == 1 || m_tailEdge == 2;
    const int first = (horizontalEdge ? card.left() : card.top()) + inset;
    const int last = (horizontalEdge ? card.right() : card.bottom()) - inset;
    m_tailVisible = first <= last;
    if (m_tailVisible) {
        const QPoint local = targetRef.center() - topLeft;
        m_tailCenter = qBound(first, horizontalEdge ? local.x() : local.y(), last);
    }

    if (animated && isVisible()) {
        m_moveAnim->stop();
        m_moveAnim->setDuration(themeAnimation().normal);
        m_moveAnim->setEasingCurve(themeAnimation().decelerate);
        m_moveAnim->setStartValue(pos());
        m_moveAnim->setEndValue(topLeft);
        ::fluent::detail::startMotionTransition(m_moveAnim, themeAnimation().normal);
    } else {
        move(topLeft);
    }
    update();
}

void CoachMark::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRect card = cardRect();
    const int r = themeRadius().overlay;
    ::fluent::overlay::paintLayeredShadow(painter, card, r, themeShadow(Elevation::High));

    QPainterPath path;
    path.addRoundedRect(card, r, r);
    if (m_tailVisible) {
        QPolygon tail;
        switch (m_tailEdge) {
        case 1:
            tail << QPoint(m_tailCenter - kTailSize, card.top()) << QPoint(m_tailCenter + kTailSize, card.top())
                 << QPoint(m_tailCenter, card.top() - kTailSize);
            break;
        case 2:
            tail << QPoint(m_tailCenter - kTailSize, card.bottom()) << QPoint(m_tailCenter + kTailSize, card.bottom())
                 << QPoint(m_tailCenter, card.bottom() + kTailSize);
            break;
        case 3:
            tail << QPoint(card.left(), m_tailCenter - kTailSize) << QPoint(card.left(), m_tailCenter + kTailSize)
                 << QPoint(card.left() - kTailSize, m_tailCenter);
            break;
        default:
            tail << QPoint(card.right(), m_tailCenter - kTailSize) << QPoint(card.right(), m_tailCenter + kTailSize)
                 << QPoint(card.right() + kTailSize, m_tailCenter);
            break;
        }
        QPainterPath tailPath;
        tailPath.addPolygon(QPolygonF(tail));
        path = path.united(tailPath);
    }

    const auto& colors = themeColorsRef();

    painter.setBrush(colors.bgLayer);
    painter.setPen(QPen(colors.strokeDefault));
    painter.drawPath(path);
}

} // namespace fluent::dialogs_flyouts
