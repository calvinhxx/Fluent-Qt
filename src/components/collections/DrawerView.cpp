#include "compatibility/PaintCompat.h"
#include "compatibility/InputEventCompat.h"
#include "DrawerView.h"

#include <algorithm>
#include <cmath>

#include <QAbstractScrollArea>
#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QGraphicsEffect>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QScrollBar>
#include <QWheelEvent>

#include "design/Spacing.h"
#include "components/foundation/overlay/OverlayCoordinator.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/overlay/OverlayScrim.h"
#include "components/foundation/overlay/OverlayWindow.h"
#include "components/foundation/private/MotionPolicy_p.h"
#include "components/foundation/private/PaintedSurface_p.h"
#include "components/collections/private/DrawerViewAccessibility_p.h"

namespace fluent::collections {

namespace {
constexpr qreal kPositionEpsilon = 0.0001;
constexpr int kDefaultCrossAxis = 480;
constexpr int kMinimumDrawerLength = 1;

// Forces the widget to render into an offscreen QPixmap (with full alpha channel)
// before compositing to the parent.  Unlike QGraphicsOpacityEffect at opacity=1.0
// (which Qt short-circuits to drawSource(), skipping the offscreen step), this
// effect always calls sourcePixmap() so that CompositionMode_Source + transparent
// fill in paintEvent correctly produces alpha=0 corner pixels on macOS child widgets.
class DrawerAlphaEffect : public QGraphicsEffect {
public:
    explicit DrawerAlphaEffect(QObject* parent = nullptr) : QGraphicsEffect(parent) {}
    QRectF boundingRectFor(const QRectF& rect) const override { return rect; }

protected:
    void draw(QPainter* painter) override
    {
        QPoint offset;
        const QPixmap pixmap = sourcePixmap(Qt::LogicalCoordinates, &offset);
        if (!pixmap.isNull())
            fluentDrawPixmapAt(*painter, offset, pixmap);
    }
};
} // namespace

DrawerView::DrawerView(QWidget* parent) : QWidget(parent), m_originalParent(parent)
{
    detail::ensureDrawerViewAccessibilityFactory();
    m_overlayCoordinator = new ::fluent::overlay::OverlayCoordinator(this, this);
    m_overlayCoordinator->setClosePolicy(m_closePolicy.testFlag(CloseOnPressOutside),
        m_closePolicy.testFlag(CloseOnEscape));
    m_overlayCoordinator->setModal(true);
    m_overlayCoordinator->setDim(true);
    m_overlayCoordinator->setHitTest([this](const QPoint& global) { return isPointInsidePanel(global); });
    connect(m_overlayCoordinator, &::fluent::overlay::OverlayCoordinator::dismissRequested, this, [this] { close(); });

    connect(m_overlayCoordinator, &::fluent::overlay::OverlayCoordinator::hostGeometryChanged, this, [this]() {
        if (!isVisible() && !m_isOpen && !m_drag.active)
            return;
        if (!isInteractionHostVisible()) {
            deactivateForHiddenHost();
            return;
        }
        updateOverlayGeometry();
    });

    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_Hover);
    setMouseTracking(true);

    // Force offscreen alpha compositing so rounded corners stay transparent on macOS child widgets.
    setGraphicsEffect(new DrawerAlphaEffect(this));
    setFocusPolicy(Qt::StrongFocus);
    resize(sizeHint());
    hide();

    m_positionAnimation = new QPropertyAnimation(this, "position", this);
    connect(m_positionAnimation, &QPropertyAnimation::finished, this, [this]() {
        const TransitionTarget target = m_transitionTarget;
        QPointer<DrawerView> guard(this);
        if (target == TransitionTarget::Open)
            finalizeOpened();
        else if (target == TransitionTarget::Closed)
            finalizeClosed();
        if (guard && m_transitionTarget == target)
            m_transitionTarget = TransitionTarget::None;
    });

    qRegisterMetaType<QList<qreal>>("QList<qreal>");
    ensureApplicationEventFilter();
    m_overlayCoordinator->attachTo(resolveTopLevelWidget());
    onThemeUpdated();
}

DrawerView::~DrawerView()
{
    removeApplicationEventFilter();
    stopAnimation();
    destroyScrim();
    releaseContentWidget(true, true);
}

void DrawerView::updatePublishedSurface()
{
    const QColor fill =
        property("fluentSkipSurfacePaint").toBool() ? QColor(Qt::transparent) : themeColorsRef().bgLayer;
    const bool opaque = fill.isValid() && fill.alpha() == 255;
    setProperty("fluentSurfaceColor", opaque ? QVariant(fill) : QVariant());
    setProperty(painting::kIsolatedSurfaceFill, opaque ? QVariant() : QVariant(fill));
}

bool DrawerView::event(QEvent* event)
{
    if (event->type() == QEvent::DynamicPropertyChange
        && static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == "fluentSkipSurfacePaint") {
        updatePublishedSurface();
        update();
    }
    return QWidget::event(event);
}

void DrawerView::onThemeUpdated()
{
    updatePublishedSurface();
    update();
    ::fluent::overlay::refreshFluentDescendants(this);
    if (auto* scrimElement = dynamic_cast<FluentElement*>(m_overlayCoordinator->scrim()))
        scrimElement->onThemeUpdated();
}

void DrawerView::setIsOpen(bool open)
{
    if (open)
        this->open();
    else
        this->close();
}

void DrawerView::setEdge(DrawerEdge edge)
{
    if (m_edge == edge)
        return;

    m_edge = edge;
    updateOverlayGeometry();
    updateClipMask();
    updateGeometry();
    emit edgeChanged(m_edge);
}

void DrawerView::setPosition(qreal position)
{
    const qreal normalized = normalizedPosition(position);
    if (fuzzyEqual(m_position, normalized))
        return;

    m_position = normalized;
    updateOverlayGeometry();
    update();
    emit positionChanged(m_position);
}

void DrawerView::setDrawerLength(int length)
{
    const int normalized = std::max(kMinimumDrawerLength, length);
    if (m_drawerLength == normalized)
        return;

    m_drawerLength = normalized;
    updateOverlayGeometry();
    updateGeometry();
    emit drawerLengthChanged(m_drawerLength);
}

void DrawerView::setAvailableMargins(const QMargins& margins)
{
    const QMargins normalized(qMax(0, margins.left()), qMax(0, margins.top()), qMax(0, margins.right()),
        qMax(0, margins.bottom()));
    if (m_availableMargins == normalized)
        return;

    m_availableMargins = normalized;
    updateOverlayGeometry();
    updateClipMask();
    updateGeometry();
    emit availableMarginsChanged(m_availableMargins);
}

bool DrawerView::isModal() const
{
    return m_overlayCoordinator->isModal();
}

void DrawerView::setModal(bool modal)
{
    const double previousBlur = backdropBlurRadius();
    if (!m_overlayCoordinator->setModal(modal))
        return;
    const double currentBlur = backdropBlurRadius();
    const auto blurRevision = m_overlayCoordinator->backdropBlurRevision();
    QPointer<DrawerView> guard(this);
    updateScrimState();
    if (!guard)
        return;
    emit modalChanged(isModal());
    // A reentrant handler may replace the automatic value and notify it itself.
    // zh_CN: 重入处理可能覆盖自动值并自行发送通知，避免再发送过期通知。
    if (guard && previousBlur != currentBlur && blurRevision == m_overlayCoordinator->backdropBlurRevision())
        emit backdropBlurRadiusChanged(currentBlur);
    if (guard)
        detail::notifyDrawerViewAccessibilityModalChanged(guard.data());
}

bool DrawerView::isDim() const
{
    return m_overlayCoordinator->isDim();
}

void DrawerView::setDim(bool dim)
{
    if (!m_overlayCoordinator->setDim(dim))
        return;
    updateScrimState();
    QPointer<DrawerView> guard(this);
    emit dimChanged(isDim());
}

double DrawerView::dimOpacity() const
{
    return m_overlayCoordinator->dimOpacity();
}

void DrawerView::setDimOpacity(double opacity)
{
    if (!m_overlayCoordinator->setDimOpacity(opacity))
        return;
    updateScrimState();
    emit dimOpacityChanged(dimOpacity());
}

double DrawerView::backdropBlurRadius() const
{
    return m_overlayCoordinator->backdropBlurRadius();
}

void DrawerView::setBackdropBlurRadius(double radius)
{
    if (!m_overlayCoordinator->setBackdropBlurRadius(radius))
        return;
    updateScrimState();
    emit backdropBlurRadiusChanged(backdropBlurRadius());
}

void DrawerView::refreshBackdrop()
{
    m_overlayCoordinator->refreshBackdrop();
}

void DrawerView::setClosePolicy(ClosePolicy policy)
{
    if (m_closePolicy == policy)
        return;

    m_closePolicy = policy;
    m_overlayCoordinator->setClosePolicy(m_closePolicy.testFlag(CloseOnPressOutside),
        m_closePolicy.testFlag(CloseOnEscape));
    detail::notifyDrawerViewAccessibilityActionsChanged(this);
    emit closePolicyChanged(m_closePolicy);
}

void DrawerView::setInteractive(bool interactive)
{
    if (m_interactive == interactive)
        return;

    m_interactive = interactive;
    if (!m_interactive)
        cancelDrag();
    emit interactiveChanged(m_interactive);
}

void DrawerView::setDragMargin(int margin)
{
    const int normalized = std::max(0, margin);
    if (m_dragMargin == normalized)
        return;

    m_dragMargin = normalized;
    emit dragMarginChanged(m_dragMargin);
}

void DrawerView::setOuterCornerRadius(int radius)
{
    const int normalized = std::max(0, radius);
    if (m_outerCornerRadius == normalized)
        return;

    m_outerCornerRadius = normalized;
    updateClipMask();
    updateContentGeometry();
    update();
    emit outerCornerRadiusChanged(m_outerCornerRadius);
}

void DrawerView::setAnimationEnabled(bool enabled)
{
    if (m_animationEnabled == enabled)
        return;

    m_animationEnabled = enabled;

    QPointer<DrawerView> guard(this);
    emit animationEnabledChanged(m_animationEnabled);
    if (!guard || m_animationEnabled || !m_positionAnimation
        || m_positionAnimation->state() != QAbstractAnimation::Running) {
        return;
    }

    const TransitionTarget target = m_transitionTarget;
    m_positionAnimation->stop();
    if (target == TransitionTarget::Open)
        finalizeOpened();
    else if (target == TransitionTarget::Closed)
        finalizeClosed();
    if (guard && m_transitionTarget == target)
        m_transitionTarget = TransitionTarget::None;
}

void DrawerView::setSnapRatios(const QList<qreal>& ratios)
{
    QList<qreal> normalized;
    for (qreal ratio : ratios) {
        if (std::isfinite(ratio) && ratio > 0.0)
            normalized.append(std::min<qreal>(1.0, ratio));
    }
    std::sort(normalized.begin(), normalized.end());
    QList<qreal> deduped;
    for (qreal ratio : normalized) {
        if (deduped.isEmpty() || std::abs(ratio - deduped.last()) >= 0.01)
            deduped.append(ratio);
    }
    if (!deduped.isEmpty()) {
        if (deduped.last() >= 0.99)
            deduped.last() = 1.0;
        else
            deduped.append(1.0);
    }

    bool equal = deduped.size() == m_snapRatios.size();
    for (int i = 0; equal && i < deduped.size(); ++i)
        equal = fuzzyEqual(deduped.at(i), m_snapRatios.at(i));
    if (equal)
        return;

    m_snapRatios = deduped;
    QPointer<DrawerView> guard(this);
    emit snapRatiosChanged(m_snapRatios);
    if (guard && m_isOpen && !m_isClosing)
        setActiveDetentInternal(closestDetentForPosition(m_position));
}

void DrawerView::setActiveDetent(int detent)
{
    if (detent < 0) {
        close();
        return;
    }
    openToDetent(detent);
}

void DrawerView::openToDetent(int detentIndex)
{
    const QList<qreal> detents = effectiveDetents();
    if (detents.isEmpty())
        return;
    const int clampedIndex = std::clamp(detentIndex, 0, static_cast<int>(detents.size()) - 1);
    openToRatio(detents.at(clampedIndex));
}

QList<qreal> DrawerView::effectiveDetents() const
{
    return m_snapRatios.isEmpty() ? QList<qreal>{1.0} : m_snapRatios;
}

int DrawerView::closestDetentForPosition(qreal position, int directionHint) const
{
    const QList<qreal> detents = effectiveDetents();
    if (detents.isEmpty())
        return 0;
    if (directionHint != 0) {
        if (directionHint > 0) {
            for (int i = 0; i < detents.size(); ++i) {
                if (detents.at(i) > position + 0.02)
                    return i;
            }
            return detents.size() - 1;
        }
        for (int i = detents.size() - 1; i >= 0; --i) {
            if (detents.at(i) < position - 0.02)
                return i;
        }
        return -1;
    }
    int bestIndex = 0;
    qreal bestDist = std::abs(detents.at(0) - position);
    for (int i = 1; i < detents.size(); ++i) {
        const qreal dist = std::abs(detents.at(i) - position);
        if (dist < bestDist) {
            bestDist = dist;
            bestIndex = i;
        }
    }
    return bestIndex;
}

void DrawerView::setActiveDetentInternal(int detent)
{
    if (m_activeDetent == detent)
        return;
    m_activeDetent = detent;
    emit activeDetentChanged(m_activeDetent);
}

void DrawerView::setContentWidget(QWidget* widget)
{
    setContentWidget(widget, WidgetOwnership::Borrowed);
}

bool DrawerView::setContentWidget(QWidget* widget, WidgetOwnership ownership)
{
    if (widget == this || (widget && widget->isAncestorOf(this)))
        return false;

    if (m_contentWidget == widget) {
        if (!widget || m_contentOwnership == ownership)
            return true;
        m_contentOwnership = ownership;
        emit contentOwnershipChanged(m_contentOwnership);
        return true;
    }

    QWidget* originalParent = widget ? widget->parentWidget() : nullptr;
    const WidgetOwnership previousOwnership = m_contentOwnership;
    releaseContentWidget(true, true);

    observeContentWidget(widget, originalParent, ownership);
    if (widget) {
        widget->setParent(this);
        widget->setAutoFillBackground(false);
        widget->setAttribute(Qt::WA_NoSystemBackground, true);
        widget->setAttribute(Qt::WA_TranslucentBackground, true);
        widget->clearMask();
        widget->setGeometry(m_contentGeometry);
        widget->setVisible(isVisible());
    }

    updateContentGeometry();
    detail::notifyDrawerViewAccessibilityContentChanged(this);
    emit contentWidgetChanged(widget);
    if (previousOwnership != m_contentOwnership)
        emit contentOwnershipChanged(m_contentOwnership);
    return true;
}

QWidget* DrawerView::takeContentWidget()
{
    const WidgetOwnership previousOwnership = m_contentOwnership;
    QWidget* content = releaseContentWidget(false, false);
    if (content) {
        updateContentGeometry();
        detail::notifyDrawerViewAccessibilityContentChanged(this);
        emit contentWidgetChanged(nullptr);
        if (previousOwnership != m_contentOwnership)
            emit contentOwnershipChanged(m_contentOwnership);
    }
    return content;
}

QWidget* DrawerView::releaseContentWidget(bool deleteOwned, bool restoreParent)
{
    QWidget* content = m_contentWidget.data();
    if (!content) {
        QObject::disconnect(m_contentDestroyedConnection);
        m_contentDestroyedConnection = {};
        m_originalContentParent = nullptr;
        m_contentOwnership = WidgetOwnership::Borrowed;
        return nullptr;
    }

    QObject::disconnect(m_contentDestroyedConnection);
    m_contentDestroyedConnection = {};
    const WidgetOwnership ownership = m_contentOwnership;
    QWidget* originalParent = m_originalContentParent.data();
    m_contentWidget = nullptr;
    m_originalContentParent = nullptr;
    m_contentOwnership = WidgetOwnership::Borrowed;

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

void DrawerView::observeContentWidget(QWidget* widget, QWidget* originalParent, WidgetOwnership ownership)
{
    m_contentWidget = widget;
    m_originalContentParent = originalParent;
    m_contentOwnership = widget ? ownership : WidgetOwnership::Borrowed;
    if (!widget)
        return;

    m_contentDestroyedConnection = connect(widget, &QObject::destroyed, this, [this]() {
        const WidgetOwnership previousOwnership = m_contentOwnership;
        m_contentWidget = nullptr;
        m_originalContentParent = nullptr;
        m_contentOwnership = WidgetOwnership::Borrowed;
        m_contentDestroyedConnection = {};
        updateContentGeometry();
        detail::notifyDrawerViewAccessibilityContentChanged(this);
        emit contentWidgetChanged(nullptr);
        if (previousOwnership != m_contentOwnership)
            emit contentOwnershipChanged(m_contentOwnership);
    });
}

QSize DrawerView::sizeHint() const
{
    const QSize contentHint = m_contentWidget ? m_contentWidget->sizeHint() : QSize();
    if (m_edge == DrawerEdge::Top || m_edge == DrawerEdge::Bottom)
        return QSize(std::max(kDefaultCrossAxis, contentHint.width()), std::max(m_drawerLength, contentHint.height()));
    return QSize(std::max(m_drawerLength, contentHint.width()), std::max(kDefaultCrossAxis, contentHint.height()));
}

QSize DrawerView::minimumSizeHint() const
{
    const QSize contentMinimum = m_contentWidget ? m_contentWidget->minimumSizeHint() : QSize();
    if (m_edge == DrawerEdge::Top || m_edge == DrawerEdge::Bottom)
        return QSize(std::max(120, contentMinimum.width()), std::max(48, std::min(m_drawerLength, 120)));
    return QSize(std::max(48, std::min(m_drawerLength, 120)), std::max(120, contentMinimum.height()));
}

void DrawerView::open()
{
    openToRatio(1.0);
}

void DrawerView::openToRatio(qreal ratio)
{
    if (!std::isfinite(ratio) || ratio <= 0.0) {
        close();
        return;
    }
    const qreal targetPos = std::clamp(normalizedPosition(ratio), 0.001, 1.0);
    if (m_openInProgress)
        return;
    if (m_isOpen && !m_isClosing && fuzzyEqual(m_position, targetPos)
        && m_activeDetent == closestDetentForPosition(targetPos))
        return;

    m_openInProgress = true;
    m_targetPosition = targetPos;
    QPointer<DrawerView> guard(this);
    stopAnimation();
    m_isClosing = false;
    beginVisibleTransition();
    if (!guard)
        return;

    if (!m_animationEnabled) {
        setPosition(m_targetPosition);
        if (!guard)
            return;
        finalizeOpened();
        if (guard)
            m_openInProgress = false;
        return;
    }

    startPositionAnimation(m_targetPosition, TransitionTarget::Open);
    if (guard)
        m_openInProgress = false;
}

void DrawerView::close()
{
    if (!isVisible() && !m_isOpen)
        return;
    if (m_isClosing)
        return;

    stopAnimation();
    m_isClosing = true;
    cancelDrag();
    QPointer<DrawerView> guard(this);
    emit aboutToHide();
    if (!guard)
        return;
    if (!m_isClosing)
        return;

    if (!m_animationEnabled) {
        setPosition(0.0);
        if (!guard)
            return;
        finalizeClosed();
        return;
    }

    startPositionAnimation(0.0, TransitionTarget::Closed);
}

bool DrawerView::eventFilter(QObject* watched, QEvent* event)
{
    if (!eventBelongsToDrawerTopLevel(watched))
        return false;

    // Open drawers are reparented to the top-level window while m_originalParent stays the logical host;
    // deactivate when that host hides (e.g. cached Gallery tabs) so edge drags don't leak across pages.
    if (eventHidesInteractionHost(watched, event) || !isInteractionHostVisible()) {
        deactivateForHiddenHost();
        return false;
    }

    if (m_overlayCoordinator->hasInputOverlayAbove())
        return false;

    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() != Qt::LeftButton)
            return false;
        if (m_drag.active)
            return false;

        const QPoint globalPos = fluentMouseGlobalPos(mouseEvent);

        if (!isEnabled() || !m_interactive || m_positionAnimation->state() == QAbstractAnimation::Running)
            return false;

        if (isVisible() && isPointInsidePanel(globalPos)) {
            if (!shouldDeferDragToInnerScrollArea(watched))
                beginDrag(globalPos, false);
            return false;
        }

        if (!isVisible() && isPointInEdgeDragArea(globalPos)) {
            beginDrag(globalPos, true);
            return false;
        }
        return false;
    }
    case QEvent::MouseMove:
        if (m_drag.active)
            updateDrag(fluentMouseGlobalPos(static_cast<QMouseEvent*>(event)));
        return false;
    case QEvent::MouseButtonRelease:
        if (m_drag.active)
            endDrag();
        return false;
    case QEvent::Wheel:
        return handleInnerScrollWheel(watched, static_cast<QWheelEvent*>(event));
    default:
        return false;
    }
}

void DrawerView::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRect panelRect = rect();
    if (panelRect.isEmpty())
        return;

    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(panelRect, Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (property("fluentSkipSurfacePaint").toBool())
        return;

    const auto& colors = themeColorsRef();
    const QPainterPath fillPath = outerRoundedPanelPath(QRectF(panelRect));
    const QRectF strokeRect = QRectF(panelRect).adjusted(0.5, 0.5, -0.5, -0.5);
    const QPainterPath strokePath = outerRoundedPanelPath(strokeRect);

    painter.fillPath(fillPath, colors.bgLayer);
    painter.setPen(colors.strokeDefault);
    painter.drawPath(strokePath);
}

void DrawerView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateContentGeometry();
    updateClipMask();
}

void DrawerView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && isEnabled() && m_interactive
        && m_positionAnimation->state() != QAbstractAnimation::Running) {
        beginDrag(fluentMouseGlobalPos(event), false);
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void DrawerView::mouseMoveEvent(QMouseEvent* event)
{
    if (m_drag.active) {
        updateDrag(fluentMouseGlobalPos(event));
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void DrawerView::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_drag.active) {
        endDrag();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

QWidget* DrawerView::resolveTopLevelWidget() const
{
    if (QWidget* top = ::fluent::overlay::resolveOwningTopLevel(m_originalParent, parentWidget())) {
        return top;
    }
    return m_overlayCoordinator->topLevelWidget();
}

QWidget* DrawerView::eventTopLevel(QObject* watched) const
{
    return ::fluent::overlay::eventTopLevel(watched);
}

bool DrawerView::eventBelongsToDrawerTopLevel(QObject* watched) const
{
    QWidget* top = resolveTopLevelWidget();
    if (!top)
        return false;
    return eventTopLevel(watched) == top;
}

bool DrawerView::isInteractionHostVisible() const
{
    QWidget* top = resolveTopLevelWidget();
    QWidget* host = m_originalParent.data();
    if (!top || !host)
        return false;
    if (host == top)
        return top->isVisible();
    return host->isVisibleTo(top);
}

bool DrawerView::eventHidesInteractionHost(QObject* watched, QEvent* event) const
{
    if (!event || event->type() != QEvent::Hide || !m_originalParent)
        return false;
    auto* hiddenWidget = qobject_cast<QWidget*>(watched);
    return hiddenWidget && (hiddenWidget == m_originalParent || hiddenWidget->isAncestorOf(m_originalParent));
}

void DrawerView::deactivateForHiddenHost()
{
    if (m_hostDeactivationInProgress || (!isVisible() && !m_isOpen && !m_drag.active))
        return;

    // finalizeClosed() hides this widget and triggers another Hide event; guard against recursive teardown.
    m_hostDeactivationInProgress = true;
    stopAnimation();
    cancelDrag();
    m_isClosing = false;
    finalizeClosed();
    m_hostDeactivationInProgress = false;
}

void DrawerView::ensureApplicationEventFilter()
{
    if (m_applicationFilterInstalled || !qApp)
        return;
    qApp->installEventFilter(this);
    m_applicationFilterInstalled = true;
}

void DrawerView::removeApplicationEventFilter()
{
    if (!m_applicationFilterInstalled || !qApp)
        return;
    qApp->removeEventFilter(this);
    m_applicationFilterInstalled = false;
}

void DrawerView::ensureAttachedToTopLevel()
{
    QWidget* top = resolveTopLevelWidget();
    if (!top)
        return;

    if (::fluent::overlay::syncInheritedThemeOverride(this, m_originalParent))
        onThemeUpdated();
    m_overlayCoordinator->attachTo(top);
}

void DrawerView::beginVisibleTransition()
{
    ensureAttachedToTopLevel();
    updateOverlayGeometry();

    QPointer<DrawerView> guard(this);
    if (!isVisible()) {
        m_focusRestoreTarget = nullptr;
        if (qApp) {
            QWidget* focused = QApplication::focusWidget();
            if (focused && focused != this && !isAncestorOf(focused))
                m_focusRestoreTarget = focused;
        }
        emit aboutToShow();
        if (!guard)
            return;
    }

    show();
    m_overlayCoordinator->setInputActive(true);
    updateScrimState();
    raiseOverlayStack();
    if (m_contentWidget)
        m_contentWidget->show();
    setFocus(Qt::PopupFocusReason);
}

void DrawerView::finalizeOpened()
{
    QPointer<DrawerView> guard(this);
    m_isClosing = false;
    setPosition(m_targetPosition);
    if (!guard)
        return;
    raiseOverlayStack();
    if (!m_isOpen) {
        m_isOpen = true;
        detail::notifyDrawerViewAccessibilityOpenChanged(this);
        emit isOpenChanged(true);
        if (!guard || !m_isOpen || m_isClosing)
            return;
    }
    setActiveDetentInternal(closestDetentForPosition(m_targetPosition));
    if (!guard)
        return;
    emit opened();
}

void DrawerView::finalizeClosed()
{
    QPointer<DrawerView> guard(this);
    m_isClosing = false;
    setPosition(0.0);
    if (!guard)
        return;
    QWidget* focused = qApp ? QApplication::focusWidget() : nullptr;
    const bool shouldRestoreFocus = !focused || focused == this || isAncestorOf(focused);
    QPointer<QWidget> focusRestoreTarget = m_focusRestoreTarget;
    m_focusRestoreTarget = nullptr;
    hide();
    destroyScrim();
    if (m_contentWidget)
        m_contentWidget->hide();
    m_targetPosition = 1.0;
    setActiveDetentInternal(-1);
    if (!guard)
        return;
    if (m_isOpen) {
        m_isOpen = false;
        detail::notifyDrawerViewAccessibilityOpenChanged(this);
        emit isOpenChanged(false);
        if (!guard || m_isOpen || isVisible())
            return;
    }
    if (shouldRestoreFocus && focusRestoreTarget && focusRestoreTarget->isVisible() && focusRestoreTarget->isEnabled()
        && focusRestoreTarget->focusPolicy() != Qt::NoFocus) {
        focusRestoreTarget->setFocus(Qt::PopupFocusReason);
    }
    emit closed();
}

void DrawerView::startPositionAnimation(qreal endPosition, TransitionTarget target)
{
    const auto animation = themeAnimation();
    m_transitionTarget = target;
    m_positionAnimation->setDuration(animation.normal);
    m_positionAnimation->setEasingCurve(target == TransitionTarget::Open ? animation.decelerate : animation.standard);
    m_positionAnimation->setStartValue(m_position);
    m_positionAnimation->setEndValue(endPosition);
    ::fluent::detail::startMotionTransition(m_positionAnimation, animation.normal, m_animationEnabled);
}

void DrawerView::stopAnimation()
{
    if (m_positionAnimation)
        m_positionAnimation->stop();
    m_transitionTarget = TransitionTarget::None;
}

QRect DrawerView::availableRect() const
{
    QWidget* top = resolveTopLevelWidget();
    const QRect topRect = top ? ::fluent::overlay::overlaySurfaceRect(top) : QRect(QPoint(0, 0), sizeHint());
    if (topRect.isEmpty())
        return topRect;

    const int left = qBound(0, m_availableMargins.left(), topRect.width() - 1);
    const int topInset = qBound(0, m_availableMargins.top(), topRect.height() - 1);
    const int right = qBound(0, m_availableMargins.right(), topRect.width() - left - 1);
    const int bottom = qBound(0, m_availableMargins.bottom(), topRect.height() - topInset - 1);
    return topRect.adjusted(left, topInset, -right, -bottom);
}

int DrawerView::availableAxisLength() const
{
    const QRect area = availableRect();
    return (m_edge == DrawerEdge::Left || m_edge == DrawerEdge::Right) ? area.height() : area.width();
}

int DrawerView::effectiveDrawerLength() const
{
    const QRect area = availableRect();
    const int axisLength = (m_edge == DrawerEdge::Left || m_edge == DrawerEdge::Right) ? area.width() : area.height();
    return qBound(kMinimumDrawerLength, m_drawerLength, std::max(kMinimumDrawerLength, axisLength));
}

QRect DrawerView::openPanelRect() const
{
    const QRect area = availableRect();
    const int length = effectiveDrawerLength();

    switch (m_edge) {
    case DrawerEdge::Left:
        return QRect(area.left(), area.top(), length, area.height());
    case DrawerEdge::Right:
        return QRect(area.left() + area.width() - length, area.top(), length, area.height());
    case DrawerEdge::Top:
        return QRect(area.left(), area.top(), area.width(), length);
    case DrawerEdge::Bottom:
        return QRect(area.left(), area.top() + area.height() - length, area.width(), length);
    }
    return QRect();
}

QRect DrawerView::panelRectForPosition(qreal position) const
{
    const QRect openRect = openPanelRect();
    const int length =
        (m_edge == DrawerEdge::Left || m_edge == DrawerEdge::Right) ? openRect.width() : openRect.height();
    const int visibleLength = qRound(length * normalizedPosition(position));

    switch (m_edge) {
    case DrawerEdge::Left:
        return openRect.translated(visibleLength - length, 0);
    case DrawerEdge::Right:
        return openRect.translated(length - visibleLength, 0);
    case DrawerEdge::Top:
        return openRect.translated(0, visibleLength - length);
    case DrawerEdge::Bottom:
        return openRect.translated(0, length - visibleLength);
    }
    return openRect;
}

QPainterPath DrawerView::outerRoundedPanelPath(const QRectF& rect) const
{
    const qreal radius = qMin<qreal>(m_outerCornerRadius, qMin(rect.width(), rect.height()) / 2.0);
    const bool roundTopLeft = m_edge == DrawerEdge::Right || m_edge == DrawerEdge::Bottom;
    const bool roundTopRight = m_edge == DrawerEdge::Left || m_edge == DrawerEdge::Bottom;
    const bool roundBottomRight = m_edge == DrawerEdge::Left || m_edge == DrawerEdge::Top;
    const bool roundBottomLeft = m_edge == DrawerEdge::Right || m_edge == DrawerEdge::Top;
    return ::fluent::overlay::roundedCornerRectPath(rect, radius, roundTopLeft, roundTopRight, roundBottomRight,
        roundBottomLeft);
}

void DrawerView::updateClipMask()
{
    if (rect().isEmpty() || m_outerCornerRadius <= 0) {
        clearMask();
        return;
    }
    // QGraphicsOpacityEffect handles transparency via offscreen rendering;
    // no widget mask is required.
    clearMask();
}

void DrawerView::updateOverlayGeometry()
{
    const QRect nextPanelGeometry = panelRectForPosition(m_position);
    const bool panelGeometryChanged = m_panelGeometry != nextPanelGeometry;
    if (panelGeometryChanged) {
        m_panelGeometry = nextPanelGeometry;
        if (parentWidget() && geometry() != m_panelGeometry)
            setGeometry(m_panelGeometry);
    }
    if (!panelGeometryChanged && !m_overlayCoordinator->scrim())
        return;
    updateScrimGeometry();
    updateScrimOpacity();
    updateContentGeometry();
}

void DrawerView::updateContentGeometry()
{
    QRect nextGeometry = rect();
    if (m_contentGeometry == nextGeometry && (!m_contentWidget || m_contentWidget->geometry() == nextGeometry))
        return;

    m_contentGeometry = nextGeometry;
    if (m_contentWidget && m_contentWidget->geometry() != m_contentGeometry)
        m_contentWidget->setGeometry(m_contentGeometry);
}

void DrawerView::updateScrimGeometry()
{
    QWidget* top = resolveTopLevelWidget();
    m_scrimGeometry = top ? ::fluent::overlay::overlaySurfaceRect(top) : QRect();
    if (m_overlayCoordinator->scrim())
        m_overlayCoordinator->scrim()->setGeometry(m_scrimGeometry);
}

void DrawerView::updateScrimOpacity()
{
    if (auto* scrim = m_overlayCoordinator->scrim())
        scrim->setOpacityProgress(m_position);
}

void DrawerView::updateScrimState()
{
    if (!isVisible() && !m_isOpen && !m_drag.active)
        return;

    QWidget* top = resolveTopLevelWidget();
    if (!top)
        return;

    if (!m_overlayCoordinator->needsScrim()) {
        destroyScrim();
        return;
    }

    m_overlayCoordinator->attachTo(top);
    auto* scrim = m_overlayCoordinator->updateScrim(QStringLiteral("DrawerViewScrim"));
    if (!scrim)
        return;
    updateScrimOpacity();
    scrim->show();
    raiseOverlayStack();
}

void DrawerView::destroyScrim()
{
    m_overlayCoordinator->releaseScrim();
}

void DrawerView::raiseOverlayStack()
{
    m_overlayCoordinator->raiseStack();
}

bool DrawerView::isPointInsidePanel(const QPoint& globalPos) const
{
    if (!parentWidget())
        return false;
    const QPoint localPos = mapFromGlobal(globalPos);
    if (!rect().contains(localPos))
        return false;
    if (m_outerCornerRadius <= 0)
        return true;
    return outerRoundedPanelPath(QRectF(rect())).contains(QPointF(localPos));
}

bool DrawerView::isPointInEdgeDragArea(const QPoint& globalPos) const
{
    if (m_dragMargin <= 0)
        return false;

    QWidget* top = resolveTopLevelWidget();
    if (!top)
        return false;

    const QPoint local = top->mapFromGlobal(globalPos);
    const QRect area = availableRect();
    if (!area.contains(local))
        return false;

    // Start drawer edge-drag inside the frameless window's native resize border so one press can't trigger both.
    const int resizeBorder = qMin(m_dragMargin, ::fluent::overlay::windowResizeBorderWidth(top));

    switch (m_edge) {
    case DrawerEdge::Left:
        return local.x() >= area.left() + resizeBorder && local.x() < area.left() + m_dragMargin;
    case DrawerEdge::Right:
        return local.x() <= area.right() - resizeBorder && local.x() > area.right() - m_dragMargin;
    case DrawerEdge::Top:
        return local.y() >= area.top() + resizeBorder && local.y() < area.top() + m_dragMargin;
    case DrawerEdge::Bottom:
        return local.y() <= area.bottom() - resizeBorder && local.y() > area.bottom() - m_dragMargin;
    }
    return false;
}

int DrawerView::dragAxisValue(const QPoint& globalPos) const
{
    QWidget* top = resolveTopLevelWidget();
    const QPoint local = top ? top->mapFromGlobal(globalPos) : globalPos;
    return (m_edge == DrawerEdge::Left || m_edge == DrawerEdge::Right) ? local.x() : local.y();
}

qreal DrawerView::positionForDragDelta(int delta) const
{
    const int length = effectiveDrawerLength();
    if (length <= 0)
        return m_drag.startPosition;

    qreal signedDelta = delta;
    if (m_edge == DrawerEdge::Right || m_edge == DrawerEdge::Bottom)
        signedDelta = -signedDelta;
    return normalizedPosition(m_drag.startPosition + signedDelta / length);
}

void DrawerView::beginDrag(const QPoint& globalPos, bool fromClosed)
{
    if (!m_interactive || !isEnabled())
        return;

    stopAnimation();
    QPointer<DrawerView> guard(this);
    if (fromClosed) {
        beginVisibleTransition();
        if (!guard)
            return;
    }

    m_drag.active = true;
    m_drag.startedFromClosed = fromClosed;
    m_drag.startGlobalPos = globalPos;
    m_drag.startPosition = m_position;
}

void DrawerView::updateDrag(const QPoint& globalPos)
{
    if (!m_drag.active)
        return;

    const int delta = dragAxisValue(globalPos) - dragAxisValue(m_drag.startGlobalPos);
    setPosition(positionForDragDelta(delta));
}

bool DrawerView::shouldDeferDragToInnerScrollArea(QObject* watched) const
{
    if (m_snapRatios.isEmpty() || !m_contentWidget)
        return false;
    const bool horizontalDrawer = (m_edge == DrawerEdge::Left || m_edge == DrawerEdge::Right);
    for (QWidget* w = qobject_cast<QWidget*>(watched); w && w != this; w = w->parentWidget()) {
        if (auto* area = qobject_cast<QAbstractScrollArea*>(w)) {
            QScrollBar* bar = horizontalDrawer ? area->horizontalScrollBar() : area->verticalScrollBar();
            if (bar && bar->maximum() > bar->minimum())
                return m_position >= 0.99;
        }
    }
    return false;
}

bool DrawerView::handleInnerScrollWheel(QObject* watched, QWheelEvent* wheelEvent)
{
    if (!m_interactive || !isEnabled() || !isVisible() || m_snapRatios.isEmpty() || !wheelEvent)
        return false;
    if (m_positionAnimation->state() == QAbstractAnimation::Running)
        return false;
    auto* targetWidget = qobject_cast<QWidget*>(watched);
    if (!targetWidget || (targetWidget != this && !isAncestorOf(targetWidget)))
        return false;

    const bool horizontal = (m_edge == DrawerEdge::Left || m_edge == DrawerEdge::Right);
    const QPoint angle = wheelEvent->angleDelta();
    const QPoint pixel = wheelEvent->pixelDelta();
    const qreal rawDelta =
        !pixel.isNull() ? (horizontal ? pixel.x() : pixel.y()) : (horizontal ? angle.x() : angle.y());
    if (qFuzzyIsNull(rawDelta))
        return false;

    // Normalize wheel direction to drawer growth (+1 expands, -1 collapses).
    // For Bottom/Right drawers, scrolling down/right (negative Qt delta) pushes open to reveal more content.
    const bool reverseAxis = (m_edge == DrawerEdge::Bottom || m_edge == DrawerEdge::Right);
    const int growthDirection = (rawDelta * (reverseAxis ? -1.0 : 1.0)) > 0.0 ? 1 : -1;

    QAbstractScrollArea* innerScroll = nullptr;
    QScrollBar* innerBar = nullptr;
    for (QWidget* w = targetWidget; w && w != this; w = w->parentWidget()) {
        if (auto* area = qobject_cast<QAbstractScrollArea*>(w)) {
            QScrollBar* bar = horizontal ? area->horizontalScrollBar() : area->verticalScrollBar();
            if (bar && bar->maximum() > bar->minimum()) {
                innerScroll = area;
                innerBar = bar;
                break;
            }
        }
    }

    const QList<qreal> detents = effectiveDetents();
    const int currentDetent = closestDetentForPosition(m_position);
    const bool atMaxDetent = currentDetent >= detents.size() - 1 && fuzzyEqual(m_position, detents.last());

    if (growthDirection > 0) {
        if (!atMaxDetent) {
            openToDetent(std::min(currentDetent + 1, static_cast<int>(detents.size()) - 1));
            wheelEvent->accept();
            return true;
        }
        return false; // Fully open: let inner ScrollView scroll normally.
    }

    // Collapsing toward edge: only collapse when no inner scroll area can scroll back first.
    if (innerScroll && innerBar && innerBar->value() > innerBar->minimum())
        return false;

    if (currentDetent > 0)
        openToDetent(currentDetent - 1);
    else
        close();
    wheelEvent->accept();
    return true;
}

void DrawerView::endDrag()
{
    if (!m_drag.active)
        return;

    const qreal deltaPosition = m_position - m_drag.startPosition;
    const qreal currentPos = m_position;
    m_drag = DragState();

    if (m_snapRatios.isEmpty()) {
        if (currentPos >= 0.5)
            open();
        else
            close();
        return;
    }

    const QList<qreal> detents = effectiveDetents();
    QList<qreal> stops{0.0};
    stops.append(detents);
    int bestStop = 0;
    qreal bestDist = std::abs(stops.at(0) - currentPos);
    for (int i = 1; i < stops.size(); ++i) {
        const qreal dist = std::abs(stops.at(i) - currentPos);
        if (dist < bestDist) {
            bestDist = dist;
            bestStop = i;
        }
    }
    if (std::abs(deltaPosition) > 0.08) {
        if (deltaPosition > 0.0 && bestStop + 1 < stops.size() && currentPos > stops.at(bestStop))
            ++bestStop;
        else if (deltaPosition < 0.0 && bestStop - 1 >= 0 && currentPos < stops.at(bestStop))
            --bestStop;
    }

    if (bestStop == 0)
        close();
    else
        openToDetent(bestStop - 1);
}

void DrawerView::cancelDrag()
{
    m_drag = DragState();
}

bool DrawerView::shouldCloseOnOutsidePress() const
{
    return isEnabled() && !isEffectivelyNoAutoClose() && (m_closePolicy & CloseOnPressOutside);
}

bool DrawerView::shouldCloseOnEscape() const
{
    return !isEffectivelyNoAutoClose() && (m_closePolicy & CloseOnEscape);
}

bool DrawerView::isEffectivelyNoAutoClose() const
{
    return m_closePolicy == ClosePolicy(NoAutoClose);
}

qreal DrawerView::normalizedPosition(qreal position)
{
    if (std::isnan(position))
        return 0.0;
    return qBound<qreal>(0.0, position, 1.0);
}

bool DrawerView::fuzzyEqual(qreal left, qreal right)
{
    return std::abs(left - right) <= kPositionEpsilon;
}

} // namespace fluent::collections
