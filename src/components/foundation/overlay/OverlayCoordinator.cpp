#include "components/foundation/overlay/OverlayCoordinator.h"

#include <QEvent>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDynamicPropertyChangeEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>
#include <QWheelEvent>
#include <cmath>
#include "compatibility/InputEventCompat.h"
#include "compatibility/private/PopupWindowCompat_p.h"

#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/overlay/OverlayWindow.h"
#include "design/OverlayTokens_p.h"

namespace fluent::overlay {
namespace {
constexpr const char* inputActiveProperty = "_fluent_overlay_input_active";
enum InputLayer { Inactive, Modeless, Modal };

// A popup opened inside a modal surface is reparented to the same host.
// Sibling order, not QObject ancestry or filter installation order, determines
// which surfaces can still receive input.
QWidget* firstInputLayer(QWidget* host, QWidget* receiver, bool modalOnly)
{
    if (!host)
        return nullptr;
    const auto& children = host->children();
    for (auto it = children.crbegin(); it != children.crend(); ++it) {
        auto* layer = qobject_cast<QWidget*>(*it);
        if (!layer || !layer->isVisible())
            continue;
        const int state = layer->property(inputActiveProperty).toInt();
        if (state == Inactive)
            continue;
        if (receiver && (layer == receiver || layer->isAncestorOf(receiver)))
            return nullptr;
        if (!modalOnly || state == Modal)
            return layer;
    }
    return nullptr;
}

// Swallow the matching release even when dismissal deletes the overlay synchronously;
// a new press or window deactivation ends an orphaned gesture.
class DismissedPressGuard final : public QObject {
public:
    DismissedPressGuard(QWidget* top, Qt::MouseButton button) : QObject(top), m_top(top), m_button(button)
    {
        qApp->installEventFilter(this);
        QTimer::singleShot(2000, this, &QObject::deleteLater);
    }
    ~DismissedPressGuard() override
    {
        if (qApp)
            qApp->removeEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (!::compatibility::detail::eventReceiverBelongsToWindow(watched, m_top))
            return false;
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick
            || event->type() == QEvent::WindowDeactivate) {
            qApp->removeEventFilter(this);
            deleteLater();
        } else if (event->type() == QEvent::MouseButtonRelease
            && static_cast<QMouseEvent*>(event)->button() == m_button) {
            qApp->removeEventFilter(this);
            deleteLater();
            event->accept();
            return true;
        }
        return false;
    }

private:
    QPointer<QWidget> m_top;
    Qt::MouseButton m_button;
};
} // namespace

// Intercept input before QWidget dispatch; sync host geometry after component filters adapt size.
class OverlayInputFilter final : public QObject {
public:
    explicit OverlayInputFilter(OverlayCoordinator* owner) : QObject(owner), m_owner(owner) {}

    void queueFocusContainment()
    {
        // Defer focus update until the calling property setter returns.
        QTimer::singleShot(0, this, [this] {
            auto* focus = QApplication::focusWidget();
            if (m_owner && m_owner->m_inputActive && m_owner->m_modal && m_owner->m_overlay
                && ::compatibility::detail::eventReceiverBelongsToWindow(focus, m_owner->m_topLevel)
                && OverlayCoordinator::blockingModal(m_owner->m_topLevel, focus) == m_owner->m_overlay)
                m_owner->focusInside(false);
        });
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (!event || !m_owner || !m_owner->m_inputActive)
            return false;
        if (watched == m_owner->m_overlay && event->type() == QEvent::Hide) {
            m_owner->setInputActive(false);
            return false;
        }
        return m_owner->filterInput(watched, event);
    }

private:
    QPointer<OverlayCoordinator> m_owner;
};

OverlayCoordinator::OverlayCoordinator(QWidget* overlay, QObject* parent) : QObject(parent), m_overlay(overlay)
{
    markOverlaySurface(overlay);
    m_inputFilter = new OverlayInputFilter(this);
}

OverlayCoordinator::~OverlayCoordinator()
{
    if (qApp)
        qApp->removeEventFilter(m_inputFilter);
    if (m_topLevel)
        m_topLevel->removeEventFilter(this);
    releaseScrim(ScrimDeletion::Immediate);
}

void OverlayCoordinator::attachTo(QWidget* topLevel)
{
    if (!topLevel)
        return;

    if (m_topLevel != topLevel) {
        if (m_topLevel)
            m_topLevel->removeEventFilter(this);
        m_topLevel = topLevel;
        m_topLevel->installEventFilter(this);
    }

    attachToTopLevel(m_overlay.data(), topLevel);
    if (m_scrim)
        attachToTopLevel(m_scrim.data(), topLevel);
    syncScrimGeometry();
}

void OverlayCoordinator::detach()
{
    if (m_topLevel)
        m_topLevel->removeEventFilter(this);
    m_topLevel = nullptr;
}

OverlayScrim* OverlayCoordinator::ensureScrim(const QString& objectName)
{
    if (!m_topLevel)
        return nullptr;

    if (!m_scrim) {
        m_scrim = new OverlayScrim(m_topLevel.data(), objectName);
        connect(m_scrim, &OverlayScrim::pressed, this, &OverlayCoordinator::scrimPressed);
    } else {
        attachToTopLevel(m_scrim.data(), m_topLevel.data());
    }

    syncScrimGeometry();
    return m_scrim.data();
}

void OverlayCoordinator::releaseScrim(ScrimDeletion deletion)
{
    if (!m_scrim)
        return;

    OverlayScrim* scrimWidget = m_scrim.data();
    m_scrim = nullptr;
    scrimWidget->hide();
    if (deletion == ScrimDeletion::Immediate)
        delete scrimWidget;
    else
        scrimWidget->deleteLater();
}

void OverlayCoordinator::syncScrimGeometry()
{
    if (m_scrim && m_topLevel)
        m_scrim->setGeometry(overlaySurfaceRect(m_topLevel.data()));
}

void OverlayCoordinator::raiseStack()
{
    // Resize and backdrop refresh callbacks run in filter order. Keep a lower
    // surface below its open children, including when it acquires a new scrim.
    if (m_inputActive && m_overlay && hasInputOverlayAbove()) {
        if (m_scrim)
            m_scrim->stackUnder(m_overlay);
        return;
    }
    raiseOverlayStack(m_scrim.data(), m_overlay.data());
}

bool OverlayCoordinator::setModal(bool modal)
{
    if (m_modal == modal)
        return false;
    m_modal = modal;
    if (!m_blurRadiusExplicit) {
        m_blurRadius = modal ? overlay_tokens::modalBlurRadius : 0.0;
        ++m_blurRevision;
    }
    if (m_inputActive) {
        if (m_modal)
            m_inputFilter->queueFocusContainment();
        publishInputLayer();
    }
    return true;
}

bool OverlayCoordinator::setDim(bool dim)
{
    if (m_dim == dim)
        return false;
    m_dim = dim;
    return true;
}

bool OverlayCoordinator::setDimOpacity(double opacity)
{
    if (!std::isfinite(opacity))
        return false;
    const double value = opacity < 0.0 ? -1.0 : qBound(0.0, opacity, 1.0);
    if (m_dimOpacity == value)
        return false;
    m_dimOpacity = value;
    return true;
}

bool OverlayCoordinator::setBackdropBlurRadius(double radius)
{
    if (!std::isfinite(radius))
        return false;
    const double value = qBound(0.0, radius, 32.0);
    // Explicit 0 before enabling modality opts out of the default modal blur.
    m_blurRadiusExplicit = true;
    if (m_blurRadius == value)
        return false;
    m_blurRadius = value;
    ++m_blurRevision;
    return true;
}

bool OverlayCoordinator::needsScrim() const
{
    return m_modal || m_dim || m_blurRadius > 0.0;
}

OverlayScrim* OverlayCoordinator::updateScrim(const QString& objectName)
{
    auto* scrim = ensureScrim(objectName);
    if (!scrim)
        return nullptr;
    syncInheritedThemeOverride(scrim, m_overlay);
    scrim->setModalAndDim(m_modal, m_dim);
    scrim->setDimOpacity(m_dimOpacity);
    // Raise cached overlays above newer siblings before capturing the backdrop.
    raiseStack();
    scrim->setBackdrop(m_overlay, m_blurRadius);
    return scrim;
}

void OverlayCoordinator::refreshBackdrop()
{
    if (m_scrim)
        m_scrim->refreshBackdrop();
}

void OverlayCoordinator::setInputActive(bool active)
{
    if (active == m_inputActive || !qApp)
        return;
    if (active)
        raiseStack();
    m_inputActive = active;
    if (active) {
        qApp->installEventFilter(m_inputFilter);
        if (m_modal)
            m_inputFilter->queueFocusContainment();
    } else
        qApp->removeEventFilter(m_inputFilter);
    publishInputLayer();
}

void OverlayCoordinator::publishInputLayer()
{
    if (m_overlay)
        m_overlay->setProperty(inputActiveProperty, !m_inputActive ? Inactive : m_modal ? Modal : Modeless);
}

bool OverlayCoordinator::isInputLayerChange(const QEvent* event)
{
    return event->type() == QEvent::DynamicPropertyChange
        && static_cast<const QDynamicPropertyChangeEvent*>(event)->propertyName() == inputActiveProperty;
}

QWidget* OverlayCoordinator::blockingModal(QWidget* host, QWidget* receiver)
{
    return firstInputLayer(host, receiver, true);
}

bool OverlayCoordinator::hasInputOverlayAbove() const
{
    const auto* top = firstInputLayer(m_topLevel, nullptr, false);
    return top && top != m_overlay;
}

bool OverlayCoordinator::containsGlobalPoint(const QPoint& point) const
{
    return m_overlay
        && (m_contains ? m_contains(point) : visibleCardContains(m_overlay->rect(), m_overlay->mapFromGlobal(point)));
}

void OverlayCoordinator::focusInside(bool backwards)
{
    if (!m_overlay)
        return;
    QWidget* candidate = m_overlay;
    do {
        candidate = backwards ? candidate->previousInFocusChain() : candidate->nextInFocusChain();
        if (candidate != m_overlay && m_overlay->isAncestorOf(candidate) && candidate->isVisible()
            && candidate->isEnabled() && (candidate->focusPolicy() & Qt::TabFocus)) {
            candidate->setFocus(backwards ? Qt::BacktabFocusReason : Qt::TabFocusReason);
            return;
        }
    } while (candidate != m_overlay);
    m_overlay->setFocus(Qt::PopupFocusReason);
}

bool OverlayCoordinator::filterInput(QObject* watched, QEvent* event)
{
    // Avoid window resolution and walking the host's children on every paint,
    // timer and layout event while a popup is open.
    QPoint global;
    bool press = false;
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
        press = true;
        Q_FALLTHROUGH();
    case QEvent::MouseButtonRelease:
    case QEvent::MouseMove:
        global = fluentMouseGlobalPos(static_cast<QMouseEvent*>(event));
        break;
    case QEvent::Wheel:
        global = static_cast<QWheelEvent*>(event)->globalPosition().toPoint();
        break;
    case QEvent::ContextMenu:
        global = static_cast<QContextMenuEvent*>(event)->globalPos();
        break;
    case QEvent::FocusIn:
    case QEvent::Shortcut:
        break;
    case QEvent::KeyPress:
        if (static_cast<QKeyEvent*>(event)->key() != Qt::Key_Escape)
            return false;
        break;
    default:
        return false;
    }
    if (!m_overlay || !m_overlay->isVisible()
        || (!::compatibility::detail::eventReceiverBelongsToWindow(watched, m_topLevel)
            && !::compatibility::detail::popupGrabPressBelongsToWindow(watched, event, m_topLevel)))
        return false;
    if (event->type() == QEvent::FocusIn || event->type() == QEvent::Shortcut) {
        auto* widget = ::compatibility::detail::widgetForEventReceiver(watched);
        if (m_modal && widget && blockingModal(m_topLevel, widget) == m_overlay) {
            if (event->type() == QEvent::FocusIn)
                focusInside(static_cast<QFocusEvent*>(event)->reason() == Qt::BacktabFocusReason);
            event->accept();
            return true;
        }
        return false;
    }
    if (hasInputOverlayAbove())
        return false;
    if (event->type() == QEvent::KeyPress) {
        auto* widget = ::compatibility::detail::widgetForKeyEventReceiver(watched);
        // Let inner widgets handle Escape (e.g. cancel editing) before dismissing the overlay.
        if (widget && widget != m_overlay && m_overlay->isAncestorOf(widget))
            return false;
        if (!m_closeOnEscape && !m_modal)
            return false;
        event->accept();
        if (m_closeOnEscape)
            emit dismissRequested(DismissReason::Escape);
        return true;
    }
    if (containsGlobalPoint(global))
        return false;

    // Only the upper layer may dismiss. An outside event may pass through to
    // a control in the parent modal, but never to the background underneath.
    bool blocked = m_modal;
    if (!blocked && m_topLevel) {
        auto* target = ::compatibility::detail::widgetForEventReceiver(watched);
        if (!target || target == m_topLevel)
            target = m_topLevel->childAt(m_topLevel->mapFromGlobal(global));
        blocked = blockingModal(m_topLevel, target) != nullptr;
    }
    if (press && blocked)
        new DismissedPressGuard(m_topLevel, static_cast<QMouseEvent*>(event)->button());
    bool dismiss = press && m_closeOnOutsidePress;
    if (dismiss && m_dismiss) {
        const QPointer<OverlayCoordinator> guard(this);
        const QPointer<QObject> receiver(watched);
        const auto predicate = m_dismiss;
        dismiss = predicate(global);
        if (!guard || !receiver)
            return blocked || !receiver;
        if (!m_inputActive || !m_overlay || !m_overlay->isVisible())
            return blocked;
    }
    // Allow trigger widgets to toggle without closing on press, while still blocking modal backgrounds.
    const bool consume = blocked || (dismiss && m_consumes && m_consumes(global));
    if (consume)
        event->accept();
    if (press && m_scrim && (m_modal || watched == m_scrim)
        && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
        const QPointer<OverlayCoordinator> guard(this);
        const QPointer<QObject> receiver(watched);
        emit m_scrim->pressed(global);
        if (!guard || !receiver)
            return consume || !receiver;
        if (!m_inputActive || !m_overlay || !m_overlay->isVisible())
            return consume;
    }
    if (dismiss && m_overlay->isEnabled()) {
        const QPointer<QObject> receiver(watched);
        emit dismissRequested(DismissReason::OutsidePress);
        // Dismiss handlers may destroy both the event receiver and the overlay.
        return consume || !receiver;
    }
    return blocked;
}

bool OverlayCoordinator::eventFilter(QObject* watched, QEvent* event)
{
    if (!event)
        return false;
    if (watched != m_topLevel)
        return QObject::eventFilter(watched, event);

    if (event->type() == QEvent::Destroy) {
        m_scrim = nullptr;
        m_topLevel = nullptr;
        emit hostDestroyed();
        return false;
    }

    // Window updates fluentOverlaySurfaceRect inside resizeEvent (after this Resize filter),
    // so watch that property as well to catch inset-only updates.
    const bool surfaceChanged = event->type() == QEvent::DynamicPropertyChange
        && static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == overlaySurfaceRectPropertyName();
    if (event->type() == QEvent::Resize || surfaceChanged) {
        syncScrimGeometry();
        raiseStack();
        emit hostGeometryChanged();
    }
    return false;
}

} // namespace fluent::overlay
