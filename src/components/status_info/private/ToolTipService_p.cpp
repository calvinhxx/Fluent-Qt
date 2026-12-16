#include "ToolTipService_p.h"

#include <QApplication>
#include <QEvent>
#include <utility>
#include "compatibility/private/WidgetPlatformCompat_p.h"
#include "components/foundation/overlay/OverlayCoordinator.h"
#include "components/foundation/overlay/OverlayPresentation_p.h"
#include "components/status_info/ToolTip.h"

namespace fluent::status_info::detail {

namespace {
class DeferredHelp final : public QObject {
public:
    using QObject::QObject;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() != QEvent::ToolTip)
            return false;
        auto* owner = static_cast<QWidget*>(watched);
        if (owner->isEnabled() && !owner->toolTip().isEmpty())
            ToolTip::attach(owner, owner->toolTip())->show();
        return true;
    }
};

QPointer<DeferredHelp>& deferredHelp()
{
    static QPointer<DeferredHelp> filter;
    return filter;
}
} // namespace

ToolTip* ToolTipService::attachment(QWidget* owner)
{
    if (!owner)
        return nullptr;
    for (auto* child : owner->children()) {
        auto* candidate = qobject_cast<ToolTip*>(child);
        if (candidate && candidate->m_target == owner)
            return candidate;
    }
    return nullptr;
}

void ToolTipService::cancelDeferredHelp(QWidget* owner)
{
    if (owner && deferredHelp())
        owner->removeEventFilter(deferredHelp());
}

void ToolTipService::setHelp(QWidget* owner, const QString& text)
{
    if (!owner || !qApp)
        return;
    if (auto* tip = attachment(owner)) {
        tip->setText(text);
        return;
    }
    // Matching QWidget text alone does not imply that Fluent help is installed.
    if (text.isEmpty()) {
        cancelDeferredHelp(owner);
    } else {
        auto& deferred = deferredHelp();
        if (!deferred)
            deferred = new DeferredHelp(qApp);
        owner->installEventFilter(deferred);
    }
    if (owner->toolTip() != text)
        owner->setToolTip(text);
}

void ToolTipService::show(ToolTip* tip, QWidget* owner, Trigger trigger, Reposition reposition)
{
    if (!qApp || !tip || !owner || !owner->isEnabled() || tip->text().isEmpty())
        return;
    static QPointer<ToolTipService> service;
    if (!service)
        service = new ToolTipService(qApp);
    service->present(tip, owner, trigger, std::move(reposition));
}

void ToolTipService::present(ToolTip* tip, QWidget* owner, Trigger trigger, Reposition reposition)
{
    if (m_active == tip && m_owner == owner && tip->m_accessibilityVisible) {
        m_trigger = trigger;
        m_reposition = std::move(reposition);
        position();
        return;
    }
    if (m_active && m_active->m_accessibilityVisible && m_trigger == Trigger::Drag && trigger != Trigger::Drag)
        return;
    auto* host = overlay::presentedTopLevel(owner);
    if (!host || !overlay::isAnchorVisibleInTopLevel(owner) || overlay::OverlayCoordinator::blockingModal(host, owner))
        return;

    if (m_active != tip || m_owner != owner) {
        QPointer<ToolTip> previous = m_active;
        forget();
        m_active = tip;
        m_owner = owner;
        m_host = host;
        m_trigger = trigger;
        m_tipDestroyed = connect(tip, &QObject::destroyed, this, &ToolTipService::forget);
        m_ownerDestroyed = connect(owner, &QObject::destroyed, this, &ToolTipService::dismiss);
        qApp->installEventFilter(this);
        // A hide handler can destroy either widget or request a third hint.
        if (previous && previous != tip)
            previous->applyVisibility(false, true);
        if (m_active != tip || !m_owner)
            return;
    }
    m_trigger = trigger;
    m_reposition = std::move(reposition);
    position();
    if (m_active != tip || !m_owner)
        return;
    tip->applyVisibility(true);
    if (m_active == tip && ::compatibility::detail::widgetWindowRaiseSupported())
        tip->raise();
}

void ToolTipService::position()
{
    // Moving the bubble can re-enter the service and replace the active hint.
    if (auto reposition = m_reposition)
        reposition();
    else
        m_active->positionForTarget();
}

void ToolTipService::forget()
{
    if (qApp)
        qApp->removeEventFilter(this);
    disconnect(m_tipDestroyed);
    disconnect(m_ownerDestroyed);
    m_active.clear();
    m_owner.clear();
    m_host.clear();
    m_reposition = {};
}

void ToolTipService::dismiss()
{
    QPointer<ToolTip> tip = m_active;
    forget();
    if (tip)
        tip->applyVisibility(false, true);
}

bool ToolTipService::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_active && event->type() == QEvent::Hide) {
        forget();
        return false;
    }
    if (!m_active || !m_owner)
        return false;
    // Creating the first bubble can deliver a pending host deactivation before Show.
    // Forgetting it then would leave the newly shown window outside the handoff.
    if (event->type() == QEvent::ApplicationDeactivate
        || ((watched == m_host || watched == m_owner)
            && ((event->type() == QEvent::WindowDeactivate && m_active->isVisible()) || event->type() == QEvent::Hide))
        || (watched == m_owner && event->type() == QEvent::EnabledChange && !m_owner->isEnabled())
        || (watched == m_owner && event->type() == QEvent::ToolTipChange
            && (m_active->text().isEmpty() || (m_trigger == Trigger::Elision && !m_owner->toolTip().isEmpty())))
        || (overlay::OverlayCoordinator::isInputLayerChange(event)
            && overlay::OverlayCoordinator::blockingModal(m_host, m_owner))) {
        dismiss();
    } else if (event->type() != QEvent::Wheel && overlay::anchorGeometryMayChange(watched, event, m_owner)) {
        // A wheel event precedes scrolling and can belong to another window.
        // Track the resulting move or presentation transform, not the input.
        if (overlay::presentedTopLevel(m_owner) != m_host || !overlay::isAnchorVisibleInTopLevel(m_owner))
            dismiss();
        else if (m_active->m_accessibilityVisible && m_active->isVisible())
            position();
    }
    return false;
}

} // namespace fluent::status_info::detail
