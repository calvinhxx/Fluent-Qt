#include "NumberBoxAccessibility_p.h"
#include "AccessibleLineEditText_p.h"

#include <QAccessible>
#include <QCoreApplication>
#include <QLineEdit>

#include <cmath>

#include "components/foundation/private/ValueAccessibility_p.h"
#include "components/textfields/NumberBox.h"

namespace fluent::textfields::detail {

#if QT_CONFIG(accessibility)

namespace {

using accessibility::detail::ValueAccessibleAdapter;

QString numberText(const char* source)
{
    return QCoreApplication::translate("NumberBoxAccessibility", source);
}

class NumberBoxAccessible final : public ValueAccessibleAdapter, public AccessibleLineEditText {
public:
    explicit NumberBoxAccessible(NumberBox* box) : ValueAccessibleAdapter(box, QAccessible::SpinBox) {}

    void* interface_cast(QAccessible::InterfaceType type) override
    {
        if (type == QAccessible::TextInterface)
            return static_cast<QAccessibleTextInterface*>(this);
        if (type == QAccessible::EditableTextInterface)
            return static_cast<QAccessibleEditableTextInterface*>(this);
        return ValueAccessibleAdapter::interface_cast(type);
    }

    QString text(QAccessible::Text type) const override
    {
        const QString inherited = ValueAccessibleAdapter::text(type);
        if (type == QAccessible::Name && inherited.isEmpty() && view())
            return view()->header();
        return inherited;
    }

    void setText(QAccessible::Text type, const QString& text) override
    {
        if (type == QAccessible::Value && canEditText()) {
            view()->setText(text);
            return;
        }
        QAccessibleWidget::setText(type, text);
    }

    QVariant currentValue() const override
    {
        return view() && std::isfinite(view()->value()) ? QVariant(view()->value()) : QVariant();
    }

    void setCurrentValue(const QVariant& value) override
    {
        if (!canEditText())
            return;
        bool ok = false;
        const double requested = value.toDouble(&ok);
        if (ok && std::isfinite(requested))
            view()->setValue(requested);
    }

    QVariant maximumValue() const override
    {
        return view() && std::isfinite(view()->maximum()) ? QVariant(view()->maximum()) : QVariant();
    }

    QVariant minimumValue() const override
    {
        return view() && std::isfinite(view()->minimum()) ? QVariant(view()->minimum()) : QVariant();
    }

    QVariant minimumStepSize() const override { return view() ? QVariant(view()->smallChange()) : QVariant(); }

protected:
    bool accessibleValueReadOnly() const override { return !view() || view()->isReadOnly(); }

    bool accessibleValueInvalid() const override { return !view() || !std::isfinite(view()->value()); }

    bool canIncreaseAccessibleValue() const override
    {
        if (!canEditText())
            return false;
        return !std::isfinite(view()->value()) || !std::isfinite(view()->maximum())
            || view()->value() < view()->maximum();
    }

    bool canDecreaseAccessibleValue() const override
    {
        if (!canEditText())
            return false;
        return !std::isfinite(view()->value()) || !std::isfinite(view()->minimum())
            || view()->value() > view()->minimum();
    }

    void changeAccessibleValueByStep(int direction) override
    {
        if (!canEditText())
            return;
        double base = view()->value();
        if (!std::isfinite(base)) {
            if (view()->minimum() <= 0.0 && view()->maximum() >= 0.0)
                base = 0.0;
            else if (view()->minimum() > 0.0)
                base = view()->minimum();
            else if (view()->maximum() < 0.0)
                base = view()->maximum();
            else
                base = 0.0;
        }
        view()->setValue(base + direction * view()->smallChange());
    }

    QString accessibleValueText() const override
    {
        if (!view() || !std::isfinite(view()->value()))
            return numberText("Invalid value");
        return view()->text();
    }

private:
    NumberBox* view() const override { return static_cast<NumberBox*>(widget()); }
};

QAccessibleInterface* numberBoxAccessibilityFactory(const QString&, QObject* object)
{
    auto* box = dynamic_cast<NumberBox*>(object);
    return box ? new NumberBoxAccessible(box) : nullptr;
}

} // namespace

#endif // QT_CONFIG(accessibility)

void ensureNumberBoxAccessibilityFactory()
{
#if QT_CONFIG(accessibility)
    static const bool installed = [] {
        QAccessible::installFactory(numberBoxAccessibilityFactory);
        return true;
    }();
    Q_UNUSED(installed)
#endif
}

} // namespace fluent::textfields::detail
