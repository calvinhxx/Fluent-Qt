#include "compatibility/AccessibilityCompat.h"
#include "AutoSuggestBoxAccessibility_p.h"
#include "AccessibleLineEditText_p.h"

#include <QAccessible>
#include <QAccessibleWidget>
#include <QListView>

#include "components/textfields/AutoSuggestBox.h"

namespace fluent::textfields::detail {

#if QT_CONFIG(accessibility)

class AutoSuggestBoxAccessible final : public QAccessibleWidget, public AccessibleLineEditText {
public:
    explicit AutoSuggestBoxAccessible(AutoSuggestBox* box) : QAccessibleWidget(box, QAccessible::EditableText) {}

    static QWidget* suggestionList(AutoSuggestBox* box) { return box ? box->suggestionListWidget() : nullptr; }

    void* interface_cast(QAccessible::InterfaceType type) override
    {
        if (type == QAccessible::TextInterface)
            return static_cast<QAccessibleTextInterface*>(this);
        if (type == QAccessible::EditableTextInterface)
            return static_cast<QAccessibleEditableTextInterface*>(this);
        if (type == QAccessible::ActionInterface)
            return static_cast<QAccessibleActionInterface*>(this);
        return QAccessibleWidget::interface_cast(type);
    }

    QAccessible::State state() const override
    {
        QAccessible::State result = QAccessibleWidget::state();
        AutoSuggestBox* box = view();
        if (!box)
            return result;
        const bool hasSuggestions = box->suggestionCount() > 0 || box->isAsyncSuggestionsEnabled();
        result.focusable = true;
        result.selectableText = true;
        result.readOnly = box->isReadOnly();
        result.editable = box->isEnabled() && !box->isReadOnly();
        result.supportsAutoCompletion = hasSuggestions;
        result.hasPopup = hasSuggestions;
        result.expandable = hasSuggestions;
        result.expanded = hasSuggestions && box->isSuggestionListOpen();
        result.collapsed = hasSuggestions && !box->isSuggestionListOpen();
        result.busy = box->loadState() == AutoSuggestBox::LoadState::Loading;
        return result;
    }

    QString text(QAccessible::Text type) const override
    {
        const QString inherited = QAccessibleWidget::text(type);
        if (type == QAccessible::Name && inherited.isEmpty() && view())
            return view()->header();
        if (type == QAccessible::Value && view())
            return view()->text();
        return inherited;
    }

    void setText(QAccessible::Text type, const QString& value) override
    {
        if (type == QAccessible::Value && canEditText()) {
            view()->setText(value);
            return;
        }
        QAccessibleWidget::setText(type, value);
    }

    FluentAccessibleRelationList relations(QAccessible::Relation match) const override
    {
        auto result = QAccessibleWidget::relations(match);
        if (!(match & QAccessible::Controller) || !view())
            return result;
        QWidget* list = suggestionList(view());
        QAccessibleInterface* target = list ? QAccessible::queryAccessibleInterface(list) : nullptr;
        if (target)
            result.append({target, QAccessible::Controller});
        return result;
    }

    QStringList actionNames() const override
    {
        QStringList result = QAccessibleWidget::actionNames();
        if (view() && view()->isEnabled() && (view()->suggestionCount() > 0 || view()->isAsyncSuggestionsEnabled())) {
            const QString action = QAccessibleActionInterface::showMenuAction();
            if (!result.contains(action))
                result.append(action);
        }
        return result;
    }

    void doAction(const QString& actionName) override
    {
        if (view() && view()->isEnabled() && (view()->suggestionCount() > 0 || view()->isAsyncSuggestionsEnabled())
            && actionName == QAccessibleActionInterface::showMenuAction()) {
            view()->m_dismissed = false;
            if (view()->isAsyncSuggestionsEnabled() && view()->loadState() == AutoSuggestBox::LoadState::Idle) {
                view()->requestSuggestions();
                return;
            }
            view()->openSuggestionList();
            return;
        }
        QAccessibleWidget::doAction(actionName);
    }

    QStringList keyBindingsForAction(const QString& actionName) const override
    {
        if (actionName == QAccessibleActionInterface::showMenuAction())
            return {QStringLiteral("Alt+Down"), QStringLiteral("F4")};
        return QAccessibleWidget::keyBindingsForAction(actionName);
    }

private:
    AutoSuggestBox* view() const override { return static_cast<AutoSuggestBox*>(widget()); }
};

namespace {

QAccessibleInterface* autoSuggestBoxAccessibilityFactory(const QString&, QObject* object)
{
    auto* box = dynamic_cast<AutoSuggestBox*>(object);
    return box ? new AutoSuggestBoxAccessible(box) : nullptr;
}

} // namespace

#endif // QT_CONFIG(accessibility)

void ensureAutoSuggestBoxAccessibilityFactory()
{
#if QT_CONFIG(accessibility)
    static const bool installed = [] {
        QAccessible::installFactory(autoSuggestBoxAccessibilityFactory);
        return true;
    }();
    Q_UNUSED(installed)
#endif
}

void notifyAutoSuggestSuggestionsChanged(AutoSuggestBox* box)
{
#if QT_CONFIG(accessibility)
    if (!box)
        return;
    QAccessible::State changed;
    changed.supportsAutoCompletion = true;
    changed.hasPopup = true;
    changed.expandable = true;
    changed.busy = true;
    QAccessibleStateChangeEvent stateEvent(box, changed);
    QAccessible::updateAccessibility(&stateEvent);
    QAccessibleEvent actionEvent(box, QAccessible::ActionChanged);
    QAccessible::updateAccessibility(&actionEvent);
    if (QWidget* list = AutoSuggestBoxAccessible::suggestionList(box)) {
        QAccessibleEvent structureEvent(list, QAccessible::ObjectReorder);
        QAccessible::updateAccessibility(&structureEvent);
    }
#else
    Q_UNUSED(box)
#endif
}

void notifyAutoSuggestPopupChanged(AutoSuggestBox* box)
{
#if QT_CONFIG(accessibility)
    if (!box)
        return;
    QAccessible::State changed;
    changed.expanded = true;
    changed.collapsed = true;
    QAccessibleStateChangeEvent event(box, changed);
    QAccessible::updateAccessibility(&event);
#else
    Q_UNUSED(box)
#endif
}

void notifyAutoSuggestActiveDescendantChanged(AutoSuggestBox* box)
{
#if QT_CONFIG(accessibility)
    if (!box)
        return;
    QAccessibleEvent event(box, QAccessible::ActiveDescendantChanged);
    QAccessible::updateAccessibility(&event);
#else
    Q_UNUSED(box)
#endif
}

void notifyAutoSuggestNameChanged(AutoSuggestBox* box)
{
#if QT_CONFIG(accessibility)
    if (!box || !box->accessibleName().isEmpty())
        return;
    QAccessibleEvent event(box, QAccessible::NameChanged);
    QAccessible::updateAccessibility(&event);
#else
    Q_UNUSED(box)
#endif
}

} // namespace fluent::textfields::detail
