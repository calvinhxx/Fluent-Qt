#pragma once

#include "compatibility/private/TestExport_p.h"
#include <QObject>
#include <QPointer>
#include <functional>

class QWidget;

namespace fluent::status_info {
class ToolTip;

namespace detail {

// One visible automatic hint per QApplication. Widgets retain their own bubbles,
// text, placement and theme. Qt supplies the hover delay through QEvent::ToolTip.
class FLUENT_QT_TEST_EXPORT ToolTipService final : public QObject {
public:
    enum class Trigger { Hover, Elision, Drag };
    using Reposition = std::function<void()>;
    static void show(ToolTip* tip, QWidget* owner, Trigger trigger = Trigger::Hover, Reposition reposition = {});
    static ToolTip* attachment(QWidget* owner);
    static void cancelDeferredHelp(QWidget* owner);
    // Internal controls that need only text defer creating a window until first use.
    static void setHelp(QWidget* owner, const QString& text);

private:
    using QObject::QObject;
    void present(ToolTip* tip, QWidget* owner, Trigger trigger, Reposition reposition);
    void position();
    void forget();
    void dismiss();
    bool eventFilter(QObject* watched, QEvent* event) override;

    QPointer<ToolTip> m_active;
    QPointer<QWidget> m_owner;
    QPointer<QWidget> m_host;
    Trigger m_trigger = Trigger::Hover;
    Reposition m_reposition;
    QMetaObject::Connection m_ownerDestroyed;
    QMetaObject::Connection m_tipDestroyed;
};

} // namespace detail
} // namespace fluent::status_info
